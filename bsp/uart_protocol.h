#ifndef UART_PROTOCOL_H
#define UART_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

/* ── 帧常量 ──────────────────────────────────────────── */
#define UART_HEADER_HOST     0x5AU
#define UART_HEADER_C011     0xA5U
#define UART_CMD_READ        0x01U
#define UART_CMD_WRITE       0x02U
#define UART_CMD_RESET       0x7FU
#define UART_CMD_NAK         0x00U
#define UART_RX_BUF_SIZE     32U
#define UART_TX_BUF_SIZE     16U

/* ── NAK 错误码 ──────────────────────────────────────── */
#define UART_NAK_BAD_CMD     0x01U
#define UART_NAK_BAD_XOR     0x02U
#define UART_NAK_RST_DENY    0x03U
#define UART_NAK_TIMEOUT     0x04U

/* ── FLAGS 位掩码 ────────────────────────────────────── */
#define FLAG_TOUCH_BUZZ_DIS  0x01U   /* bit0: 触摸/蜂鸣关闭     R/W */
#define FLAG_LOCK_LEFT       0x02U   /* bit1: 左锁状态          R   */
#define FLAG_LOCK_RIGHT      0x04U   /* bit2: 右锁状态          R   */
#define FLAG_TPS2116_ST      0x08U   /* bit3: TPS2116 电源       R   */
#define FLAG_BQ25173_CHG     0x10U   /* bit4: BQ25173 充电状态   R   */
#define FLAG_DEEP_SLEEP      0x20U   /* bit5: 深度睡眠           R   */
#define FLAG_RESET_EN        0x40U   /* bit6: 允许复位           R/W */
#define FLAG_RSVD            0x80U   /* bit7: 保留               —   */

/* ── 可写位掩码 ──────────────────────────────────────── */
#define FLAG_WRITABLE_MASK   (FLAG_TOUCH_BUZZ_DIS | FLAG_RESET_EN)

/* ── 共享变量 (ISR ↔ 主循环) ──────────────────────────── */
extern volatile bool    uart_is_busy;              /* DMA 接收/发送进行中       */
extern volatile uint8_t uart_flags_reg;            /* 8-bit 标志寄存器          */
extern volatile bool    uart_reset_pending;        /* 待执行复位跳转(ISR用)     */
extern volatile bool    uart_woke_from_deep_sleep; /* ISR: 深度睡眠中被 UART 唤醒 */

/* ── 数据缓冲区 ──────────────────────────────────────── */
extern uint8_t uart_rx_buf[UART_RX_BUF_SIZE];  /* DMA 接收缓冲区 */
extern uint8_t uart_tx_buf[UART_TX_BUF_SIZE];  /* ISR 组装的发送缓冲区 */

/* ── Bootloader 跳转 ────────────────────────────────── */
#define BOOTLOADER_MAGIC     0x5A5AU   /* PWR BKP 寄存器 magic value */

/* ── API ─────────────────────────────────────────────── */
void UART_StartRxDma(void);                   /* 启动 DMA 接收 + IDLE 中断   */
void UART_UpdateHardwareFlags(void);          /* 刷新 flags_reg bit1~5 硬件值 */
void UART_JumpToBootloader(void);             /* 写 BKP magic + NVIC_SystemReset */
void UART_Bootloader_CheckAndJump(void);      /* 复位后 early-init 检测并跳转  */

/* ── ISR 调用的内部函数 ───────────────────────────────── */
void UART_StopRxDma(void);                    /* 停止接收 DMA                */
void UART_StartTxDma(const uint8_t *data, uint8_t len);  /* 启动 DMA 发送  */
void UART_StopTxDma(void);                    /* 停止发送 DMA                */
void UART_ParseFrame(const uint8_t *buf, uint16_t len);  /* 帧解析 + 分发   */

#endif /* UART_PROTOCOL_H */
