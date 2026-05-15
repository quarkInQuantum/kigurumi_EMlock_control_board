/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32c0xx_it.c
  * @brief   Interrupt Service Routines.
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
#include "main.h"
#include "stm32c0xx_it.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdbool.h"
#include "uart_protocol.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN TD */

/* USER CODE END TD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/

/* USER CODE BEGIN EV */
extern volatile bool touch1, touch2;
extern volatile bool power_good;  // TPS2116 电源状态: true=5V_IN供电, false=电池供电
extern volatile bool rtc_alarm_fired; // RTC闹钟触发标记
extern volatile bool deep_sleep_active;  // 深度睡眠唤醒序列进行中, 禁止 UART 打断
/* USER CODE END EV */

/******************************************************************************/
/*           Cortex Processor Interruption and Exception Handlers          */
/******************************************************************************/
/**
  * @brief This function handles Non maskable interrupt.
  */
void NMI_Handler(void)
{
  /* USER CODE BEGIN NonMaskableInt_IRQn 0 */

  /* USER CODE END NonMaskableInt_IRQn 0 */
  /* USER CODE BEGIN NonMaskableInt_IRQn 1 */
   while (1)
  {
  }
  /* USER CODE END NonMaskableInt_IRQn 1 */
}

/**
  * @brief This function handles Hard fault interrupt.
  */
void HardFault_Handler(void)
{
  /* USER CODE BEGIN HardFault_IRQn 0 */

  /* USER CODE END HardFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_HardFault_IRQn 0 */
    /* USER CODE END W1_HardFault_IRQn 0 */
  }
}

/**
  * @brief This function handles System service call via SWI instruction.
  */
void SVC_Handler(void)
{
  /* USER CODE BEGIN SVC_IRQn 0 */

  /* USER CODE END SVC_IRQn 0 */
  /* USER CODE BEGIN SVC_IRQn 1 */

  /* USER CODE END SVC_IRQn 1 */
}

/**
  * @brief This function handles Pendable request for system service.
  */
void PendSV_Handler(void)
{
  /* USER CODE BEGIN PendSV_IRQn 0 */

  /* USER CODE END PendSV_IRQn 0 */
  /* USER CODE BEGIN PendSV_IRQn 1 */

  /* USER CODE END PendSV_IRQn 1 */
}

/**
  * @brief This function handles System tick timer.
  */
void SysTick_Handler(void)
{
  /* USER CODE BEGIN SysTick_IRQn 0 */

  /* USER CODE END SysTick_IRQn 0 */
  // SysTick 未使能中断 (LL_mDelay 使用硬件 COUNTFLAG 轮询), 此 ISR 保留为空
  /* USER CODE BEGIN SysTick_IRQn 1 */

  /* USER CODE END SysTick_IRQn 1 */
}

/******************************************************************************/
/* STM32C0xx Peripheral Interrupt Handlers                                    */
/* Add here the Interrupt Handlers for the used peripherals.                  */
/* For the available peripheral interrupt handler names,                      */
/* please refer to the startup file (startup_stm32c0xx.s).                    */
/******************************************************************************/

/**
  * @brief This function handles RTC interrupts through EXTI lines 19 and 21.
  */
void RTC_IRQHandler(void)
{
  /* USER CODE BEGIN RTC_IRQn 0 */
  if (LL_RTC_IsActiveFlag_ALRA(RTC)) {
    LL_RTC_ClearFlag_ALRA(RTC);
    rtc_alarm_fired = true;
  }
  /* USER CODE END RTC_IRQn 0 */
  /* USER CODE BEGIN RTC_IRQn 1 */

  /* USER CODE END RTC_IRQn 1 */
}

/**
  * @brief This function handles EXTI line 0 and line 1 interrupts.
  */
void EXTI0_1_IRQHandler(void)
{
  /* USER CODE BEGIN EXTI0_1_IRQn 0 */

  /* USER CODE END EXTI0_1_IRQn 0 */
  if (LL_EXTI_IsActiveFallingFlag_0_31(LL_EXTI_LINE_0) != RESET)
  {
    LL_EXTI_ClearFallingFlag_0_31(LL_EXTI_LINE_0);
    /* USER CODE BEGIN LL_EXTI_LINE_0_FALLING */
    touch1 = false;  // TOUCH1 松开
    /* USER CODE END LL_EXTI_LINE_0_FALLING */
  }
  if (LL_EXTI_IsActiveRisingFlag_0_31(LL_EXTI_LINE_0) != RESET)
  {
    LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_0);
    /* USER CODE BEGIN LL_EXTI_LINE_0_RISING */
    touch1 = true;  // TOUCH1 触摸
    /* USER CODE END LL_EXTI_LINE_0_RISING */
  }
  if (LL_EXTI_IsActiveFallingFlag_0_31(LL_EXTI_LINE_1) != RESET)
  {
    LL_EXTI_ClearFallingFlag_0_31(LL_EXTI_LINE_1);
    /* USER CODE BEGIN LL_EXTI_LINE_1_FALLING */
    touch2 = false;  // TOUCH2 松开
    /* USER CODE END LL_EXTI_LINE_1_FALLING */
  }
  if (LL_EXTI_IsActiveRisingFlag_0_31(LL_EXTI_LINE_1) != RESET)
  {
    LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_1);
    /* USER CODE BEGIN LL_EXTI_LINE_1_RISING */
    touch2 = true;  // TOUCH2 触摸
    /* USER CODE END LL_EXTI_LINE_1_RISING */
  }
  /* USER CODE BEGIN EXTI0_1_IRQn 1 */

  /* USER CODE END EXTI0_1_IRQn 1 */
}

/**
  * @brief This function handles EXTI line 4 to 15 interrupts.
  */
void EXTI4_15_IRQHandler(void)
{
  /* USER CODE BEGIN EXTI4_15_IRQn 0 */

  /* USER CODE END EXTI4_15_IRQn 0 */
  if (LL_EXTI_IsActiveFallingFlag_0_31(LL_EXTI_LINE_6) != RESET)
  {
    LL_EXTI_ClearFallingFlag_0_31(LL_EXTI_LINE_6);
    /* USER CODE BEGIN LL_EXTI_LINE_6_FALLING */
    power_good = false;  // TPS2116 切换到电池供电
    /* USER CODE END LL_EXTI_LINE_6_FALLING */
  }
  if (LL_EXTI_IsActiveRisingFlag_0_31(LL_EXTI_LINE_6) != RESET)
  {
    LL_EXTI_ClearRisingFlag_0_31(LL_EXTI_LINE_6);
    /* USER CODE BEGIN LL_EXTI_LINE_6_RISING */
    power_good = true;  // TPS2116 切换到 5V_IN USB 供电
    /* USER CODE END LL_EXTI_LINE_6_RISING */
  }
  /* USER CODE BEGIN EXTI4_15_IRQn 1 */
  /* PA12 EXTI12 下降沿: STOP0 串口唤醒, 清除 USART 错误并标记需要重新 DMA 接收 */
  if (LL_EXTI_IsActiveFallingFlag_0_31(LL_EXTI_LINE_12) != RESET)
  {
    LL_EXTI_ClearFallingFlag_0_31(LL_EXTI_LINE_12);
    /* STOP0 唤醒后首个字节会有帧错误 (起始位丢失), 清除 ORE/FE */
    LL_USART_ClearFlag_ORE(USART1);
    LL_USART_ClearFlag_FE(USART1);
    LL_USART_ClearFlag_IDLE(USART1);
    uart_is_busy = false;
  }
  /* USER CODE END EXTI4_15_IRQn 1 */
}

/**
  * @brief This function handles DMA1 channel 1 interrupt.
  */
void DMA1_Channel1_IRQHandler(void)
{
  /* USER CODE BEGIN DMA1_Channel1_IRQn 0 */

  /* USER CODE END DMA1_Channel1_IRQn 0 */
  /* USER CODE BEGIN DMA1_Channel1_IRQn 1 */

  /* USER CODE END DMA1_Channel1_IRQn 1 */
}

/**
  * @brief This function handles DMA1 channel 2 and channel 3 interrupts.
  */
void DMA1_Channel2_3_IRQHandler(void)
{
  /* USER CODE BEGIN DMA1_Channel2_3_IRQn 0 */
  /* ── USART1 TX DMA (CH3) 传输完成 ── */
  if (LL_DMA_IsActiveFlag_TC3(DMA1))
  {
    LL_DMA_ClearFlag_TC3(DMA1);
    UART_StopTxDma();
    uart_is_busy = false;

    /* RESET ACK 发送完毕 → 跳转 System Memory Bootloader */
    if (uart_reset_pending) {
      UART_JumpToBootloader();
    }
  }
  /* USER CODE END DMA1_Channel2_3_IRQn 0 */
  /* USER CODE BEGIN DMA1_Channel2_3_IRQn 1 */

  /* USER CODE END DMA1_Channel2_3_IRQn 1 */
}

/**
  * @brief This function handles ADC1 interrupt.
  */
void ADC1_IRQHandler(void)
{
  /* USER CODE BEGIN ADC1_IRQn 0 */

  /* USER CODE END ADC1_IRQn 0 */
  /* USER CODE BEGIN ADC1_IRQn 1 */

  /* USER CODE END ADC1_IRQn 1 */
}

/**
  * @brief This function handles USART1 interrupt.
  */
void USART1_IRQHandler(void)
{
  /* USER CODE BEGIN USART1_IRQn 0 */
  /* ── IDLE 中断: 一帧数据接收完毕 ── */
  if (LL_USART_IsActiveFlag_IDLE(USART1))
  {
    /* 清除 IDLE 标志: 先读 SR 再读 DR */
    volatile uint32_t sr_tmp = USART1->ISR;
    volatile uint32_t dr_tmp = USART1->RDR;
    (void)sr_tmp;
    (void)dr_tmp;

    /* 计算接收字节数: 总缓冲 - DMA 剩余计数 */
    uint16_t rx_len = UART_RX_BUF_SIZE
                    - (uint16_t)LL_DMA_GetDataLength(DMA1, LL_DMA_CHANNEL_2);

    UART_StopRxDma();

    if (rx_len > 0) {
      /* 深度睡眠中被唤醒 → 标记, 主循环在发送完成后回到深睡 */
      if (deep_sleep_active) {
        uart_woke_from_deep_sleep = true;
      }
      UART_ParseFrame(uart_rx_buf, rx_len);
      /* ParseFrame 内部会调用 UART_StartTxDma 发送应答,
         uart_is_busy 保持 true, 由 DMA TC ISR 清除       */
    } else {
      uart_is_busy = false;  /* 空帧, 让主循环重启接收 */
    }
  }

  /* ── 错误中断处理 (匹配 HAL 行为: 清除 ORE/FE/NE 防止锁死) ── */
  if (LL_USART_IsActiveFlag_ORE(USART1)) {
    /* 读 SR 再读 DR 清除 ORE; 重新启动 DMA 接收 */
    volatile uint32_t sr_dummy = USART1->ISR;
    volatile uint32_t dr_dummy = USART1->RDR;
    (void)sr_dummy;
    (void)dr_dummy;
    UART_StopRxDma();
    uart_is_busy = false;
  }
  if (LL_USART_IsActiveFlag_FE(USART1) || LL_USART_IsActiveFlag_NE(USART1)) {
    /* 清除 FE/NF 标志 */
    LL_USART_ClearFlag_FE(USART1);
    LL_USART_ClearFlag_NE(USART1);
  }
  /* USER CODE END USART1_IRQn 0 */
  /* USER CODE BEGIN USART1_IRQn 1 */

  /* USER CODE END USART1_IRQn 1 */
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
