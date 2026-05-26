/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    tim.c
  * @brief   This file provides code for the configuration
  *          of the TIM instances.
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
#include "tim.h"

/* USER CODE BEGIN 0 */
/**
  ******************************************************************************
  * @defgroup TIM_Configuration TIM14 定时器配置摘要
  * @brief   MX_TIM14_Init() 配置 TIM14_CH1 (PA4) 为蜂鸣器 PWM 输出
  *
  * @section TIM14_Config_Summary 配置摘要
  *   | 参数          | 值                          | 说明                    |
  *   |--------------|-----------------------------|-------------------------|
  *   | 时钟         | APB1 = 1.5MHz               | TIM14 挂 APB2          |
  *   | 预分频       | 0 (÷1)                      | TIM14_CNT 时钟 = 1.5MHz |
  *   | 自动重装载   | 1499 (ARR = 1500-1)         | PWM 频率 = 1.5MHz/1500 = 1kHz |
  *   | 计数模式     | 向上计数                     |                         |
  *   | PWM 模式     | PWM 模式 1                  | CNT<CCR=HIGH, CNT>=CCR=LOW |
  *   | 输出极性     | 高电平有效                   |                         |
  *   | 占空比       | 动态设定 (默认 CCR=0, 静音)  | 50% 时 BSP_Buzzer_BeepTimes() 设 CCR=750 |
  *   | 通道         | CH1 → PA4 (AF4)            | 推挽输出, 无上下拉        |
  *
  * @section TIM14_Power 功耗管理
  *   - 空闲时: 主循环关闭 TIM14 时钟 (LL_APB2_GRP1_DisableClock) 以节省功耗
  *   - 蜂鸣时: BSP_Buzzer_BeepTimes() 临时使能时钟 → PWM 输出 → 关闭时钟
  ******************************************************************************
  */
/* USER CODE END 0 */

/* TIM14 init function */
void MX_TIM14_Init(void)
{

  /* USER CODE BEGIN TIM14_Init 0 */

  /* USER CODE END TIM14_Init 0 */

  LL_TIM_InitTypeDef TIM_InitStruct = {0};
  LL_TIM_OC_InitTypeDef TIM_OC_InitStruct = {0};

  LL_GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* Peripheral clock enable */
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM14);

  /* USER CODE BEGIN TIM14_Init 1 */

  /* USER CODE END TIM14_Init 1 */
  TIM_InitStruct.Prescaler = 0;
  TIM_InitStruct.CounterMode = LL_TIM_COUNTERMODE_UP;
  TIM_InitStruct.Autoreload = 1500 - 1;  // 1.5MHz / 1500 = 1kHz PWM for buzzer
  TIM_InitStruct.ClockDivision = LL_TIM_CLOCKDIVISION_DIV1;
  LL_TIM_Init(TIM14, &TIM_InitStruct);
  LL_TIM_DisableARRPreload(TIM14);
  LL_TIM_OC_EnablePreload(TIM14, LL_TIM_CHANNEL_CH1);
  TIM_OC_InitStruct.OCMode = LL_TIM_OCMODE_PWM1;
  TIM_OC_InitStruct.OCState = LL_TIM_OCSTATE_DISABLE;
  TIM_OC_InitStruct.OCNState = LL_TIM_OCSTATE_DISABLE;
  TIM_OC_InitStruct.CompareValue = 0;
  TIM_OC_InitStruct.OCPolarity = LL_TIM_OCPOLARITY_HIGH;
  LL_TIM_OC_Init(TIM14, LL_TIM_CHANNEL_CH1, &TIM_OC_InitStruct);
  LL_TIM_OC_DisableFast(TIM14, LL_TIM_CHANNEL_CH1);
  /* USER CODE BEGIN TIM14_Init 2 */

  /* USER CODE END TIM14_Init 2 */
  LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOA);
    /**TIM14 GPIO Configuration
    PA4     ------> TIM14_CH1
    */
  GPIO_InitStruct.Pin = LL_GPIO_PIN_4;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_ALTERNATE;
  GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  GPIO_InitStruct.Alternate = LL_GPIO_AF_4;
  LL_GPIO_Init(GPIOA, &GPIO_InitStruct);

}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

