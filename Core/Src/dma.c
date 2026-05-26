/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    dma.c
  * @brief   This file provides code for the configuration
  *          of all the requested memory to memory DMA transfers.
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
#include "dma.h"

/* USER CODE BEGIN 0 */
/**
  ******************************************************************************
  * @defgroup DMA_Configuration DMA1 直接存储器访问配置摘要
  * @brief   MX_DMA_Init() 使能 DMA1 时钟和 NVIC, 各通道的具体配置分散在对应外设文件中
  *
  * @section DMA_Channels DMA 通道分配
  *   | 通道 | 方向                | 外设    | 用途                   | 配置位置  |
  *   |------|--------------------|---------|-----------------------|----------|
  *   | CH2  | 外设 → 存储器       | USART1  | UART RX DMA 接收      | usart.c  |
  *   | CH3  | 存储器 → 外设       | USART1  | UART TX DMA 发送      | usart.c  |
  *
  * @section DMA_Config_Summary 通道配置摘要
  *   | 参数          | CH2 (RX)       | CH3 (TX)       |
  *   |--------------|----------------|----------------|
  *   | 优先级       | LOW            | LOW            |
  *   | 模式         | NORMAL         | NORMAL         |
  *   | 数据宽度     | 8-bit          | 8-bit          |
  *   | 外设地址增量 | NOINCREMENT    | NOINCREMENT    |
  *   | 存储器地址增量| INCREMENT      | INCREMENT      |
  *   | TC 中断      | 不使能          | 使能 (通知TX完成) |
  *
  * @section NVIC_Priority NVIC 优先级
  *   - DMA1_Channel2_3_IRQn (Pri=0): TX 完成中断最高优先级响应
  ******************************************************************************
  */
/* USER CODE END 0 */

/*----------------------------------------------------------------------------*/
/* Configure DMA                                                              */
/*----------------------------------------------------------------------------*/

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */

/**
  * Enable DMA controller clock
  */
void MX_DMA_Init(void)
{

  /* Init with LL driver */
  /* DMA controller clock enable */
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMA1);

  /* DMA interrupt init */
  /* DMA1_Channel2_3_IRQn interrupt configuration */
  NVIC_SetPriority(DMA1_Channel2_3_IRQn, 0);
  NVIC_EnableIRQ(DMA1_Channel2_3_IRQn);

}

/* USER CODE BEGIN 2 */

/* USER CODE END 2 */

