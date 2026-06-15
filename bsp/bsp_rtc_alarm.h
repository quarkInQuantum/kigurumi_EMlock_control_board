/**
  ******************************************************************************
  * @file    bsp_rtc_alarm.h
  * @brief   RTC 闹钟 A 驱动头文件
  *
  *          时钟源: LSI = 32kHz, ck_spre = 32kHz / 128 / 256 ≈ 1Hz
  *          RTC 时间格式: BCD, 24 小时制, 初始 00:00:00
  *          闹钟屏蔽日期/星期字段, 仅匹配时分秒, 支持跨午夜
  *          精确度: ±1 秒
  ******************************************************************************
  */
#ifndef BSP_RTC_ALARM_H
#define BSP_RTC_ALARM_H

#include <stdbool.h>
#include <stdint.h>

/** @defgroup BSP_RTC_Alarm RTC 闹钟驱动函数
  * @{
  */
/** @brief 设置 RTC 闹钟在当前时间 + delta_sec 秒后触发
  * @param  delta_sec: 延迟秒数 (0 ~ 86399)
  * @note   内部 BCD ↔ 二进制转换后计算目标时间
  * @note   操作闹钟寄存器前需解锁 RTC 写保护, 等待 ALRAWF 就绪
  * @note   闹钟屏蔽日期/星期 (LL_RTC_ALMA_MASK_DATEWEEKDAY), 支持跨午夜
  * @retval true  闹钟设置成功
  * @retval false ALRAWF 超时, 闹钟未设置 (调用方可选择重试)
  */
bool BSP_RTC_Alarm_SetDelta(uint32_t delta_sec);
/**
  * @}
  */

#endif /* BSP_RTC_ALARM_H */
