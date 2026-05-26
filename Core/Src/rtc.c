/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    rtc.c
  * @brief   This file provides code for the configuration
  *          of the RTC instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "rtc.h"

/* USER CODE BEGIN 0 */
/**
  ******************************************************************************
  * @defgroup RTC_Configuration RTC 实时时钟配置摘要
  * @brief   MX_RTC_Init() 使用 LSI (32kHz) 作为 RTC 时钟源, 配置 Alarm A 用于空闲超时
  *
  * @section RTC_Clock RTC 时钟源
  *   - LSI = 32kHz, 异步预分频 = 127, 同步预分频 = 255
  *   - ck_spre = 32kHz / ((127+1) × (255+1)) = 0.9766 Hz ≈ 1 秒/次
  *
  * @section RTC_Alarm 闹钟配置
  *   - Alarm A: 通过 @ref BSP_RTC_Alarm_SetDelta() 在运行中动态设置
  *   - 初始状态: 使用 LL_RTC_ALMA_MASK_ALL 屏蔽所有字段, 由主逻辑激活
  *   - 闹钟屏蔽: 日期/星期字段始终屏蔽, 仅使用时分秒匹配, 支持跨午夜
  *   - 闹钟中断: ALRAIE 使能 (受 RTC 写保护管理)
  *   - 闹钟上拉: 禁用 (节省功耗)
  *
  * @section RTC_Backup 备份域
  *   - 备份域由 LSI 供电, 复位时通过 ForceBackupDomainReset() 重新初始化
  *   - PWR_BKP_DR0 用于存储 Bootloader magic value
  *
  * @section NVIC_Priority NVIC 优先级
  *   - RTC_IRQn (Pri=0): 闹钟中断最高优先级响应
  ******************************************************************************
  */
/* USER CODE END 0 */

/* RTC init function */
void MX_RTC_Init(void)
{

  /* USER CODE BEGIN RTC_Init 0 */

  /* USER CODE END RTC_Init 0 */

  LL_RTC_InitTypeDef RTC_InitStruct = {0};
  LL_RTC_TimeTypeDef RTC_TimeStruct = {0};
  LL_RTC_DateTypeDef RTC_DateStruct = {0};
  LL_RTC_AlarmTypeDef RTC_AlarmStruct = {0};

  if(LL_RCC_GetRTCClockSource() != LL_RCC_RTC_CLKSOURCE_LSI)
  {
    LL_RCC_ForceBackupDomainReset();
    LL_RCC_ReleaseBackupDomainReset();
    LL_RCC_SetRTCClockSource(LL_RCC_RTC_CLKSOURCE_LSI);
  }

  /* Peripheral clock enable */
  LL_RCC_EnableRTC();
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_RTC);

  /* RTC interrupt Init */
  NVIC_SetPriority(RTC_IRQn, 0);
  NVIC_EnableIRQ(RTC_IRQn);

  /* USER CODE BEGIN RTC_Init 1 */

  /* USER CODE END RTC_Init 1 */
  RTC_InitStruct.HourFormat = LL_RTC_HOURFORMAT_24HOUR;
  RTC_InitStruct.AsynchPrescaler = 127;
  RTC_InitStruct.SynchPrescaler = 255;
  LL_RTC_Init(RTC, &RTC_InitStruct);
  RTC_TimeStruct.Hours = 0x0;
  RTC_TimeStruct.Minutes = 0x0;
  RTC_TimeStruct.Seconds = 0x0;

  LL_RTC_TIME_Init(RTC, LL_RTC_FORMAT_BCD, &RTC_TimeStruct);
  RTC_DateStruct.WeekDay = LL_RTC_WEEKDAY_MONDAY;
  RTC_DateStruct.Month = LL_RTC_MONTH_JANUARY;
  RTC_DateStruct.Day = 0x1;
  RTC_DateStruct.Year = 0x0;

  LL_RTC_DATE_Init(RTC, LL_RTC_FORMAT_BCD, &RTC_DateStruct);

  /** Enable the Alarm A
  */
  RTC_AlarmStruct.AlarmTime.Hours = 0x0;
  RTC_AlarmStruct.AlarmTime.Minutes = 0x0;
  RTC_AlarmStruct.AlarmTime.Seconds = 0x0;
  RTC_AlarmStruct.AlarmMask = LL_RTC_ALMA_MASK_ALL;  /* 初始禁用, 由main()动态设置 */
  RTC_AlarmStruct.AlarmDateWeekDaySel = LL_RTC_ALMA_DATEWEEKDAYSEL_DATE;
  RTC_AlarmStruct.AlarmDateWeekDay = 0x1;
  LL_RTC_ALMA_Init(RTC, LL_RTC_FORMAT_BCD, &RTC_AlarmStruct);
  /*
   * ALRAIE/RTC输出配置位受写保护控制:
   * LL_RTC_ALMA_Init() 会恢复写保护, 这里单独解锁后再使能闹钟中断
   */
  LL_RTC_DisableWriteProtection(RTC);
  LL_RTC_EnableIT_ALRA(RTC);
  LL_RTC_DisableAlarmPullUp(RTC);
  LL_RTC_EnableWriteProtection(RTC);
  /* USER CODE BEGIN RTC_Init 2 */

  /* USER CODE END RTC_Init 2 */

}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

