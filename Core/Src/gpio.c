/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   This file provides code for the configuration
  *          of all used GPIO pins.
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
#include "gpio.h"

/* USER CODE BEGIN 0 */
/**
  ******************************************************************************
  * @defgroup GPIO_Configuration GPIO 引脚与外部中断配置摘要
  * @brief   本文件通过 CubeMX 生成的 MX_GPIO_Init() 完成所有 GPIO 和 EXTI 初始化
  *
  * @section GPIO_Outputs 输出引脚
  *   - BQ25173_CE   (PC14, 推挽): 超级电容充电器使能, LOW=使能充电
  *   - LOCK_OUT_CTRL (PA5,  推挽): 电磁锁驱动输出, HIGH=开锁
  *
  * @section GPIO_Inputs 输入引脚
  *   - BQ25173_STAT (PC15, 浮空): 充电状态指示, HIGH=充电中/LOW=充电完成
  *   - LOCK_SW1      (PA7,  浮空): 左电磁锁微动开关, HIGH=锁开
  *   - LOCK_SW2      (PA8,  浮空): 右电磁锁微动开关, HIGH=锁开
  *   - TOUCH1        (PA0,  浮空): 触摸传感器1, 上升/下降沿 EXT0 中断
  *   - TOUCH2        (PA1,  浮空): 触摸传感器2, 上升/下降沿 EXT1 中断
  *   - TPS2116_ST    (PA6,  浮空): 电源输入选择状态, 上升/下降沿 EXT6 中断
  *   - PA12          (PA12, 上拉): STOP0 串口唤醒引脚, 下降沿 EXT12 中断
  *
  * @section EXTI_Config 外部中断配置
  *   | EXTI 线 | 引脚  | 触发方式           | 功能                |
  *   |---------|-------|-------------------|---------------------|
  *   | EXT0    | PA0   | 上升/下降沿        | TOUCH1 触摸检测      |
  *   | EXT1    | PA1   | 上升/下降沿        | TOUCH2 触摸检测      |
  *   | EXT6    | PA6   | 上升/下降沿        | 电源切换检测         |
  *   | EXT12   | PA12  | 下降沿             | STOP0 串口唤醒       |
  *
  * @section NVIC_Priority NVIC 优先级
  *   - EXTI0_1_IRQn   (Pri=0): 触摸传感器实时响应
  *   - EXTI4_15_IRQn  (Pri=0): 电源/串口唤醒实时响应
  ******************************************************************************
  */
/* USER CODE END 0 */

/*----------------------------------------------------------------------------*/
/* Configure GPIO                                                             */
/*----------------------------------------------------------------------------*/
/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

/** Configure pins as
        * Analog
        * Input
        * Output
        * EVENT_OUT
        * EXTI
*/
void MX_GPIO_Init(void)
{

  LL_EXTI_InitTypeDef EXTI_InitStruct = {0};
  LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* GPIO Ports Clock Enable */
  LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOC);
  LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOA);

  /**/
  LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);

  /**/
  LL_GPIO_ResetOutputPin(LOCK_OUT_CTRL_GPIO_Port, LOCK_OUT_CTRL_Pin);

  /**/
  GPIO_InitStruct.Pin = BQ25173_CE_Pin;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_OUTPUT;
  GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  LL_GPIO_Init(BQ25173_CE_GPIO_Port, &GPIO_InitStruct);

  /**/
  GPIO_InitStruct.Pin = BQ25173_STAT_Pin;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  LL_GPIO_Init(BQ25173_STAT_GPIO_Port, &GPIO_InitStruct);

  /**/
  GPIO_InitStruct.Pin = LOCK_OUT_CTRL_Pin;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_OUTPUT;
  GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  LL_GPIO_Init(LOCK_OUT_CTRL_GPIO_Port, &GPIO_InitStruct);

  /**/
  GPIO_InitStruct.Pin = LOCK_SW1_Pin;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  LL_GPIO_Init(LOCK_SW1_GPIO_Port, &GPIO_InitStruct);

  /**/
  GPIO_InitStruct.Pin = LOCK_SW2_Pin;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  LL_GPIO_Init(LOCK_SW2_GPIO_Port, &GPIO_InitStruct);

  /**/
  EXTI_InitStruct.Line_0_31 = LL_EXTI_LINE_0;
  EXTI_InitStruct.LineCommand = ENABLE;
  EXTI_InitStruct.Mode = LL_EXTI_MODE_IT;
  EXTI_InitStruct.Trigger = LL_EXTI_TRIGGER_RISING_FALLING;
  LL_EXTI_Init(&EXTI_InitStruct);

  /**/
  EXTI_InitStruct.Line_0_31 = LL_EXTI_LINE_1;
  EXTI_InitStruct.LineCommand = ENABLE;
  EXTI_InitStruct.Mode = LL_EXTI_MODE_IT;
  EXTI_InitStruct.Trigger = LL_EXTI_TRIGGER_RISING_FALLING;
  LL_EXTI_Init(&EXTI_InitStruct);

  /**/
  EXTI_InitStruct.Line_0_31 = LL_EXTI_LINE_6;
  EXTI_InitStruct.LineCommand = ENABLE;
  EXTI_InitStruct.Mode = LL_EXTI_MODE_IT;
  EXTI_InitStruct.Trigger = LL_EXTI_TRIGGER_RISING_FALLING;
  LL_EXTI_Init(&EXTI_InitStruct);

  /** PA12 EXTI12 下降沿: STOP0 串口唤醒 (remap 关闭时 PA12 为 GPIO 输入+上拉) */
  EXTI_InitStruct.Line_0_31 = LL_EXTI_LINE_12;
  EXTI_InitStruct.LineCommand = ENABLE;
  EXTI_InitStruct.Mode = LL_EXTI_MODE_IT;
  EXTI_InitStruct.Trigger = LL_EXTI_TRIGGER_FALLING;
  LL_EXTI_Init(&EXTI_InitStruct);

  /**/
  LL_GPIO_SetPinMode(GPIOA, LL_GPIO_PIN_12, LL_GPIO_MODE_INPUT);

  /**/
  LL_GPIO_SetPinPull(GPIOA, LL_GPIO_PIN_12, LL_GPIO_PULL_UP);

  /**/
  LL_GPIO_SetPinMode(TOUCH1_GPIO_Port, TOUCH1_Pin, LL_GPIO_MODE_INPUT);

  /**/
  LL_GPIO_SetPinMode(TOUCH2_GPIO_Port, TOUCH2_Pin, LL_GPIO_MODE_INPUT);

  /**/
  LL_GPIO_SetPinMode(TPS2116_ST_GPIO_Port, TPS2116_ST_Pin, LL_GPIO_MODE_INPUT);

  /**/
  LL_GPIO_SetPinPull(TOUCH1_GPIO_Port, TOUCH1_Pin, LL_GPIO_PULL_NO);

  /**/
  LL_GPIO_SetPinPull(TOUCH2_GPIO_Port, TOUCH2_Pin, LL_GPIO_PULL_NO);

  /**/
  LL_GPIO_SetPinPull(TPS2116_ST_GPIO_Port, TPS2116_ST_Pin, LL_GPIO_PULL_NO);

  /**/
  LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTA, LL_EXTI_CONFIG_LINE0);

  /**/
  LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTA, LL_EXTI_CONFIG_LINE1);

  /**/
  LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTA, LL_EXTI_CONFIG_LINE6);

  /** PA12 → EXTI12: STOP0 串口唤醒 */
  LL_EXTI_SetEXTISource(LL_EXTI_CONFIG_PORTA, LL_EXTI_CONFIG_LINE12);

  /* EXTI interrupt init*/
  NVIC_SetPriority(EXTI0_1_IRQn, 0);
  NVIC_EnableIRQ(EXTI0_1_IRQn);
  NVIC_SetPriority(EXTI4_15_IRQn, 0);
  NVIC_EnableIRQ(EXTI4_15_IRQn);

}

/* USER CODE BEGIN 2 */

/* USER CODE END 2 */
