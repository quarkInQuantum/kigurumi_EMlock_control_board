# 锁控板 UART 通讯协议

> **角色**: C011 (从机) ↔ 主机 (上位机)  
> **物理层**: UART, 1 起始位 + 8 数据位 + 1 停止位, 无校验, 波特率 115200  
> **协议类型**: 二进制帧, 主机发起请求, 从机立刻应答

---

## 1. 帧结构

### 1.1 主机 → C011 (命令帧)

| 偏移 | 长度 | 字段 | 说明 |
|------|------|------|------|
| 0 | 1 | `HEADER` | 帧头, 固定 `0x5A` |
| 1 | 1 | `CMD` | 命令码 |
| 2 | 1 | `LEN` | 数据域字节数 (0~255) |
| 3 | `LEN` | `DATA` | 负载数据 |
| 3+LEN | 1 | `XOR` | 从 HEADER 到 DATA 末字节的异或校验 |

### 1.2 C011 → 主机 (应答帧)

| 偏移 | 长度 | 字段 | 说明 |
|------|------|------|------|
| 0 | 1 | `HEADER` | 帧头, 固定 `0xA5` |
| 1 | 1 | `CMD` | 命令码 (与请求一致) |
| 2 | 1 | `LEN` | 数据域字节数 |
| 3 | `LEN` | `DATA` | 负载数据 |
| 3+LEN | 1 | `XOR` | 异或校验 |

> **校验算法**: `XOR = HEADER ^ CMD ^ LEN ^ DATA[0] ^ ... ^ DATA[LEN-1]`

---

## 2. 命令码定义

| 命令码 | 名称 | 方向 | 功能 |
|--------|------|------|------|
| `0x01` | `READ_STATUS` | 主机→C011 | 读取 ADC 电压 + 状态标志 |
| `0x02` | `WRITE_FLAGS` | 主机→C011 | 写入控制标志 |
| `0x7F` | `RESET` | 主机→C011 | 复位 C011 MCU |
| `0x00` | `NAK` | C011→主机 | 应答: 无效命令 / 校验错误 |

---

## 3. 命令详细说明

### 3.1 READ_STATUS (`0x01`)

**请求帧** (主机 → C011):

```
 HEADER   CMD    LEN   XOR
  0x5A    0x01   0x00  0x5B
```

**应答帧** (C011 → 主机):

```
 HEADER   CMD    LEN   ADC_H    ADC_L       FLAGS   XOR
  0xA5    0x01   0x03  [11:4]  [3:0,0,T2,T1]  [8bit]   异或
```

| 字段 | 说明 |
|------|------|
| `ADC_H` | 12 位 ADC 原始值的高 8 位 (bit[11:4]) |
| `ADC_L` | bit[7:4]=ADC[3:0], bit[1]=TOUCH2(PA1), bit[0]=TOUCH1(PA0) |
| `FLAGS` | 状态 / 控制标志字节 (见 §4) |

> **ADC 还原**: `uint16_t adc = ((uint16_t)ADC_H << 4) \| (ADC_L >> 4);`
> **触摸读取**: `touch1 = ADC_L & 0x01;  touch2 = ADC_L & 0x02;`

---

### 3.2 WRITE_FLAGS (`0x02`)

**请求帧** (主机 → C011):

```
 HEADER   CMD    LEN   FLAGS    XOR
  0x5A    0x02   0x01  [8bit]   异或
```

**应答帧** (C011 → 主机):

```
 HEADER   CMD    LEN   FLAGS    XOR
  0xA5    0x02   0x01  [8bit]   异或 (回显写入后的实际值)
```

> **可写位**: bit0 (触摸/蜂鸣使能), bit6 (复位使能)  
> **只读位**(bit1~5, bit7): 写入值被忽略, 应答中回读实际硬件状态

---

### 3.3 RESET (`0x7F`)

**请求帧** (主机 → C011):

```
 HEADER   CMD    LEN   XOR
  0x5A    0x7F   0x00  0x25
```

**前置条件**: `FLAGS.bit6 (RESET_EN) == 1`

**应答帧** (C011 → 主机):

```
 HEADER   CMD    LEN   XOR
  0xA5    0x7F   0x00  0xDA
```

C011 在发送完应答帧后, 经由 DMA TX ISR 检测 `uart_reset_pending`,
通过 BKP magic (0x5A5A) + NVIC_SystemReset 两阶段跳转进入片上 Bootloader,
实现固件更新 (IAP)。

**跳转流程** (两阶段):
1. DMA TX ISR 检测 `uart_reset_pending`, 调用 `UART_JumpToBootloader()`
2. 写入 BOOTLOADER_MAGIC (0x5A5A) 到 PWR 备份寄存器 DR0
3. 调用 `NVIC_SystemReset()` 触发 MCU 复位
4. 复位后, `UART_Bootloader_CheckAndJump()` 在 `main()` 早期 (时钟配置前) 检测 DR0:
   a. 匹配 magic → 清除 magic (防止二次跳转) → 关中断 `__disable_irq()`
   b. 设置 MSP 为 System Memory 向量表首地址处的初始 SP
   c. 设置 CONTROL=0 (确保 MSP + 特权模式)
   d. 跳转到 System Memory (0x1FFF0000) 的 Reset Handler
5. 不匹配 magic → 正常启动流程

> **如果 `RESET_EN == 0`**: C011 返回 NAK (`CMD=0x00, LEN=1, DATA=错误码`), 不执行跳转。

---

### 3.4 NAK (`0x00`)

当发生以下情况时, C011 返回 NAK:

| 错误码 | 含义 |
|--------|------|
| `0x01` | 无效命令码 |
| `0x02` | XOR 校验错误 |
| `0x03` | RESET 命令被禁止 (`RESET_EN == 0`) |
| `0x04` | 帧超时 (帧不完整) |

**NAK 应答帧**:

```
 HEADER   CMD    LEN   ERR_CODE   XOR
  0xA5    0x00   0x01   [8bit]    异或
```

---

## 4. 标志字节 (FLAGS) 位定义

| Bit | 7 | 6 | 5 | 4 | 3 | 2 | 1 | 0 |
|-----|---|---|---|---|---|---|---|---|
| **名称** | RSVD | RST_EN | D_SLEEP | CHG | TPS | LOCK_R | LOCK_L | TCH_BUZ |
| **说明** | 保留 | 复位允许 | 深睡眠 | 充电状态 | 电源状态 | 右锁状态 | 左锁状态 | 触蜂关闭 |

| 位 | 名称 | R/W | 0 | 1 |
|----|------|-----|---|---|
| 0 | `TOUCH_BUZZ_DIS` | **R/W** | 触摸和蜂鸣器**正常工作** | 触摸和蜂鸣器**关闭** |
| 1 | `LOCK_LEFT` | R | 左电磁锁**关闭** | 左电磁锁**打开** |
| 2 | `LOCK_RIGHT` | R | 右电磁锁**关闭** | 右电磁锁**打开** |
| 3 | `TPS2116_ST` | R | TPS2116 切换到**9V 电池**供电 | TPS2116 切换到**USB 5V** 供电 |
| 4 | `BQ25173_CHG` | R | BQ25173 超级电容**充电完成** | BQ25173 超级电容**充电中** |
| 5 | `DEEP_SLEEP` | R | 系统**正常运行** | 系统处于**深度睡眠**状态 |
| 6 | `RESET_EN` | **R/W** | **禁止**复位指令 | **允许**复位指令 |
| 7 | `RSVD` | — | — | **保留, 写入 0** |

> **R/W 位**: 通过 `WRITE_FLAGS` 命令写入; **R 位**: 只读, 反映硬件实际状态。

---

## 5. 实现架构: 全中断驱动

串口通讯协议 **全部在 USART 中断服务函数中实现**, 不阻塞主循环。

### 5.1 接收路径 (USART ISR → 空闲中断)

```mermaid
flowchart TD
    A["USART RX 中断"] --> B["DMA CH2 自动接收字节到<br/>uart_rx_buf[32]"]
    B --> C{"触发 IDLE 中断<br/>(帧结束检测)"}
    C -->|"IDLE"| D["计算接收长度<br/>rx_len = BUF_SIZE - DMA_CNDTR"]
    D --> E["UART_StopRxDma()"]
    E --> F["UART_ParseFrame(buf, rx_len)"]
    F --> G{"帧解析结果"}
    G -->|"有效帧"| H["命令分发 → 组装应答<br/>→ UART_StartTxDma()"]
    G -->|"无效帧/空帧"| I["uart_is_busy = false<br/>主循环将重启 DMA RX"]
    H --> J["DMA CH3 发送应答"]
    J --> K{"TC3 中断<br/>(TX 完成)"}
    K --> L["UART_StopTxDma()"]
    L --> M["uart_is_busy = false"]
    M --> N{"uart_reset_pending?"}
    N -->|"是"| O["UART_JumpToBootloader()"]
    N -->|"否"| P["结束 — 等待下一帧"]
```

- **Rx 缓冲区**: uart_rx_buf[32], DMA CH2 外设→存储器, NORMAL 模式
- **帧同步**: USART IDLE 中断检测帧间隔; 帧解析时搜索 0x5A 帧头, 跳过 STOP0 唤醒字节 0x00
- **超时**: USART 硬件 IDLE 检测 (一个字节时长无数据即触发), 无需软件定时器

### 5.2 发送路径 (USART TX ISR)

```mermaid
flowchart TD
    A["UART_StartTxDma()"] --> B["配置 DMA CH3<br/>存储器→USART_TDR"]
    B --> C["清除 TC3 标志<br/>使能 TC3 中断"]
    C --> D["使能 DMA CH3<br/>使能 USART DMA TX REQ"]
    D --> E["DMA 自动逐字节发送"]
    E --> F{"TC3 中断"}
    F --> G["UART_StopTxDma()"]
    G --> H["uart_is_busy = false"]
    H --> I{"uart_reset_pending?"}
    I -->|"是"| J["UART_JumpToBootloader()\n写 BKP magic → NVIC_SystemReset"]
    I -->|"否"| K["结束"]
```

- **Tx 缓冲区**: static tx_dma_buf[16], 由应答组装逻辑一次性填入后启动 DMA
- **发送完成**: TC3 中断清除 uart_is_busy, 同时检查是否有待执行的 Reset 跳转

### 5.3 与主循环的交互

主循环通过读写以下共享标志与 ISR 协作:

| 变量 | 方向 | 说明 |
|------|------|------|
| `flags_reg` (8-bit) | ISR 写入 / 主循环读取 | bit0 (TOUCH_BUZZ_DIS) 和 bit6 (RESET_EN) 由主机写入, 主循环根据其值决定行为 |
| `flags_reg` 只读位 | 主循环更新 / ISR 读取 | bit1~5 由主循环在每个 100ms 节拍刷新, ISR 读取后发往主机 |
| `uart_reset_pending` | ISR 写入 / 主循环读取 | ISR 收到 RESET 后置位, 主循环在安全时机执行跳转 |

> **关键**: 主循环不调用任何阻塞 UART 函数, 所有收发均在中断中完成。

---

## 6. 通讯时序

```mermaid
sequenceDiagram
    participant HOST as 主机
    participant ISR as C011 ISR
    participant LOOP as C011 主循环

    HOST->>ISR: 请求帧 (逐字节接收+解析)
    ISR->>ISR: 组包→检查 XOR→立即应答
    ISR-->>HOST: 应答帧 (同一 ISR 上下文内)
    ISR->>LOOP: 更新共享变量
    Note over LOOP: 下次循环读取

    Note over HOST: 等待 ≥5ms
    HOST->>ISR: 下一请求帧
```

- **帧间超时**: ISR 在收到 HEADER 后 50ms 内未收完整帧, 丢弃并复位接收状态机
- **应答时限**: ISR 在帧校验通过后立刻开始发送应答 (同一 ISR 上下文内, < 100µs)
- **帧间间隔**: 主机应在收到应答后等待 ≥ 5ms 再发下一帧

---

## 7. 通讯示例

### 7.1 读取状态

```
主机 → C011:  5A 01 00 5B
C011 → 主机:  A5 01 03 0C 40 35 XX
              │  │  │  │   │  │
              │  │  │  │   │  └─ XOR
              │  │  │  │   └─ FLAGS = 0x35 = 0011_0101
              │  │  │  │        bit0=1 触摸蜂鸣关闭
              │  │  │  │        bit2=1 右锁打开
              │  │  │  │        bit4=1 充电中
              │  │  │  │        bit5=1 深睡眠
              │  │  └─ ADC_L = 0x40 (低4位=4)
              │  └─ ADC_H = 0x0C (高8位=12)
              └─ ADC = (0x0C<<4)|(0x40>>4) = 196
```

### 7.2 关闭触摸和蜂鸣器

```
主机 → C011:  5A 02 01 01 XX  (bit0=1, 其余=0)
C011 → 主机:  A5 02 01 35 XX  (回读: bit0=1 + 当前硬件状态)
```

### 7.3 固件更新 (跳转 Bootloader, 需要提前写入 RESET_EN=1)

```
主机 → C011:  5A 02 01 40 XX  (先使能复位: bit6=1)
C011 → 主机:  A5 02 01 75 XX  (回读确认)
...
主机 → C011:  5A 7F 00 25
C011 → 主机:  A5 7F 00 DA    (应答后 DMA TX 完成 → ISR 写 BKP magic → NVIC_SystemReset)
                              复位后 C011 检测 magic, 跳转 System Memory Bootloader,
                              主机可通过 STM32 系统 Bootloader 协议 (UART) 烧录固件
```

---

## 8. C011 端帧解析流程

```mermaid
flowchart TD
    A["UART_ParseFrame(buf, len)"] --> B{"len < 3?"}
    B -->|"是"| Z["uart_is_busy = false 返回"]
    B -->|"否"| C["遍历 buf[i], 跳过 0x00"]
    C --> D{"buf[i] == 0x5A<br/>(帧头)?"}
    D -->|"否"| C
    D -->|"是"| E{"剩余字节 ≥ 4<br/>(CMD+LEN+XOR)?"}
    E -->|"否"| Z
    E -->|"是"| F{"帧完整?<br/>i+3+datalen < len?"}
    F -->|"否"| C
    F -->|"是"| G{"XOR 校验通过?"}
    G -->|"否"| C
    G -->|"是"| H{"CMD?"}
    H -->|"READ (0x01)"| I{"datalen == 0?"}
    I -->|"是"| J["ADC_ReadBattery()<br/>组装 7 字节应答帧<br/>→ UART_SendResponse()"]
    I -->|"否"| K["UART_SendNak(BAD_CMD)"]
    H -->|"WRITE (0x02)"| L{"datalen == 1?"}
    L -->|"是"| M["写入 FLAG_WRITABLE_MASK 位<br/>回显 flags_reg<br/>→ UART_SendResponse()"]
    L -->|"否"| K
    H -->|"RESET (0x7F)"| N{"datalen == 0?"}
    N -->|"是"| O{"FLAG_RESET_EN?"}
    O -->|"置位"| P["uart_reset_pending = true<br/>发送 ACK (4 字节)<br/>(DMA TX TC ISR 完成时实际跳转)"]
    O -->|"清除"| Q["UART_SendNak(RST_DENY)"]
    N -->|"否"| K
    H -->|"其他"| K
```

---

## 9. FLAGS 位行为约束

以下行为由 C011 主循环强制执行, 不受主机写入影响:

### 9.1 深度休眠时重置 `TOUCH_BUZZ_DIS`

进入深度休眠 (8 小时无活动且电池供电) 时:
- C011 主循环在 `__WFI()` 前将 `TOUCH_BUZZ_DIS` 强制重置为 `0`
- **原因**: 主机可能已断开 (USB 拔出), 深度休眠唤醒后如果触摸被关闭, 用户无法与设备交互

### 9.2 低功耗前清除 `RESET_EN`

C011 主循环在进入 STOP 低功耗前:
- 如果 `RESET_EN == 1` 且 `sleep_counter >= 10` (1s 空闲), **强制清除 `RESET_EN` 为 `0`**
- **原因**: USART RX 中断会唤醒系统, 唤醒后主循环尚未复位 → RESET_EN 残留可能导致
下一次 RX 中断后意外执行复位; 且主机设 RESET_EN=1 后应先发 RESET 指令,
若未发而系统进入 STOP, 说明主机已放弃复位操作

### 9.3 位约束汇总

| 位 | 约束 | 触发时机 |
|----|------|---------|
| `TOUCH_BUZZ_DIS` (bit0) | → 强制写 `0` | 进入深度休眠前 |
| `RESET_EN` (bit6) | → 强制写 `0` | 进入 STOP 低功耗前 (1s 空闲超时) |

---

## 10. 保留字段与扩展

- **保留位 bit7**: 当前写入必须为 0, 读取忽略
- **保留命令码** `0x03~0x7E`: 暂未使用, 收到后返回 NAK
- **未来可扩展**: 新增命令码、新增 FLAGS 位 (使用 bit7)
