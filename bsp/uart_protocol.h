/**
  ******************************************************************************
  * @file    uart_protocol.h
  * @brief   UART 通信协议头文件 — 帧格式定义、标志位掩码、API 声明
  *
  *          通信参数: 115200bps, 8N1, 无流控, DMA + IDLE 中断接收
  *
  *          帧格式:
  *          | HEADER  | CMD   | LEN  | DATA[0..LEN-1] | XOR  |
  *          | 0x5A/A5 | 1Byte | 1Byte| N Bytes        | 1Byte|
  *          上位机→STM32C0 帧头 0x5A, STM32C0→上位机 帧头 0xA5
  *          XOR = HEADER ^ CMD ^ LEN ^ DATA[0] ^ ... ^ DATA[LEN-1]
  *
  *          命令:
  *          | READ  (0x01) | 上位机→C011 | 读取电池电压+硬件状态 |
  *          | WRITE (0x02) | 上位机→C011 | 写入可写标志位        |
  *          | RESET (0x7F) | 上位机→C011 | 请求进入 Bootloader    |
  *          | NAK   (0x00) | C011→上位机  | 错误应答 (1字节错误码) |
  *
  *          DMA 缓冲区: RX [32 字节] + TX [16 字节]
  ******************************************************************************
  */
#ifndef UART_PROTOCOL_H
#define UART_PROTOCOL_H

#include <stdbool.h>
#include <stdint.h>

/** @defgroup UART_Frame_Constants 帧协议常量
  * @{
  */
#define UART_HEADER_HOST     0x5AU /*!< 上位机请求帧头标识                       */
#define UART_HEADER_C011     0xA5U /*!< STM32C011 应答帧头标识                    */
#define UART_CMD_READ        0x01U /*!< READ 命令 — 读取电池电压和硬件状态        */
#define UART_CMD_WRITE       0x02U /*!< WRITE 命令 — 写入可写标志位               */
#define UART_CMD_RESET       0x7FU /*!< RESET 命令 — 请求跳转 System Memory Bootloader */
#define UART_CMD_NAK         0x00U /*!< NAK 命令 — 错误应答帧                     */
#define UART_RX_BUF_SIZE     32U  /*!< DMA 接收缓冲区大小 (字节)                 */
#define UART_TX_BUF_SIZE     16U  /*!< DMA 发送缓冲区大小 (字节)                 */
/**
  * @}
  */

/** @defgroup UART_NAK_Codes NAK 错误码
  * @{
  */
#define UART_NAK_BAD_CMD     0x01U /*!< 无效命令 (CMD 未识别)                     */
#define UART_NAK_BAD_XOR     0x02U /*!< XOR 校验错误                              */
#define UART_NAK_RST_DENY    0x03U /*!< 复位被拒绝 (RESET_EN 标志未设置)           */
#define UART_NAK_TIMEOUT     0x04U /*!< 超时错误 (预留)                           */
/**
  * @}
  */

/** @defgroup UART_FLAGS_Masks FLAGS 位掩码 (uart_flags_reg)
  * @{
  */
#define FLAG_TOUCH_BUZZ_DIS  0x01U /*!< bit0: 触摸蜂鸣关闭标志  (R/W)             */
#define FLAG_LOCK_LEFT       0x02U /*!< bit1: 左锁状态           (R)              */
#define FLAG_LOCK_RIGHT      0x04U /*!< bit2: 右锁状态           (R)              */
#define FLAG_TPS2116_ST      0x08U /*!< bit3: TPS2116 电源选择    (R) 1=USB,0=电池 */
#define FLAG_BQ25173_CHG     0x10U /*!< bit4: BQ25173 充电状态    (R) 1=充电中     */
#define FLAG_DEEP_SLEEP      0x20U /*!< bit5: 深度休眠状态        (R)              */
#define FLAG_RESET_EN        0x40U /*!< bit6: 允许软件复位       (R/W)             */
#define FLAG_RSVD            0x80U /*!< bit7: 保留               (—)              */

#define FLAG_WRITABLE_MASK   (FLAG_TOUCH_BUZZ_DIS | FLAG_RESET_EN) /*!< 上位机可写位掩码 */
/**
  * @}
  */

/** @defgroup UART_Bootloader Bootloader 跳转常量
  * @{
  */
#define BOOTLOADER_MAGIC     0x5A5AU /*!< PWR BKP 寄存器 magic, 复位后据此跳转 Bootloader */
/**
  * @}
  */

/** @defgroup UART_Shared_Vars 共享变量 (ISR ↔ 主循环)
  * @{
  */
extern volatile bool    uart_is_busy;               /*!< DMA 收发忙标志                       */
extern volatile uint8_t uart_flags_reg;             /*!< 8-bit 标志寄存器 @ref UART_FLAGS_Masks */
extern volatile bool    uart_reset_pending;         /*!< 待执行复位跳转, DMA TX ISR 完成后执行  */
extern volatile bool    uart_woke_from_deep_sleep;  /*!< 深度睡眠被 UART 唤醒标记              */

extern volatile uint8_t uart_rx_buf[UART_RX_BUF_SIZE];       /*!< DMA CH2 接收缓冲区 (32 字节, volatile)   */
extern uint8_t uart_tx_buf[UART_TX_BUF_SIZE];       /*!< ISR 组装发送帧缓冲区 (16 字节)         */
/**
  * @}
  */

/** @defgroup UART_API API 函数声明
  * @{
  */
void UART_StartRxDma(void);
void UART_StopRxDma(void);
void UART_StartTxDma(const uint8_t *data, uint8_t len);
void UART_StopTxDma(void);
void UART_ParseFrame(const volatile uint8_t *buf, uint16_t len);
void UART_UpdateHardwareFlags(void);
void UART_JumpToBootloader(void);
void UART_Bootloader_CheckAndJump(void);
/**
  * @}
  */

#endif /* UART_PROTOCOL_H */
