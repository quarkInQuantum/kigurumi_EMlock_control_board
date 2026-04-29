#include "bsp_rtc_alarm.h"
#include "main.h"
#include "rtc.h"

static uint8_t bcd2bin(uint8_t bcd) { return (bcd >> 4) * 10 + (bcd & 0x0F); }
static uint8_t bin2bcd(uint8_t bin) { return ((bin / 10) << 4) | (bin % 10); }

/* 设置RTC闹钟: 从当前时间起 delta_sec 秒后触发 */
void BSP_RTC_Alarm_SetDelta(uint32_t delta_sec)
{
    uint32_t tr = LL_RTC_TIME_Get(RTC);
    uint8_t h_bcd = (tr >> 16) & 0x3FU;
    uint8_t m_bcd = (tr >> 8) & 0x7FU;
    uint8_t s_bcd = tr & 0x7FU;

    uint32_t total = bcd2bin(h_bcd) * 3600
                   + bcd2bin(m_bcd) * 60
                   + bcd2bin(s_bcd)
                   + delta_sec;
    total %= 86400;

    LL_RTC_ALMA_Disable(RTC);
    LL_RTC_ALMA_SetHour(RTC, bin2bcd((total / 3600) % 24));
    LL_RTC_ALMA_SetMinute(RTC, bin2bcd((total / 60) % 60));
    LL_RTC_ALMA_SetSecond(RTC, bin2bcd(total % 60));
    LL_RTC_ALMA_SetMask(RTC, LL_RTC_ALMA_MASK_NONE);
    LL_RTC_ClearFlag_ALRA(RTC);
    LL_RTC_EnableIT_ALRA(RTC);
    LL_RTC_ALMA_Enable(RTC);
}
