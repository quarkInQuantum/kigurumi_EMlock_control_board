/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    wwdg.c
  * @brief   This file provides code for the configuration
  *          of the WWDG instances.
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
#include "wwdg.h"

/* USER CODE BEGIN 0 */
/**
  ******************************************************************************
  * @defgroup WWDG_Configuration WWDG 窗口看门狗配置摘要
  * @brief   MX_WWDG_Init() 配置独立看门狗, 生产模式下超时约 1.05 秒
  *
  * @section WWDG_Config_Summary 配置摘要
  *   | 参数          | 值                                   | 说明                          |
  *   |--------------|--------------------------------------|------------------------------|
  *   | 时钟         | PCLK1 = 1.5MHz                      | APB1 总线时钟                  |
  *   | 预分频       | 128                                  | tick = 4096×128/1.5MHz ≈ 349.5ms |
  *   | 窗口值       | 0x7F (127)                          | 允许任意时刻刷新 (无窗口限制)     |
  *   | 重装载值     | @ref APP_WWDG_RELOAD_COUNTER (0x42) | 超时 = (127-66)×349.5ms ≈ 1.05s |
  *
  * @section WWDG_Feeding 喂狗策略
  *   - 主循环每轮开头刷新一次 (约 100ms 间隔)
  *   - 长延时 (蜂鸣、锁脉冲) 前额外刷新
  *   - 调试模式 (DEBUG_FAST_IDLE=1): 不使能 WWDG
  *   - 生产模式 (DEBUG_FAST_IDLE=0): 使能 WWDG
  *
  * @section WWDG_Enable 使能控制
  *   - 由 DEBUG_FAST_IDLE 宏控制:
  *     - 调试模式: 不使能, 方便单步调试 (否则 WWDG 会在断点时复位)
  *     - 生产模式: 使能, 确保异常冻结时 1 秒内自动复位
  ******************************************************************************
  */
/* USER CODE END 0 */

/* WWDG init function */
void MX_WWDG_Init(void)
{

  /* USER CODE BEGIN WWDG_Init 0 */

  /* USER CODE END WWDG_Init 0 */

  /* Peripheral clock enable */
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_WWDG);

  /* USER CODE BEGIN WWDG_Init 1 */

  /* USER CODE END WWDG_Init 1 */
  /*
   * WWDG 超时配置:
   *   PCLK1=1.5MHz, tick=4096*128/PCLK1≈349.5ms
   *   counter=0x42 时约 3 个 tick 后复位, 即约 1.05s
   *   window=0x7F 表示允许在任意时刻刷新, 避免长延时前喂狗触发窗口错误
   */
  LL_WWDG_SetPrescaler(WWDG, LL_WWDG_PRESCALER_128);
  LL_WWDG_SetWindow(WWDG, 0x7FU);
  LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
#if !DEBUG_FAST_IDLE
  LL_WWDG_Enable(WWDG);
#endif
  /* USER CODE BEGIN WWDG_Init 2 */

  /* USER CODE END WWDG_Init 2 */

}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

