/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    adc.c
  * @brief   This file provides code for the configuration
  *          of the ADC instances.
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
#include "adc.h"

/* USER CODE BEGIN 0 */
/**
  ******************************************************************************
  * @defgroup ADC_Configuration ADC1 模数转换配置摘要
  * @brief   通过 CubeMX 生成的 MX_ADC1_Init() 配置 ADC1_IN2 用于 9V 电池电压采样
  *
  * @section ADC_Hardware 硬件连接
  *   - 9V 电池 → 电阻分压网络 → PA2 (ADC1_IN2)
  *   - 采样通道: ADC_CHANNEL_2
  *
  * @section ADC_Config_Summary 配置摘要
  *   | 参数          | 值                    | 说明                      |
  *   |--------------|----------------------|---------------------------|
  *   | 时钟         | SYSCLK / 1           | ADC 时钟 = 1.5MHz         |
  *   | 分辨率       | 12-bit               | 右对齐                     |
  *   | 采样时间     | 79.5 cycles          | 约 53us, 适合高阻抗分压输入 |
  *   | 触发源       | 软件触发              | SWSTART 单次转换            |
  *   | 扫描模式     | 禁用                  | 仅通道2                     |
  *   | 连续模式     | 禁用                  | 单次转换, 完成后关 ADC 省电   |
  *   | DMA          | 禁用                  | 直接读取 ADC_DR             |
  *   | 低功耗模式   | 禁用                  | LP_MODE_NONE               |
  ******************************************************************************
  */
/** @brief 9V 电池经分压后 ADC1_IN2 的原始读数 (12-bit 右对齐) */
volatile uint16_t adc_battery_raw = 0;
/* USER CODE END 0 */

/* ADC1 init function */
void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  LL_ADC_InitTypeDef ADC_InitStruct = {0};
  LL_ADC_REG_InitTypeDef ADC_REG_InitStruct = {0};

  LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

  LL_RCC_SetADCClockSource(LL_RCC_ADC_CLKSOURCE_SYSCLK);

  /* Peripheral clock enable */
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_ADC);

  LL_IOP_GRP1_EnableClock(LL_IOP_GRP1_PERIPH_GPIOA);
  /**ADC1 GPIO Configuration
  PA2   ------> ADC1_IN2
  */
  GPIO_InitStruct.Pin = LL_GPIO_PIN_2;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  LL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* ADC1 DMA Init */

  /* ADC1 Init */

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */

   #define ADC_CHANNEL_CONF_RDY_TIMEOUT_MS ( 1U)
   #if (USE_TIMEOUT == 1)
   uint32_t Timeout ; /* Variable used for Timeout management */
   #endif /* USE_TIMEOUT */

  ADC_InitStruct.Clock = LL_ADC_CLOCK_SYNC_PCLK_DIV1;
  ADC_InitStruct.Resolution = LL_ADC_RESOLUTION_12B;
  ADC_InitStruct.DataAlignment = LL_ADC_DATA_ALIGN_RIGHT;
  ADC_InitStruct.LowPowerMode = LL_ADC_LP_MODE_NONE;
  LL_ADC_Init(ADC1, &ADC_InitStruct);
  LL_ADC_REG_SetSequencerConfigurable(ADC1, LL_ADC_REG_SEQ_FIXED);
  ADC_REG_InitStruct.TriggerSource = LL_ADC_REG_TRIG_SOFTWARE;
  ADC_REG_InitStruct.SequencerLength = LL_ADC_REG_SEQ_SCAN_DISABLE;
  ADC_REG_InitStruct.SequencerDiscont = LL_ADC_REG_SEQ_DISCONT_DISABLE;
  ADC_REG_InitStruct.ContinuousMode = LL_ADC_REG_CONV_SINGLE;
  ADC_REG_InitStruct.DMATransfer = LL_ADC_REG_DMA_TRANSFER_NONE;
  ADC_REG_InitStruct.Overrun = LL_ADC_REG_OVR_DATA_PRESERVED;
  LL_ADC_REG_Init(ADC1, &ADC_REG_InitStruct);
  LL_ADC_REG_SetSequencerScanDirection(ADC1, LL_ADC_REG_SEQ_SCAN_DIR_FORWARD);
  LL_ADC_SetOverSamplingScope(ADC1, LL_ADC_OVS_DISABLE);
  LL_ADC_SetTriggerFrequencyMode(ADC1, LL_ADC_CLOCK_FREQ_MODE_HIGH);
  LL_ADC_REG_SetSequencerChAdd(ADC1, LL_ADC_CHANNEL_2);

   /* Poll for ADC channel configuration ready */
   #if (USE_TIMEOUT == 1)
   Timeout = ADC_CHANNEL_CONF_RDY_TIMEOUT_MS;
   #endif /* USE_TIMEOUT */
   while (LL_ADC_IsActiveFlag_CCRDY(ADC1) == 0)
     {
   #if (USE_TIMEOUT == 1)
   /* Check Systick counter flag to decrement the time-out value */
   if (LL_SYSTICK_IsActiveCounterFlag())
     {
   if(Timeout-- == 0)
         {
   Error_Handler();
         }
     }
   #endif /* USE_TIMEOUT */
     }
   /* Clear flag ADC channel configuration ready */
   LL_ADC_ClearFlag_CCRDY(ADC1);
  LL_ADC_SetSamplingTimeCommonChannels(ADC1, LL_ADC_SAMPLINGTIME_COMMON_1, LL_ADC_SAMPLINGTIME_79CYCLES_5);
  LL_ADC_DisableIT_EOC(ADC1);
  LL_ADC_DisableIT_EOS(ADC1);

   /* Enable ADC internal voltage regulator */
   LL_ADC_EnableInternalRegulator(ADC1);
   /* Delay for ADC internal voltage regulator stabilization. */
   /* Compute number of CPU cycles to wait for, from delay in us. */
   /* Note: Variable divided by 2 to compensate partially */
   /* CPU processing cycles (depends on compilation optimization). */
   /* Note: If system core clock frequency is below 200kHz, wait time */
   /* is only a few CPU processing cycles. */
   uint32_t wait_loop_index;
   wait_loop_index = ((LL_ADC_DELAY_INTERNAL_REGUL_STAB_US * (SystemCoreClock / (100000 * 2))) / 10);
   while(wait_loop_index != 0)
     {
   wait_loop_index--;
     }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/* USER CODE BEGIN 1 */

/**
  * @brief  触发一次 ADC1_IN2 (PA2) 单次采集, 阻塞等待 EOC, 结果存入 adc_battery_raw
  * @note   适用于 STOP 唤醒后调用; 完成后自动关闭 ADC 以节省功耗
  * @retval None
  */
void ADC_ReadBattery(void)
{
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_ADC);

  /* 使能 ADC 内部稳压器并等待稳定 */
  LL_ADC_EnableInternalRegulator(ADC1);
  {
    uint32_t wait_loop_index;
    wait_loop_index = ((LL_ADC_DELAY_INTERNAL_REGUL_STAB_US * (SystemCoreClock / (100000 * 2))) / 10);
    while (wait_loop_index != 0)
    {
      wait_loop_index--;
    }
  }

  /* 使能 ADC 并等待就绪 */
  LL_ADC_Enable(ADC1);
  while (!LL_ADC_IsEnabled(ADC1)) {}
  while (!LL_ADC_IsActiveFlag_ADRDY(ADC1)) {}

  /* 清除 EOC, 软件触发一次转换 */
  LL_ADC_ClearFlag_EOC(ADC1);
  LL_ADC_REG_StartConversion(ADC1);

  /* 阻塞等待转换完成 */
  while (!LL_ADC_IsActiveFlag_EOC(ADC1)) {}
  NVIC_DisableIRQ(USART1_IRQn);
  adc_battery_raw = LL_ADC_REG_ReadConversionData12(ADC1);
  NVIC_EnableIRQ(USART1_IRQn);
  LL_ADC_ClearFlag_EOC(ADC1);

  /* 关闭 ADC 以省电 */
  LL_ADC_Disable(ADC1);
  while (LL_ADC_IsEnabled(ADC1)) {}
  LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_ADC);
}

/* USER CODE END 1 */

