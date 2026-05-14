/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/

#include "stm32c0xx_ll_adc.h"
#include "stm32c0xx_ll_dma.h"
#include "stm32c0xx_ll_rcc.h"
#include "stm32c0xx_ll_bus.h"
#include "stm32c0xx_ll_system.h"
#include "stm32c0xx_ll_exti.h"
#include "stm32c0xx_ll_cortex.h"
#include "stm32c0xx_ll_utils.h"
#include "stm32c0xx_ll_pwr.h"
#include "stm32c0xx_ll_rtc.h"
#include "stm32c0xx_ll_tim.h"
#include "stm32c0xx_ll_usart.h"
#include "stm32c0xx_ll_wwdg.h"
#include "stm32c0xx_ll_gpio.h"

#if defined(USE_FULL_ASSERT)
#include "stm32_assert.h"
#endif /* USE_FULL_ASSERT */

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */
#define DEBUG_FAST_IDLE  1   /* 置1: 调试模式(跳过WWDG使能, 1分钟超时); 置0: 生产模式 */
/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define BQ25173_CE_Pin LL_GPIO_PIN_14
#define BQ25173_CE_GPIO_Port GPIOC
#define BQ25173_STAT_Pin LL_GPIO_PIN_15
#define BQ25173_STAT_GPIO_Port GPIOC
#define TOUCH1_Pin LL_GPIO_PIN_0
#define TOUCH1_GPIO_Port GPIOA
#define TOUCH1_EXTI_IRQn EXTI0_1_IRQn
#define TOUCH2_Pin LL_GPIO_PIN_1
#define TOUCH2_GPIO_Port GPIOA
#define TOUCH2_EXTI_IRQn EXTI0_1_IRQn
#define LOCK_OUT_CTRL_Pin LL_GPIO_PIN_5
#define LOCK_OUT_CTRL_GPIO_Port GPIOA
#define TPS2116_ST_Pin LL_GPIO_PIN_6
#define TPS2116_ST_GPIO_Port GPIOA
#define TPS2116_ST_EXTI_IRQn EXTI4_15_IRQn
#define LOCK_SW1_Pin LL_GPIO_PIN_7
#define LOCK_SW1_GPIO_Port GPIOA
#define LOCK_SW2_Pin LL_GPIO_PIN_8
#define LOCK_SW2_GPIO_Port GPIOA
#ifndef NVIC_PRIORITYGROUP_0
#define NVIC_PRIORITYGROUP_0         ((uint32_t)0x00000007) /*!< 0 bit  for pre-emption priority,
                                                                 4 bits for subpriority */
#define NVIC_PRIORITYGROUP_1         ((uint32_t)0x00000006) /*!< 1 bit  for pre-emption priority,
                                                                 3 bits for subpriority */
#define NVIC_PRIORITYGROUP_2         ((uint32_t)0x00000005) /*!< 2 bits for pre-emption priority,
                                                                 2 bits for subpriority */
#define NVIC_PRIORITYGROUP_3         ((uint32_t)0x00000004) /*!< 3 bits for pre-emption priority,
                                                                 1 bit  for subpriority */
#define NVIC_PRIORITYGROUP_4         ((uint32_t)0x00000003) /*!< 4 bits for pre-emption priority,
                                                                 0 bit  for subpriority */
#endif

/* USER CODE BEGIN Private defines */
/* WWDG: PCLK=1.5MHz, 分频128, counter=0x42时超时约1.05s */
#define APP_WWDG_RELOAD_COUNTER  0x42U

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
