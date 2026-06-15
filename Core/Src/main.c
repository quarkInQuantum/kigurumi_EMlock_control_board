/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "adc.h"
#include "dma.h"
#include "rtc.h"
#include "tim.h"
#include "usart.h"
#include "wwdg.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdbool.h"

#include "bsp_buzzer.h"
#include "bsp_rtc_alarm.h"
#include "bsp_lock.h"
#include "uart_protocol.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
GPIO_TypeDef* const temp = GPIOA;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/** @brief 空闲超时进入深度休眠的秒数
  *   DEBUG_FAST_IDLE = 1: 60 秒 (调试模式下快速触发)
  *   DEBUG_FAST_IDLE = 0: 28800 秒 (8 小时, 生产模式)
  */
#if DEBUG_FAST_IDLE
#define IDLE_TIMEOUT_SEC   60
#else
#define IDLE_TIMEOUT_SEC   28800
#endif
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/** @brief TOUCH1 触摸状态 (PA0), EXTI 中断置位/清零 */
volatile bool touch1 = false;
/** @brief TOUCH2 触摸状态 (PA1), EXTI 中断置位/清零 */
volatile bool touch2 = false;
/** @brief TPS2116 电源选择状态 (PA6): true = USB_5V 供电, false = 电池供电 */
volatile bool power_good = false;
/** @brief 蜂鸣器已响标记, 防止单次触摸时重复触发 */
bool beep_status = false;
/** @brief STOP 模式空闲延迟计数, 每 100ms 递增 1, >=10 进入低功耗 */
uint16_t sleep_counter = 0;
/** @brief RTC 闹钟触发标记, RTC ISR 置位 */
volatile bool rtc_alarm_fired = false;
/** @brief 深度休眠唤醒标记, true 表示刚从深度休眠唤醒(串口可打断进入) */
volatile bool deep_sleep_active = false;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
/* (外设驱动已拆分至 bsp/ 目录) */
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/** @brief GPIO 重同步 touch flag 与物理电平
  *         矫正 EXTI 下降沿中断丢失导致的 "flag 卡高" 漂移.
  *         仅单向纠偏: flag=1 且 GPIO=0 时清零; 不主动置位.
  * @param  flag 待同步的 volatile bool 指针 (touch1 / touch2)
  * @param  port GPIO 端口 (如 TOUCH1_GPIO_Port)
  * @param  pin  GPIO 引脚位掩码 (如 TOUCH1_Pin)
  */
static inline void touch_sync(volatile bool *flag, GPIO_TypeDef *port, uint32_t pin)
{
    if (*flag) {
        if ((LL_GPIO_ReadInputPort(port) & pin) == 0U) {
            *flag = false;
        }
    }
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_SYSCFG);
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_PWR);

  /* SysTick_IRQn interrupt configuration */
  NVIC_SetPriority(SysTick_IRQn, 3);

  LL_SYSCFG_EnablePinRemap(LL_SYSCFG_PIN_RMP_PA11);
  LL_SYSCFG_EnablePinRemap(LL_SYSCFG_PIN_RMP_PA12);

  /* USER CODE BEGIN Init */
  /* ── Bootloader 跳转检测: 若 PWR BKP 含 magic, 跳转 System Memory ── */
  UART_Bootloader_CheckAndJump();
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_TIM14_Init();
  MX_USART1_UART_Init();
  MX_WWDG_Init();
  MX_RTC_Init();
  /* USER CODE BEGIN 2 */
  /*
   * BQ25173 超级电容充电器引脚说明 (均低电平有效):
   *   CE   - 充电使能:  LOW=使能充电,  HIGH=关断充电
   *   STAT - 充电状态:  LOW=充电完成,  HIGH=充电中 (开漏, 外接 10K 上拉至 3V3)
   *
   * 上电后默认使能充电, 让超级电容尽快充满;
   * 仅在锁驱动脉冲期间短暂关断充电器, 防止锁大电流影响充电回路.
   */
  // 初始化: 关闭蜂鸣器 PWM 输出和 TIM14 时钟以节省功耗
  LL_TIM_OC_SetCompareCH1(TIM14, 0);
  LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);

  // BQ25173 CE=LOW 使能充电, 上电后即开始给超级电容充电; 锁驱动保持关断
  BSP_Charger_Enable();
  BSP_LockOutput_Disable();

  // 上电后先同步一次实际电平, 避免已处于高电平时没有边沿中断导致状态误判
  touch1 = (LL_GPIO_ReadInputPort(TOUCH1_GPIO_Port) & TOUCH1_Pin) != 0U;
  touch2 = (LL_GPIO_ReadInputPort(TOUCH2_GPIO_Port) & TOUCH2_Pin) != 0U;
  power_good = (LL_GPIO_ReadInputPort(TPS2116_ST_GPIO_Port) & TPS2116_ST_Pin) != 0U;

  // 设置初始RTC闹钟
  BSP_RTC_Alarm_SetDelta(IDLE_TIMEOUT_SEC);

  // 启动 UART DMA 接收 (IDLE 中断检测帧结束)
  UART_StartRxDma();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    // ===================================================================
    // 状态机: 根据双触摸传感器状态执行对应逻辑
    //   - 双触摸: 蜂鸣确认 → 检测超级电容 → 脉冲开锁
    //   - 单触摸: 短促警告蜂鸣
    //   - 无触摸: 关闭外设, 累计空闲时间进入 STOP 低功耗
    // ===================================================================

    // 刷新 WWDG，超时约 1s，需要在每轮循环及长延时前刷新
    LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);

    // UART: 空闲时重新启动 DMA 接收
    if (!uart_is_busy) {
      UART_StartRxDma();
    }

    // GPIO 重同步: 矫正 EXTI 下降沿中断丢失导致的 touch flag 卡高
    touch_sync(&touch1, TOUCH1_GPIO_Port, TOUCH1_Pin);
    touch_sync(&touch2, TOUCH2_GPIO_Port, TOUCH2_Pin);

    // 空闲定时器重置条件: 触摸/锁打开/外部5V → 重设RTC闹钟
    // 外部 5V 掉电 (USB 拔出): 主机已断开, 恢复触摸/蜂鸣功能
    if (touch1 || touch2 || power_good || !BSP_Lock_AllClosed()) {
        rtc_alarm_fired = false;
        LL_RTC_ClearFlag_ALRA(RTC);
        BSP_RTC_Alarm_SetDelta(IDLE_TIMEOUT_SEC);
    } else {
        NVIC_DisableIRQ(USART1_IRQn);
        CLEAR_BIT(uart_flags_reg, FLAG_TOUCH_BUZZ_DIS);
        NVIC_EnableIRQ(USART1_IRQn);
    }

    if (!(uart_flags_reg & FLAG_TOUCH_BUZZ_DIS))
    {
      if (!touch1 && !touch2)
      {
        // --- 空闲态: 两个触摸传感器均未触发 ---
        beep_status = false;
        LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);  // 关 TIM14 时钟省电
        BSP_LockOutput_Disable();  // 关锁驱动
        BSP_Charger_Enable();      // 使能超级电容充电
      }
      else if (touch1 && touch2)
      {
        // --- 解锁态: 两个触摸传感器同时触发 ---
        sleep_counter = 0;  // 重置空闲计数
        beep_status = false;

        // 蜂鸣提示音: 双触摸确认, 鸣2次
        BSP_Buzzer_BeepTimes(2);

        // STAT=HIGH=充电中 (超级电容未就绪), 额外蜂鸣一次提示用户等待
        if (BSP_Charger_IsCharging())
        {
          LL_mDelay(100);    //延时以区分第2次蜂鸣与第3次蜂鸣
          LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);       // 喂狗
          BSP_Buzzer_BeepTimes(1);
        }

        // 保持确认: 等待 1 秒确认用户持续双触摸, 防止误触发
        for (int i = 0; i < 10; i++)
        {
          LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);  // 每 100ms 刷新 WWDG
          touch_sync(&touch1, TOUCH1_GPIO_Port, TOUCH1_Pin);
          touch_sync(&touch2, TOUCH2_GPIO_Port, TOUCH2_Pin);
          if (!touch1 || !touch2)
          {
            touch1 = false;
            touch2 = false;
            break;  // 中途松手, 放弃解锁
          }
          LL_mDelay(100);
        }

        // STAT=LOW=充电完成 (超级电容就绪), 连续稳定低电平后执行开锁
        if (touch1 && touch2 && BSP_Charger_IsChargeDone())
        {
          touch1 = false;
          touch2 = false;
          BSP_Lock_PulseOpen();  // 脉冲开锁 300ms
        }
      }
      else
      {
        // --- 警告态: 仅单个触摸触发 ---
        sleep_counter = 0;
        // STAT=LOW=充电完成 (超级电容就绪), 连续稳定低电平后仅单触摸触发短促蜂鸣警告
        if (!beep_status && BSP_Charger_IsChargeDone() && (touch1 != touch2))
        {
          beep_status = true;
          BSP_LockOutput_Disable();
          BSP_Charger_Enable();

          BSP_Buzzer_BeepTimes(1);  // 单触摸短促警告蜂鸣
        }
      }
    }

    // 刷新硬件状态到 flags_reg 只读位 (每 100ms)
    UART_UpdateHardwareFlags();

    // 主循环 100ms 节拍, 同时作为休眠倒计时
    LL_mDelay(100);

    // 空闲累计约 1 秒 (10 × 100ms) 后进入 STOP0 低功耗模式
    // 任意 EXTI 事件 (触摸 / 电源切换 / RTC 闹钟) 可唤醒
    // STM32C0 仅支持 STOP0, 唤醒后 HSI 自动恢复, 无需重配时钟
    sleep_counter++;
    if (sleep_counter >= 10)
    {
      sleep_counter = 0;

      if (rtc_alarm_fired && !power_good && BSP_Lock_AllClosed() && !touch1 && !touch2)
      {
        // --- 深度休眠: 8小时无活动, 电池供电, 锁关闭 ---
        deep_sleep_active = true;
        // 深度休眠前重置 TOUCH_BUZZ_DIS, 防止主机断开后用户无法唤醒交互
        NVIC_DisableIRQ(USART1_IRQn);
        CLEAR_BIT(uart_flags_reg, FLAG_TOUCH_BUZZ_DIS);
        if (uart_flags_reg & FLAG_RESET_EN) {
          CLEAR_BIT(uart_flags_reg, FLAG_RESET_EN);
        }
        NVIC_EnableIRQ(USART1_IRQn);
        // 关闭充电以节省功耗
        BSP_Charger_Disable();
        LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);

#if DEBUG_FAST_IDLE
        LL_LPM_EnableSleep();
#else
        /* STOP0 前: 关闭 PA12 重映射, PA12 回到 GPIO 输入+上拉态, EXTI12 可唤醒 */
        LL_SYSCFG_DisablePinRemap(LL_SYSCFG_PIN_RMP_PA12);
        LL_PWR_SetPowerMode(LL_PWR_MODE_STOP0);
        LL_PWR_EnableFlashPowerDownInStop();
        LL_LPM_EnableDeepSleep();
#endif
        LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
        __WFI();  // 等待触摸EXTI唤醒

        /* STOP0 唤醒后: 恢复 PA12→PA10 USART1_RX 重映射 */
#if !DEBUG_FAST_IDLE
        LL_SYSCFG_EnablePinRemap(LL_SYSCFG_PIN_RMP_PA12);
        uart_is_busy = false;  /* 触发主循环重启 DMA 接收 */
#endif

        // 从深度休眠唤醒: 检查是否串口唤醒
        if (uart_woke_from_deep_sleep) {
          uart_woke_from_deep_sleep = false;

          /* UART 唤醒: ISR 已处理帧并发送应答,
             等待 DMA TX 完成后直接回到深睡 (超时 500ms 防止 DMA 卡死) */
          {
            uint32_t tx_timeout = 0;
            while (uart_is_busy) {
              LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
              if (++tx_timeout > 500000) {
                uart_is_busy = false;
                break;
              }
            }
          }
          /* 继续循环 (deep_sleep_active 仍为 true),
             下一次 sleep_counter>=10 直接重新进入深睡 */
        } else {
          /* 触摸唤醒: 执行完整的唤醒序列 */
          deep_sleep_active = false;
          touch1 = false;
          touch2 = false;
          rtc_alarm_fired = false;

          ADC_ReadBattery();  // 唤醒后读取一次 9V 电池电压
          if (adc_battery_raw < 800) {  // 电池电压过低, 蜂鸣5次警告，并重置 TOUCH_BUZZ_DIS
            NVIC_DisableIRQ(USART1_IRQn);
            CLEAR_BIT(uart_flags_reg, FLAG_TOUCH_BUZZ_DIS);
            NVIC_EnableIRQ(USART1_IRQn);
            BSP_Buzzer_BeepTimes(5);
          }

          // 重新使能充电
          BSP_Charger_Enable();
          LL_mDelay(50);

          // 等待超级电容充满 (超时 300s = 5 分钟, 防止 STAT 卡高导致永久阻塞)
          int charge_timeout = 0;
          while (BSP_Charger_IsCharging()) {
            for (int i = 0; i < 10; i++) {
              LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
              LL_mDelay(100);
            }
            charge_timeout++;
            if (charge_timeout >= 300) {
              BSP_Buzzer_BeepTimes(3);  // 充电超时, 蜂鸣 3 次错误提示
              break;
            }
          }

          // 蜂鸣3次提示
          BSP_Buzzer_BeepTimes(3);
          BSP_RTC_Alarm_SetDelta(IDLE_TIMEOUT_SEC);
        }
      }
      else
      {
        // --- 常规低功耗: 1秒无触摸进入STOP ---
        // 进入低功耗前清除 RESET_EN, 防止 RX 唤醒后残留导致误复位
        NVIC_DisableIRQ(USART1_IRQn);
        if (uart_flags_reg & FLAG_RESET_EN) {
          CLEAR_BIT(uart_flags_reg, FLAG_RESET_EN);
        }
        NVIC_EnableIRQ(USART1_IRQn);
#if DEBUG_FAST_IDLE
        LL_LPM_EnableSleep();
#else
        /* STOP0 前: 关闭 PA12 重映射, PA12 回到 GPIO 输入+上拉态, EXTI12 可唤醒 */
        LL_SYSCFG_DisablePinRemap(LL_SYSCFG_PIN_RMP_PA12);
        LL_PWR_SetPowerMode(LL_PWR_MODE_STOP0);
        LL_PWR_EnableFlashPowerDownInStop();
        LL_LPM_EnableDeepSleep();
#endif
        __WFI();  // 等待中断唤醒
        /* STOP0 唤醒后: 恢复 PA12→PA10 USART1_RX 重映射 */
#if !DEBUG_FAST_IDLE
        LL_SYSCFG_EnablePinRemap(LL_SYSCFG_PIN_RMP_PA12);
        uart_is_busy = false;
#endif
        ADC_ReadBattery();  // 唤醒后读取一次 9V 电池电压
        if (adc_battery_raw < 800) {  // 电池电压过低, 蜂鸣5次警告，并重置 TOUCH_BUZZ_DIS
          NVIC_DisableIRQ(USART1_IRQn);
          CLEAR_BIT(uart_flags_reg, FLAG_TOUCH_BUZZ_DIS);
          NVIC_EnableIRQ(USART1_IRQn);
          BSP_Buzzer_BeepTimes(5);
        }
      }
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{

  /* HSI configuration and activation */
  LL_RCC_HSI_Enable();
  while(LL_RCC_HSI_IsReady() != 1)
  {
  }

  LL_RCC_HSI_SetCalibTrimming(64);
  LL_RCC_SetHSIDiv(LL_RCC_HSI_DIV_32);
  /* LSI configuration and activation */
  LL_RCC_LSI_Enable();
  while(LL_RCC_LSI_IsReady() != 1)
  {
  }

  /* Set AHB prescaler*/
  LL_RCC_SetAHBPrescaler(LL_RCC_HCLK_DIV_1);

  /* Sysclk activation on the HSI */
  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_HSI);
  while(LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_HSI)
  {
  }

  /* Set APB1 prescaler*/
  LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_1);
  LL_Init1msTick(1500000);
  /* Update CMSIS variable (which can be updated also through SystemCoreClockUpdate function) */
  LL_SetSystemCoreClock(1500000);
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
