/**
  ******************************************************************************
  * @file    uart_protocol.c
  * @brief   UART 通信协议实现 — 帧解析、命令分发、DMA 收发管理
  * @note    通信链路:
  *          - USART1_DMA_CH2: 外设→存储器, 接收上位机请求帧
  *          - USART1_DMA_CH3: 存储器→外设, 发送 STM32C0 应答帧
  *          - USART1_IDLE:    帧结束检测, 触发帧解析
  *          - USART1_ORE/FE/NE: 错误处理, 防止接收锁死
  *
  *          帧处理流程:
  *          IDLE ISR → 计算接收长度 → UART_ParseFrame()
  *          → 搜索 0x5A 帧头 → XOR 校验 → 命令分发
  *          → HandleRead/Write/Reset → 组装应答帧 → DMA TX
  *          → DMA TC ISR → 检查 reset_pending → 存 BKP magic → NVIC_SystemReset
  ******************************************************************************
  */
#include "uart_protocol.h"
#include "main.h"
#include "adc.h"
#include "bsp_lock.h"

/* ── 共享变量定义 ─────────────────────────────────────────── */
/** @brief DMA 收发忙标志, true 时主循环不重启 DMA 接收 */
volatile bool    uart_is_busy               = false;
/** @brief 8-bit 标志寄存器, 格式见 @ref FLAG_TOUCH_BUZZ_DIS 等位定义 */
volatile uint8_t uart_flags_reg             = 0x00U;
/** @brief 待执行复位跳转标记, DMA TX 完成后 ISR 检查 */
volatile bool    uart_reset_pending         = false;
/** @brief 深度睡眠被 UART 唤醒标记 */
volatile bool    uart_woke_from_deep_sleep  = false;

/** @brief TOUCH1/TOUCH2 触摸状态 (由 EXTI0/1 ISR 更新, 用于组装 READ 应答) */
extern volatile bool touch1, touch2;

/** @brief DMA 接收缓冲区 (DMA 写入, 需 volatile 防止编译器优化掉读取) */
volatile uint8_t uart_rx_buf[UART_RX_BUF_SIZE];
/** @brief 发送缓冲区 (暂未使用, 保留兼容) */
uint8_t uart_tx_buf[UART_TX_BUF_SIZE];
/** @brief DMA 发送专用缓冲区, 防止 DMA 访问栈上临时数组 */
static uint8_t tx_dma_buf[UART_TX_BUF_SIZE];

/* ── 内部辅助函数 ────────────────────────────────────────── */

/**
  * @brief  计算 XOR 校验值
  * @param  data: 数据指针
  * @param  len:  数据长度 (字节)
  * @retval XOR 值 (逐字节异或)
  */
static uint8_t compute_xor(const volatile uint8_t *data, uint8_t len)
{
    uint8_t x = 0;
    for (uint8_t i = 0; i < len; i++) x ^= data[i];
    return x;
}

/**
  * @brief  通过 DMA 发送应答帧
  * @param  frame: 帧数据指针 (不含 XOR 字节)
  * @param  len:   帧长度 (含 XOR 字节)
  * @note   内部拷贝到 static tx_dma_buf 后再启动 DMA, 防止数据在 DMA 传输期间失效
  */
static void UART_SendResponse(const uint8_t *frame, uint8_t len)
{
    for (uint8_t i = 0; i < len && i < UART_TX_BUF_SIZE; i++) {
        tx_dma_buf[i] = frame[i];
    }
    UART_StartTxDma(tx_dma_buf, len);
}

/**
  * @brief  发送 NAK 错误应答
  * @param  err_code: 错误码 (UART_NAK_xxx)
  * @note   帧格式: 0xA5 + 0x00 + 0x01 + err_code + XOR (5 字节)
  */
static void UART_SendNak(uint8_t err_code)
{
    uint8_t nak[] = { UART_HEADER_C011, UART_CMD_NAK, 0x01, err_code, 0 };
    nak[4] = compute_xor(nak, 4);
    UART_SendResponse(nak, 5);
}

/* ── 命令分发 ────────────────────────────────────────────── */

/**
  * @brief  READ 命令处理: 触发 ADC 采样 → 组装电池电压 + 触摸状态应答帧
  * @note   应答帧格式 (7 字节):
  *         0xA5 | 0x01 | 0x03 | ADC_H[11:4] | ADC_L[3:0]+Touch(PA1/PA0) | FLAGS | XOR
  */
static void UART_HandleRead(void)
{
    /* 触发一次 ADC 读取, 获得最新电池电压 */
    ADC_ReadBattery();

    /* 组装应答: HEADER + CMD + LEN(3) + ADC_H + ADC_L + FLAGS + XOR */
    uint8_t resp[8];
    resp[0] = UART_HEADER_C011;
    resp[1] = UART_CMD_READ;
    resp[2] = 0x03;

    uint16_t adc = adc_battery_raw;
    resp[3] = (uint8_t)((adc >> 4) & 0xFF);   /* ADC[11:4] — 高 8 位 */
    /* ADC_L: 高半字节 = ADC[3:0], 低半字节 bit1=TOUCH2(PA1) bit0=TOUCH1(PA0) */
    uint8_t touch_bits = 0;
    if (touch1) touch_bits |= 0x01U;
    if (touch2) touch_bits |= 0x02U;
    resp[4] = (uint8_t)(((adc & 0x0FU) << 4) | touch_bits);
    resp[5] = uart_flags_reg;

    resp[6] = compute_xor(resp, 6);
    UART_SendResponse(resp, 7);
}

/**
  * @brief  WRITE 命令处理: 写入可写标志位 → 回显当前 flags_reg
  * @param  data: 上位机写入的标志字节 (仅 FLAG_WRITABLE_MASK 位生效)
  * @note   应答帧格式 (5 字节): 0xA5 | 0x02 | 0x01 | FLAGS | XOR
  */
static void UART_HandleWrite(uint8_t data)
{
    /* 只写入可写位, 保留只读位不变 */
    CLEAR_BIT(uart_flags_reg, FLAG_WRITABLE_MASK);
    SET_BIT(uart_flags_reg, (data & FLAG_WRITABLE_MASK));

    /* 回显当前标志寄存器 */
    uint8_t resp[6];
    resp[0] = UART_HEADER_C011;
    resp[1] = UART_CMD_WRITE;
    resp[2] = 0x01;
    resp[3] = uart_flags_reg;
    resp[4] = compute_xor(resp, 4);
    UART_SendResponse(resp, 5);
}

/**
  * @brief  RESET 命令处理: 检查 RESET_EN 标志 → 发送 ACK → 标记 TX 完成后跳转 Bootloader
  * @note   若 RESET_EN 未设置则回复 NAK_RST_DENY
  * @note   ACK 帧格式 (4 字节): 0xA5 | 0x7F | 0x00 | XOR
  * @note   跳转不在此函数内完成, 而是由 DMA TX ISR 在传输完成后执行
  */
static void UART_HandleReset(void)
{
    if (!(uart_flags_reg & FLAG_RESET_EN)) {
        UART_SendNak(UART_NAK_RST_DENY);
        return;
    }

    /* 发送 ACK, 标记 TX 完成后跳转 Bootloader */
    uart_reset_pending = true;
    uint8_t resp[5];
    resp[0] = UART_HEADER_C011;
    resp[1] = UART_CMD_RESET;
    resp[2] = 0x00;
    resp[3] = compute_xor(resp, 3);
    UART_SendResponse(resp, 4);
}

/* ── 帧解析 ──────────────────────────────────────────────── */

/**
  * @brief  帧解析主函数 — 在接收缓冲区中搜索有效帧并分发命令
  * @param  buf: DMA 接收缓冲区指针
  * @param  len: 本次接收字节数 (由 IDLE ISR 计算)
  * @note   搜索策略:
  *          1. 跳过 0x00 字节 (STOP0 唤醒 UART 时 DMA 捕获的假数据)
  *          2. 搜索 0x5A 帧头, 验证 3 + datalen + 1 字节完整性
  *          3. XOR 校验, 通过后按 CMD 分发到 HandleRead/Write/Reset
  *          4. 未找到有效帧则 uart_is_busy = false, 主循环将重新启动 DMA 接收
  */
void UART_ParseFrame(const volatile uint8_t *buf, uint16_t len)
{
    if (len < 3) {  /* 至少需要 HEADER + CMD + LEN + XOR = 4 字节, 但 LEN 可能为 0 */
        uart_is_busy = false;
        return;
    }

    /* 搜索 HEADER: 跳过 STOP0 唤醒时产生的 0x00 字节 */
    uint16_t i = 0;
    while (i < len) {
        if (buf[i] == 0x00U) { i++; continue; }  /* 唤醒假数据, 丢弃 */
        if (buf[i] != UART_HEADER_HOST) {
            i++;
            continue;
        }
        /* 需至少有 CMD + LEN + XOR 剩余 */
        if (i + 3 >= len) break;

        uint8_t cmd = buf[i + 1];
        uint8_t datalen = buf[i + 2];

        /* 校验帧完整性 */
        if (i + 3 + datalen >= len) {
            i++;
            continue;  /* 数据不足, 略过这个 0x5A */
        }

        /* 验证 XOR 校验 */
        uint8_t expected_xor = compute_xor(&buf[i], 3 + datalen);
        if (expected_xor != buf[i + 3 + datalen]) {
            i++;
            continue;  /* XOR 错误, 略过, 继续搜索下一个 */
        }

        /* ── 有效帧, 分发命令 ── */
        const volatile uint8_t *data = &buf[i + 3];

        switch (cmd) {
        case UART_CMD_READ:
            if (datalen == 0) UART_HandleRead();
            else              UART_SendNak(UART_NAK_BAD_CMD);
            return;

        case UART_CMD_WRITE:
            if (datalen == 1) UART_HandleWrite(data[0]);
            else              UART_SendNak(UART_NAK_BAD_CMD);
            return;

        case UART_CMD_RESET:
            if (datalen == 0) UART_HandleReset();
            else              UART_SendNak(UART_NAK_BAD_CMD);
            return;

        default:
            UART_SendNak(UART_NAK_BAD_CMD);
            return;
        }
    }

    /* 未找到有效帧 */
    uart_is_busy = false;
}

/* ── 刷新硬件状态 ────────────────────────────────────────── */

/**
  * @brief  刷新 flags_reg bit1~5 硬件只读位
  * @note   主循环每 100ms 调用一次
  * @note   读取: LOCK_SW1/2 (锁状态), TPS2116_ST (电源), BQ25173_STAT (充电状态)
  * @note   只读位完全覆写, 可写位 (TOUCH_BUZZ_DIS | RESET_EN) 保留原值
  */
void UART_UpdateHardwareFlags(void)
{
    uint8_t hw = 0;

    if (!BSP_Lock_AllClosed()) {
        /* 至少一个锁处于打开状态, 分别读取左右锁 */
        if (LL_GPIO_ReadInputPort(LOCK_SW1_GPIO_Port) & LOCK_SW1_Pin) SET_BIT(hw, FLAG_LOCK_LEFT);
        if (LL_GPIO_ReadInputPort(LOCK_SW2_GPIO_Port) & LOCK_SW2_Pin) SET_BIT(hw, FLAG_LOCK_RIGHT);
    }
    if (LL_GPIO_ReadInputPort(TPS2116_ST_GPIO_Port) & TPS2116_ST_Pin) SET_BIT(hw, FLAG_TPS2116_ST);
    if (LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin) SET_BIT(hw, FLAG_BQ25173_CHG);

    /* 只更新只读位, 保留可写位 (临界区防止 ISR 并发写入丢失) */
    NVIC_DisableIRQ(USART1_IRQn);
    uint8_t rw_bits = uart_flags_reg & FLAG_WRITABLE_MASK;
    uart_flags_reg = rw_bits | hw;
    NVIC_EnableIRQ(USART1_IRQn);
}

/* ── DMA 启动/停止 ───────────────────────────────────────── */

/**
  * @brief  启动 DMA 接收: 配置 CH2, 使能 IDLE + ERROR 中断
  * @note   先关 DMA → 配地址/长度 → 清 TC 标志 → 开 DMA → 开 USART IDLE/ERROR 中断
  * @note   匹配 HAL 库行为: 使能 DMA 前先清除 IDLE/ORE 标志
  */
void UART_StartRxDma(void)
{
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_2);
    LL_DMA_SetPeriphAddress(DMA1, LL_DMA_CHANNEL_2, (uint32_t)&USART1->RDR);
    LL_DMA_SetMemoryAddress(DMA1, LL_DMA_CHANNEL_2, (uint32_t)uart_rx_buf);
    LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_2, UART_RX_BUF_SIZE);
    LL_DMA_ClearFlag_TC2(DMA1);
    LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_2);

    LL_USART_EnableDMAReq_RX(USART1);

    /* 匹配 HAL 行为: 先清除可能挂起的 IDLE/ORE 标志, 再使能中断 */
    LL_USART_ClearFlag_IDLE(USART1);
    LL_USART_ClearFlag_ORE(USART1);
    LL_USART_EnableIT_IDLE(USART1);
    LL_USART_EnableIT_ERROR(USART1);

    uart_is_busy = true;
}

/**
  * @brief  停止 DMA 接收: 关 IDLE/ERROR 中断 → 关 DMA REQ → 关 DMA 通道
  */
void UART_StopRxDma(void)
{
    LL_USART_DisableIT_IDLE(USART1);
    LL_USART_DisableIT_ERROR(USART1);
    LL_USART_DisableDMAReq_RX(USART1);
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_2);
}

/**
  * @brief  启动 DMA 发送: 配置 CH3, 使能 TC 中断
  * @param  data: 发送数据指针 (必须是 static/全局缓冲区, 不可用栈上临时变量)
  * @param  len:  发送字节数, 为 0 时直接清 busy 返回
  * @note   uart_is_busy 保持 true, 由 DMA TC ISR 在传输完成后清除
  * @note   使能 TC 中断用于传输完成后的事件处理 (复位跳转等)
  */
void UART_StartTxDma(const uint8_t *data, uint8_t len)
{
    if (len == 0) {
        uart_is_busy = false;
        return;
    }

    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_3);
    LL_DMA_SetPeriphAddress(DMA1, LL_DMA_CHANNEL_3, (uint32_t)&USART1->TDR);
    LL_DMA_SetMemoryAddress(DMA1, LL_DMA_CHANNEL_3, (uint32_t)data);
    LL_DMA_SetDataLength(DMA1, LL_DMA_CHANNEL_3, len);
    LL_DMA_ClearFlag_TC3(DMA1);
    LL_DMA_EnableIT_TC(DMA1, LL_DMA_CHANNEL_3);
    LL_DMA_EnableChannel(DMA1, LL_DMA_CHANNEL_3);

    LL_USART_EnableDMAReq_TX(USART1);
    /* uart_is_busy 保持 true, 由 DMA TC ISR 清除 */
}

/**
  * @brief  停止 DMA 发送: 关 DMA REQ → 关 TC 中断 → 关 DMA 通道
  */
void UART_StopTxDma(void)
{
    LL_USART_DisableDMAReq_TX(USART1);
    LL_DMA_DisableIT_TC(DMA1, LL_DMA_CHANNEL_3);
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_3);
}

/* ── 跳转 System Memory Bootloader ───────────────────────── */

/**
  * @brief  写入 BKP magic → NVIC_SystemReset → 复位后由 Bootloader 检测跳转
  * @note   调用此函数不会返回 — NVIC_SystemReset() 立即复位
  * @note   复位后 UART_Bootloader_CheckAndJump() 在 main() 早期检测 magic 并跳转
  * @note   STM32C0 System Memory 起始地址: 0x1FFF0000
  */
void UART_JumpToBootloader(void)
{
    uart_reset_pending = false;

    /* 写入 magic value 到 PWR Backup Register DR0,
       复位后由 UART_Bootloader_CheckAndJump() 检测 */
    LL_PWR_BKP_SetRegister(LL_PWR_BKP_DR0, BOOTLOADER_MAGIC);
    NVIC_SystemReset();
    /* never reach */
    while (1) {}
}

/**
  * @brief  复位后 early-init 检测 BKP magic, 匹配则跳转 System Memory Bootloader
  * @note   检测位置: main() 中 SystemClock_Config() 之前
  * @note   跳转步骤:
  *          1. 读 PWR_BKP_DR0, 不匹配则正常启动
  *          2. 匹配则清除 magic (防止下次复位再次跳转)
  *          3. 关全局中断 → 设 MSP (从 System Memory 向量表)
  *          4. 设置 CONTROL=0 (确保 MSP + 特权模式)
  *          5. 跳转到 System Memory 复位向量
  */
void UART_Bootloader_CheckAndJump(void)
{
    if (LL_PWR_BKP_GetRegister(LL_PWR_BKP_DR0) != BOOTLOADER_MAGIC) {
        return;  /* 正常启动 */
    }

    /* 清除 magic, 防止下次复位再次跳转 */
    LL_PWR_BKP_SetRegister(LL_PWR_BKP_DR0, 0x0000U);

    __disable_irq();

    /* STM32C0 System Memory 起始地址 */
    uint32_t sysmem_base = 0x1FFF0000UL;
    uint32_t *vt = (uint32_t *)sysmem_base;

    __set_MSP(vt[0]);

    void (*boot_jump)(void) = (void (*)(void))vt[1];
    __set_CONTROL(0);  /* 确保使用 MSP, 特权模式 */
    boot_jump();

    /* never reach */
    while (1) {}
}
