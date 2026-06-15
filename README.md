# Kigurumi头壳电磁锁控制板

This project is documented in **Chinese ONLY**. Use AI translators to read the documents if necessary.

本项目是基于 STM32C011F6P6 的 kigurumi 头壳双电磁锁控制系统。

本项目代码中非第三方开源代码全部使用deepseek-v4生成。

---

## 项目简介

本系统是 kigurumi 头壳的电磁锁控制核心，负责：

- **双触摸传感器解锁** — 两个TTP223触摸按键同时触发后，经确认延时驱动电磁锁开锁
- **超级电容储能驱动** — BQ25173 充电管理 + 5F 超级电容，降低对电源电流的需求
- **双电源自动切换** — TPS2116 在外接 5V（相机电池组降压）和备用 9V 干电池之间自动选择
- **低功耗休眠体系** — 三级功耗管理：运行 → STOP0 浅睡(1s 空闲) → STOP0 深睡(8h 无活动)
- **UART 上位机通信** — 全中断驱动的二进制帧协议，支持状态读取、手动上锁（禁止触摸解锁）、固件更新(OTA)

### 硬件概要

| 组件 | 型号 | 功能 |
|------|------|------|
| MCU | STM32C011F6P6 | Cortex-M0+, 32KB Flash, 6KB SRAM |
| 充电管理 | BQ25173DSGR | 超级电容充电器, 100mA CC, 5.0V 终止 |
| 超级电容 | CHP5R5L505R-TW | 5.5V / 5F, 储能 40J, 单次开锁仅需 6J |
| 电源选择 | TPS2116DRLR | 双输入自动切换 |
| 降压稳压 | MP2322GQH | 9V 干电池→5V |
| 3.3V 稳压 | TMI3101D | 5V→3.3V (MCU + 逻辑供电) |
| 驱动 MOS | AONR21357| PMOS 负载开关, 超级电容直驱电磁锁 |
| 电磁锁 | XG4031 | DC 5V / 2A × 2, 自带门状态微动开关 |

---

## 软件架构

```mermaid
flowchart LR
    subgraph MainLoop["主循环 (100ms tick)"]
        direction TB
        A["喂 WWDG"] --> B["重启 DMA RX(若空闲)"]
        B --> C["GPIO 重同步 touch flag"]
        C --> D{"RTC 闹钟重置条件?"}
        D -->|"有活动: 触摸/锁开/USB供电"| D1["重设 RTC 闹钟<br/>(IDLE_TIMEOUT_SEC)"]
        D -->|"无活动"| D2["自动清除<br/>TOUCH_BUZZ_DIS"]
        D1 --> E{"TOUCH_BUZZ_DIS?"}
        D2 --> E
        E -->|"未禁止"| F{"touch1 & touch2?"}
        E -->|"已禁止"| G["刷新硬件 flags"]
        F -->|"双触摸"| F1["蜂鸣确认 → 1s保持 → 开锁"]
        F -->|"单触摸"| F2["短促警告蜂鸣"]
        F -->|"无触摸"| F3["关闭外设 空闲态"]
        F1 --> G
        F2 --> G
        F3 --> G
        G --> H["LL_mDelay(100)"]
        H --> I{"sleep_counter >= 10?"}
        I -->|"否"| A
        I -->|"是"| J{"深度休眠条件?<br/>RTC闹钟+电池+锁关闭+无触摸"}
        J -->|"是"| K["STOP0 深睡<br/>(8h超时)"]
        J -->|"否"| L["STOP0 浅睡<br/>(1s空闲)"]
        K --> M{"__WFI 唤醒源?"}
        L --> N{"__WFI 唤醒源?"}
        M -->|"UART"| O["处理帧 → 继续深睡"]
        M -->|"触摸"| P["唤醒序列: 读取电池 → 充电等待 → 蜂鸣3声"]
        N --> Q["ADC 读取电池 → 回到循环"]
        P --> A
        O --> A
        Q --> A
    end
```

### 状态机

主循环每 100ms 执行一轮，根据 `touch1`/`touch2` 的状态决定行为：

```mermaid
stateDiagram-v2
    [*] --> 空闲态

    state "每轮循环 100ms" as Tick {
        state "FORCE 强制解锁" as force_unlock

        state 空闲态 : 两个触摸均未触发\n关闭 TIM14 时钟\n关闭锁驱动\n使能充电
        state 单触摸 : 仅一个触摸触发\n蜂鸣 1 声 (短促警告)\n重置 sleep_counter
        state 双触摸 : 两个触摸同时触发\n重置 sleep_counter

        state 双触摸确认 {
            [*] --> 蜂鸣 : 蜂鸣 2 声(确认)
            蜂鸣 --> 充电中提示 : BQ25173_CHG=HIGH
            充电中提示 --> 1秒保持 : 延迟 100ms 后蜂鸣 1 声(提示等待)
            蜂鸣 --> 1秒保持 : BQ25173_CHG=LOW
            1秒保持 --> 松手放弃 : 每 100ms 检测\n中途任一松手则放弃
            1秒保持 --> 执行开锁 : 1 秒内持续双触摸\n且超级电容就绪
        }

        空闲态 --> 单触摸 : 仅一个触摸触发
        空闲态 --> 双触摸 : 两个触摸同时触发
        单触摸 --> 空闲态 : 触摸释放
        单触摸 --> 双触摸 : 另一触摸也触发
        双触摸 --> 空闲态 : 松手放弃 或 开锁完成
    }

    state 空闲计时 {
        [*] --> 累计 : sleep_counter++
        累计 --> STOP0浅睡 : sleep_counter >= 10\n(1 秒无触摸)
        STOP0浅睡 --> 累计 : EXTI 唤醒 (重置计数)
        STOP0浅睡 --> STOP0深睡 : RTC 闹钟触发 + 电池供电\n+ 锁关闭 + 无触摸
        STOP0深睡 --> [*] : 触摸唤醒 → 充电等待 → 蜂鸣 3 声
        STOP0深睡 --> [*] : 串口唤醒 → 处理帧 → 继续深睡
    }

    空闲态 --> 空闲计时 : 触摸释放后无触摸
    单触摸 --> 空闲计时 : 触摸释放后无触摸
    双触摸 --> 空闲计时 : 开锁完成或松手
```

### 低功耗策略

| 级别 | 触发条件 | 功耗 | 唤醒源 | 说明 |
|------|---------|------|--------|------|
| **运行** | 正常操作 | 正常 | — | SYSCLK=1.5MHz, HSI/32 |
| **STOP0 浅睡** | 1 秒无触摸 | 低 | EXTI0/1(触摸), EXTI6(电源), EXTI12(串口), RTC闹钟 | 关闭 HSI, 保留 LSI+RTC |
| **STOP0 深睡** | 8 小时无活动 + 电池供电 + 锁关闭 | 最低 | EXTI0/1(触摸), EXTI12(串口) | 额外关闭充电器, 唤醒后蜂鸣提示并等待电容充满 |

STOP0 进入前关闭 PA12 remap（将 USART1_RX 从 PA10 解复用回 PA12），使 PA12 恢复为EXTI12 + 上拉状态，利用 EXTI12 下降沿作为 STOP0 的串口唤醒源。唤醒后重新使能 PA12 remap 恢复通信。上位机可通过发送一帧0x00进行唤醒。

### 中断系统

所有 ISR 优先级均为 0（最高），不嵌套：

| ISR | 触发源 | 操作 |
|-----|--------|------|
| `EXTI0_1_IRQHandler` | PA0/PA1 双沿 | 更新 `touch1`/`touch2` |
| `EXTI4_15_IRQHandler` | PA6 双沿 (电源切换) / PA12 下降沿 (STOP0 串口唤醒) | 更新 `power_good` / 设 `uart_woke_from_deep_sleep` |
| `RTC_IRQHandler` | 闹钟 A | 设 `rtc_alarm_fired = true` |
| `USART1_IRQHandler` | IDLE (帧结束) / ORE/FE/NE (错误) | 计算 DMA 接收长度 → `UART_ParseFrame()` → 应答 |
| `DMA1_Channel2_3_IRQHandler` | TC3 (TX 完成) | 清 `uart_is_busy`，若 `uart_reset_pending` 则执行 Bootloader 跳转 |

### 触摸解锁流程

```mermaid
flowchart TD
    A["touch1↑ + touch2↑"] --> B["蜂鸣 2 声<br/>(双触摸确认提示)"]
    B --> C{"BQ25173_STAT<br/>(超级电容充电状态?)"}
    C -->|"HIGH (充电中)"| D["LL_mDelay(100) 区分间隙<br/>蜂鸣 1 声 (提示等待电容充能)"]
    C -->|"LOW (充电完成)"| E["1 秒持续触摸确认<br/>(for loop ×10, 每 100ms 检查)"]
    D --> E
    E --> F{"中途任一松手?<br/>(touch sync 检测 GPIO)"}
    F -->|"松手"| G["→ 空闲态<br/>(放弃本次解锁)"]
    F -->|"持续双触摸 1 秒"| H{"BSP_Charger_IsChargeDone()<br/>(超级电容是否就绪?)"}
    H -->|"否"| G
    H -->|"是"| I["BSP_Lock_PulseOpen()<br/>关充电器 → 300ms 锁脉冲 → 开充电器<br/>→ 解锁完成"]
    I --> J["→ 空闲态"]
```

### 蜂鸣器反馈

板载无源蜂鸣器通过 TIM14_CH1 (PA4) 输出 1kHz PWM 驱动，不同场景使用特定蜂鸣次数传达设备状态：

| 蜂鸣次数 | 场景 | 说明 |
|----------|------|------|
| **1 声** | 单触摸确认 | 仅一个触摸传感器触发（误触或单手操作），电容未充满则不动作 |
| **2 声** | 双触摸确认 | 两个触摸传感器同时触发，进入解锁确认等待 |
| **3 声** | 电容充电中 | 紧随双触摸蜂鸣后，间隔 100ms 额外一响，提示超级电容尚未充满，用户需保持触摸等待 |
| **3 声** | 深睡唤醒就绪 | 从 8 小时深度休眠中触摸唤醒，超级电容充满后三响提示系统就绪 |
| **5 声** | 电池低压警告 | 9V 备用电池电压过低（ADC 原始值 < 800，大约为6V），提醒更换干电池 |

每声蜂鸣：100ms 鸣响 / 100ms 静默间隔。蜂鸣期间每 100ms 刷新 WWDG 防止长序列触发看门狗复位。蜂鸣结束后关闭 TIM14 时钟以节省功耗。

### UART 通信

详见 [docs/uart_protocol.md](docs/uart_protocol.md)。通信特点：

- **全中断驱动** — 帧接收与应答全部在 USART1 ISR 中完成，不阻塞主循环
- **DMA + IDLE 检测** — DMA CH2 接收，USART IDLE 中断检测帧结束
- **二进制帧** — 上位机→C011 帧头 `0x5A`，C011→上位机帧头 `0xA5`，XOR 校验
- **命令**: READ (0x01) 读取状态，WRITE (0x02) 写入标志位，RESET (0x7F) 跳转 Bootloader

### 电子锁

上位机可通过 `WRITE_FLAGS` 命令设置 `TOUCH_BUZZ_DIS` 位远程静音所有触摸相关蜂鸣，同时关闭触摸开关，实现类似“上锁”的功能。深度休眠唤醒和电池低压告警不受此限制，并会强制解除上锁状态。只有连接至上位机并使用外部5V电源供电时才能锁定，未连接至上位机时无法上锁。

---

## 目录结构

```
lock_control_board_v2/
├── Core/                       # STM32CubeMX 生成 (HAL/LL 外设初始化)
│   ├── Inc/                    #   头文件 (保留 CubeMX USER CODE 区域)
│   └── Src/                    #   源文件 (main.c, gpio.c, adc.c, ...)
├── bsp/                        # 板级支持包 (用户代码)
│   ├── bsp_buzzer.c/h          #   蜂鸣器驱动 (TIM14 PWM)
│   ├── bsp_lock.c/h            #   电磁锁驱动 + BQ25173 充电器控制
│   ├── bsp_rtc_alarm.c/h       #   RTC 闹钟驱动
│   └── uart_protocol.c/h       #   UART 协议栈 (全中断驱动)
├── Drivers/                    # STM32 LL 库 + CMSIS (STMicroelectronics / ARM 版权)
│   ├── STM32C0xx_HAL_Driver/   #   BSD-3-Clause
│   └── CMSIS/                  #   Apache 2.0
├── docs/
│   └── uart_protocol.md        #   UART 通信协议详细文档
├── tools/
│   └── uart_host_test.py       #   上位机测试工具 (Python, pyserial)
├── startup_stm32c011xx.s       #   启动代码 (STMicroelectronics)
├── STM32C011XX_FLASH.ld        #   链接脚本
├── Makefile                    #   GCC Makefile 构建系统
├── LICENSE                     #   MIT 许可证
└── NOTICE                      #   第三方组件版权声明
```

---

## 构建与烧录

### 工具链

- **编译器**: Arm GNU Toolchain (`arm-none-eabi-gcc`)，GCC 15.x
- **构建**: GNU Make
- **烧录**: STM32CubeProgrammer / ST-LINK / 通过 UART Bootloader

### 编译

```bash
# 生产模式 (DEBUG_FAST_IDLE=0)
make clean
make

# 调试模式 (快速空闲, SLEEP 替代 STOP0, 不使能 WWDG)
# 在 Core/Inc/main.h 中将 DEBUG_FAST_IDLE 改为 1, 然后编译
```

输出文件位于 `build/`:
- `lock_control_board_v2.elf` — ELF 调试文件
- `lock_control_board_v2.hex` — Intel HEX
- `lock_control_board_v2.bin` — 原始二进制

### OTA 固件更新

OTA 通过跳转 STM32C0 片内 System Memory Bootloader (地址 `0x1FFF0000`)实现：

1. 上位机发送 `WRITE_FLAGS` 设置 `RESET_EN = 1`
2. 上位机发送 `RESET` 命令
3. C011 应答后写 BKP magic → NVIC_SystemReset
4. 复位后 `UART_Bootloader_CheckAndJump()` 检测 magic → 跳转 System Memory
5. 上位机通过 STM32 Bootloader 协议烧录新固件

上位机测试工具可直接执行完整测试流程（暂无烧录功能）：
```bash
python tools/uart_host_test.py COMX boot
```

---

## 调试模式 vs 生产模式

通过 `Core/Inc/main.h` 中的 `DEBUG_FAST_IDLE` 宏切换：

| 特性 | 调试模式 (1) | 生产模式 (0) |
|------|-------------|-------------|
| 空闲超时 | 60 秒 | 8 小时 |
| 低功耗模式 | SLEEP | STOP0 |
| WWDG 看门狗 | 不使能 (方便断点调试) | 使能 |

---

## 许可证

本项目原创代码 (`bsp/`, `tools/`, `docs/`, `Bootloader/`, Core 中 USER CODE 区域) 使用 **MIT 许可证**。

第三方组件保留其原始许可证：
- STM32 LL Drivers → BSD-3-Clause (STMicroelectronics)
- CMSIS → Apache 2.0 (ARM Limited)
- CubeMX 生成代码 → ST / BSD-3-Clause (STMicroelectronics)

详见 [LICENSE](LICENSE) 和 [NOTICE](NOTICE)。
