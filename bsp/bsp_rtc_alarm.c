/**
  ******************************************************************************
  * @file    bsp_rtc_alarm.c
  * @brief   RTC 闹钟 A 驱动实现
  * @note    使用 RTC Alarm A + LSI 实现软件可编程超时闹钟
  *          - RTC 时间格式: BCD, 24 小时制
  *          - 闹钟精度: 1 秒 (ck_spre = 32kHz / 128 / 256 ≈ 1Hz)
  *          - 闹钟屏蔽: 日期/星期不参与比较, 仅匹配时分秒, 支持跨午夜
  *          - 写保护: 操作前必须解锁, 完成后恢复保护
  ******************************************************************************
  */
#include "bsp_rtc_alarm.h"
#include "main.h"
#include "rtc.h"

/** @brief BCD → 二进制转换 (00~59) */
static uint8_t bcd2bin(uint8_t bcd) { return (bcd >> 4) * 10 + (bcd & 0x0F); }
/** @brief 二进制 → BCD 转换 (0~99) */
static uint8_t bin2bcd(uint8_t bin) { return ((bin / 10) << 4) | (bin % 10); }

/**
  * @brief  设置 RTC 闹钟在当前时间 + delta_sec 秒后触发
  * @param  delta_sec: 延迟秒数 (0 ~ 86399)
  * @note   操作序列:
  *          1. 读取 RTC_TR (BCD 格式的当前时分秒)
  *          2. BCD → 二进制 → 加偏移 → 取模 86400 → 二进制 → BCD
  *          3. 解锁写保护 → 关闹钟 → 等待 ALRAWF → 更新闹钟寄存器
  *          4. 设 LL_RTC_ALMA_MASK_DATEWEEKDAY (屏蔽日期/星期, 仅匹配时分秒)
  *          5. 清 ALRAF → 开 ALRAIE → 开闹钟 → 恢复写保护
  * @retval true  闹钟设置成功
  * @retval false ALRAWF 超时, 闹钟未设置
  */
bool BSP_RTC_Alarm_SetDelta(uint32_t delta_sec)
{
    /* 读取 RTC 当前时间 (BCD 格式), 提取时分秒 */
    uint32_t tr = LL_RTC_TIME_Get(RTC);
    uint8_t h_bcd = (tr >> 16) & 0x3FU;
    uint8_t m_bcd = (tr >> 8) & 0x7FU;
    uint8_t s_bcd = tr & 0x7FU;

    /* BCD → 二进制 → 加偏移 → 取模 86400 (处理跨午夜) */
    uint32_t total = bcd2bin(h_bcd) * 3600
                   + bcd2bin(m_bcd) * 60
                   + bcd2bin(s_bcd)
                   + delta_sec;
    total %= 86400;

    /* 操作闹钟寄存器前需关闭写保护, 先禁用闹钟 */
    LL_RTC_DisableWriteProtection(RTC);
    LL_RTC_ALMA_Disable(RTC);

    /* 等待 ALRAWF (闹钟写就绪) 标志, 超时保护避免死锁 */
    uint32_t timeout = 100000U;
    while (LL_RTC_IsActiveFlag_ALRAW(RTC) == 0U) {
        if (timeout-- == 0U) {
            LL_RTC_EnableWriteProtection(RTC);
            return false;
        }
    }

    /* 写入闹钟时分秒 (二进制→BCD), 屏蔽日期/星期以支持跨午夜 */
    LL_RTC_ALMA_SetHour(RTC, bin2bcd((total / 3600) % 24));
    LL_RTC_ALMA_SetMinute(RTC, bin2bcd((total / 60) % 60));
    LL_RTC_ALMA_SetSecond(RTC, bin2bcd(total % 60));
    LL_RTC_ALMA_SetMask(RTC, LL_RTC_ALMA_MASK_DATEWEEKDAY);
    LL_RTC_ClearFlag_ALRA(RTC);
    LL_RTC_EnableIT_ALRA(RTC);
    LL_RTC_ALMA_Enable(RTC);
    LL_RTC_EnableWriteProtection(RTC);
    return true;
}
