#include "uart_protocol.h"
#include "main.h"
#include "adc.h"
#include "bsp_lock.h"

/* ── 共享变量定义 ─────────────────────────────────────── */
volatile bool    uart_is_busy               = false;
volatile uint8_t uart_flags_reg             = 0x00U;
volatile bool    uart_reset_pending         = false;
volatile bool    uart_woke_from_deep_sleep  = false;

extern volatile bool touch1, touch2;  /* EXTI ISR 更新的触摸状态 */

uint8_t uart_rx_buf[UART_RX_BUF_SIZE];
uint8_t uart_tx_buf[UART_TX_BUF_SIZE];
static uint8_t tx_dma_buf[UART_TX_BUF_SIZE];  /* DMA 发送专用缓冲区 */

/* ── 内部标志 ────────────────────────────────────────── */

/* ── 内部辅助 ────────────────────────────────────────── */
static uint8_t compute_xor(const uint8_t *data, uint8_t len)
{
    uint8_t x = 0;
    for (uint8_t i = 0; i < len; i++) x ^= data[i];
    return x;
}

static void UART_SendResponse(const uint8_t *frame, uint8_t len)
{
    for (uint8_t i = 0; i < len && i < UART_TX_BUF_SIZE; i++) {
        tx_dma_buf[i] = frame[i];
    }
    UART_StartTxDma(tx_dma_buf, len);
}

static void UART_SendNak(uint8_t err_code)
{
    uint8_t nak[] = { UART_HEADER_C011, UART_CMD_NAK, 0x01, err_code, 0 };
    nak[4] = compute_xor(nak, 4);
    UART_SendResponse(nak, 5);
}

/* ── 命令分发 ────────────────────────────────────────── */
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
    resp[3] = (uint8_t)((adc >> 4) & 0xFF);   /* ADC[11:4] */
    /* ADC_L: 高半字节=ADC[3:0], 低半字节 bit1=TOUCH2(PA1) bit0=TOUCH1(PA0) */
    uint8_t touch_bits = 0;
    if (touch1) touch_bits |= 0x01U;
    if (touch2) touch_bits |= 0x02U;
    resp[4] = (uint8_t)(((adc & 0x0FU) << 4) | touch_bits);
    resp[5] = uart_flags_reg;

    resp[6] = compute_xor(resp, 6);
    UART_SendResponse(resp, 7);
}

static void UART_HandleWrite(uint8_t data)
{
    /* 只写入可写位, 保留只读位 */
    CLEAR_BIT(uart_flags_reg, FLAG_WRITABLE_MASK);
    SET_BIT(uart_flags_reg, (data & FLAG_WRITABLE_MASK));

    /* 回显 */
    uint8_t resp[6];
    resp[0] = UART_HEADER_C011;
    resp[1] = UART_CMD_WRITE;
    resp[2] = 0x01;
    resp[3] = uart_flags_reg;
    resp[4] = compute_xor(resp, 4);
    UART_SendResponse(resp, 5);
}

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

/* ── 帧解析 ──────────────────────────────────────────── */
void UART_ParseFrame(const uint8_t *buf, uint16_t len)
{
    if (len < 3) {  /* 至少需要 HEADER + CMD + LEN + XOR = 4 字节, 但 LEN 可能为 0 */
        uart_is_busy = false;
        return;
    }

    /* 搜索 HEADER: 跳过 STOP0 唤醒字节 0x00 */
    uint16_t i = 0;
    while (i < len) {
        if (buf[i] == 0x00U) { i++; continue; }  /* 唤醒字节, 丢弃 */
        if (buf[i] != UART_HEADER_HOST) {
            i++;
            continue;
        }
        /* 需至少有 CMD + LEN + XOR */
        if (i + 3 >= len) break;

        uint8_t cmd = buf[i + 1];
        uint8_t datalen = buf[i + 2];

        /* 校验帧完整性 */
        if (i + 3 + datalen >= len) {
            i++;
            continue;  /* 数据不足, 略过这个 0x5A */
        }

        /* 验证 XOR */
        uint8_t expected_xor = compute_xor(&buf[i], 3 + datalen);
        if (expected_xor != buf[i + 3 + datalen]) {
            i++;
            continue;  /* XOR 错误, 略过 */
        }

        /* ── 有效帧, 分发命令 ── */
        const uint8_t *data = &buf[i + 3];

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

/* ── 刷新硬件状态到 flags_reg (主循环每 100ms 调用) ──── */
void UART_UpdateHardwareFlags(void)
{
    uint8_t hw = 0;

    if (!BSP_Lock_AllClosed()) {
        /* 至少一个锁处于打开状态 */
        if (LL_GPIO_ReadInputPort(LOCK_SW1_GPIO_Port) & LOCK_SW1_Pin) SET_BIT(hw, FLAG_LOCK_LEFT);
        if (LL_GPIO_ReadInputPort(LOCK_SW2_GPIO_Port) & LOCK_SW2_Pin) SET_BIT(hw, FLAG_LOCK_RIGHT);
    }
    if (LL_GPIO_ReadInputPort(TPS2116_ST_GPIO_Port) & TPS2116_ST_Pin) SET_BIT(hw, FLAG_TPS2116_ST);
    if (LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin) SET_BIT(hw, FLAG_BQ25173_CHG);

    /* 只更新只读位, 保留可写位 */
    uint8_t rw_bits = uart_flags_reg & FLAG_WRITABLE_MASK;
    uart_flags_reg = rw_bits | hw;
}

/* ── DMA 启动/停止 ───────────────────────────────────── */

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

void UART_StopRxDma(void)
{
    LL_USART_DisableIT_IDLE(USART1);
    LL_USART_DisableIT_ERROR(USART1);
    LL_USART_DisableDMAReq_RX(USART1);
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_2);
}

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

void UART_StopTxDma(void)
{
    LL_USART_DisableDMAReq_TX(USART1);
    LL_DMA_DisableIT_TC(DMA1, LL_DMA_CHANNEL_3);
    LL_DMA_DisableChannel(DMA1, LL_DMA_CHANNEL_3);
}

/* ── 跳转 System Memory Bootloader ───────────────────── */

void UART_JumpToBootloader(void)
{
    uart_reset_pending = false;

    /* 写入 magic value 到 PWR Backup Register,
       NVIC_SystemReset() 复位后由 UART_Bootloader_CheckAndJump() 检测 */
    LL_PWR_BKP_SetRegister(LL_PWR_BKP_DR0, BOOTLOADER_MAGIC);
    NVIC_SystemReset();
    /* never reach */
    while (1) {}
}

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
