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

