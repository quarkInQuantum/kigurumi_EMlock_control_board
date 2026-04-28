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

/* OTA flash operations */
int OTA_RequestUpdate(void);
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define DEBUG_FAST_IDLE  0   /* 置1: STOP→SLEEP, 8小时→1分钟 */

#if DEBUG_FAST_IDLE
#define IDLE_TIMEOUT_SEC   60
#else
#define IDLE_TIMEOUT_SEC   28800  /* 8小时 */
#endif
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
bool touch1 = false;       // TOUCH1 触摸状态 (PA0), EXTI 中断置位
bool touch2 = false;       // TOUCH2 触摸状态 (PA1), EXTI 中断置位
bool power_good = false;   // TPS2116 电源状态 (PA6): true=USB_5V供电, false=电池供电
bool beep_status = false;  // 蜂鸣器已响标记, 防止单次触摸时重复触发
uint16_t sleep_counter = 0; // STOP 模式延时计数, 每 100ms 递增, >=10 进入低功耗
uint8_t  ota_detect_state = 0; // "+++" 检测状态机: 0=空闲, 1-3=已收到n个'+'
volatile bool rtc_alarm_fired = false; // RTC闹钟触发标记, ISR置位
bool deep_sleep_active = false;  // 是否刚从深度休眠唤醒

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static void rtc_set_alarm_delta(uint32_t delta_sec);
static void buzzer_beep_times(int times);
static bool locks_are_closed(void);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

static uint8_t bcd2bin(uint8_t bcd) { return (bcd >> 4) * 10 + (bcd & 0x0F); }
static uint8_t bin2bcd(uint8_t bin) { return ((bin / 10) << 4) | (bin % 10); }

/* 设置RTC闹钟: 从当前时间起 delta_sec 秒后触发 */
static void rtc_set_alarm_delta(uint32_t delta_sec)
{
    uint32_t tr = LL_RTC_TIME_Get(RTC);
    uint8_t h_bcd = (tr >> 16) & 0x3FU;
    uint8_t m_bcd = (tr >> 8) & 0x7FU;
    uint8_t s_bcd = tr & 0x7FU;

    uint32_t total = bcd2bin(h_bcd) * 3600
                   + bcd2bin(m_bcd) * 60
                   + bcd2bin(s_bcd)
                   + delta_sec;
    total %= 86400;

    LL_RTC_ALMA_Disable(RTC);
    LL_RTC_ALMA_SetHour(RTC, bin2bcd((total / 3600) % 24));
    LL_RTC_ALMA_SetMinute(RTC, bin2bcd((total / 60) % 60));
    LL_RTC_ALMA_SetSecond(RTC, bin2bcd(total % 60));
    LL_RTC_ALMA_SetMask(RTC, LL_RTC_ALMA_MASK_NONE);
    LL_RTC_ClearFlag_ALRA(RTC);
    LL_RTC_EnableIT_ALRA(RTC);
    LL_RTC_ALMA_Enable(RTC);
}

/* 蜂鸣器响 times 次, 每次100ms鸣/100ms停 */
static void buzzer_beep_times(int times)
{
    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM14);
    LL_mDelay(2);
    LL_WWDG_SetCounter(WWDG, 64);
    LL_TIM_CC_EnableChannel(TIM14, LL_TIM_CHANNEL_CH1);
    LL_TIM_EnableCounter(TIM14);

    for (int i = 0; i < times; i++) {
        LL_TIM_OC_SetCompareCH1(TIM14, 750);
        LL_mDelay(100);
        LL_WWDG_SetCounter(WWDG, 64);
        LL_TIM_OC_SetCompareCH1(TIM14, 0);
        if (i < times - 1) {
            LL_mDelay(100);
            LL_WWDG_SetCounter(WWDG, 64);
        }
    }

    LL_TIM_CC_DisableChannel(TIM14, LL_TIM_CHANNEL_CH1);
    LL_TIM_DisableCounter(TIM14);
    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);
}

/* 两个电磁锁是否均处于关闭状态(IO低电平) */
static bool locks_are_closed(void)
{
    return !(LL_GPIO_ReadInputPort(LOCK_SW1_GPIO_Port) & LOCK_SW1_Pin)
        && !(LL_GPIO_ReadInputPort(LOCK_SW2_GPIO_Port) & LOCK_SW2_Pin);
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
  LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);
  LL_GPIO_ResetOutputPin(LOCK_OUT_CTRL_GPIO_Port, LOCK_OUT_CTRL_Pin);

  // 设置初始RTC闹钟
  rtc_set_alarm_delta(IDLE_TIMEOUT_SEC);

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

    // 刷新 WWDG，超时 ~175ms，需要在每轮循环及长延时前刷新
    LL_WWDG_SetCounter(WWDG, 64);

    // 空闲定时器重置条件: 触摸/锁打开/外部5V → 重设RTC闹钟
    if (touch1 || touch2 || power_good || !locks_are_closed()) {
        rtc_alarm_fired = false;
        LL_RTC_ClearFlag_ALRA(RTC);
        rtc_set_alarm_delta(IDLE_TIMEOUT_SEC);
    }

    if (!touch1 && !touch2)
    {
      // --- 空闲态: 两个触摸传感器均未触发 ---
      beep_status = false;
      LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);  // 关 TIM14 时钟省电
      LL_GPIO_ResetOutputPin(LOCK_OUT_CTRL_GPIO_Port, LOCK_OUT_CTRL_Pin); // 关锁驱动
      LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);       // CE=LOW, 使能超级电容充电

      // 串口OTA检测: 收到 "+++" 序列则进入OTA模式
      if ((USART1->ISR & USART_ISR_RXNE_RXFNE) != 0U) {
        uint8_t ch = (uint8_t)(USART1->RDR & 0xFFU);
        if (ch == '+') {
          ota_detect_state++;
          if (ota_detect_state >= 3) {
            ota_detect_state = 0;
            if (OTA_RequestUpdate() == 0) {
              NVIC_SystemReset();
            }
          }
        } else {
          ota_detect_state = 0;
        }
      }
    }
    else if (touch1 && touch2)
    {
      // --- 解锁态: 两个触摸传感器同时触发 ---
      sleep_counter = 0;  // 重置空闲计数
      beep_status = false;

      // 蜂鸣提示音: 750/1500 = 50% 占空比, 1kHz PWM
      LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM14);
      LL_mDelay(2);  // 等待时钟稳定
      LL_WWDG_SetCounter(WWDG, 64);  // 刷新 WWDG
      LL_TIM_CC_EnableChannel(TIM14, LL_TIM_CHANNEL_CH1);
      LL_TIM_EnableCounter(TIM14);

      LL_TIM_OC_SetCompareCH1(TIM14, 750);
      LL_mDelay(100);  // 鸣 100ms
      LL_WWDG_SetCounter(WWDG, 64);
      LL_TIM_OC_SetCompareCH1(TIM14, 0);
      LL_mDelay(100);  // 停 100ms
      LL_WWDG_SetCounter(WWDG, 64);
      LL_TIM_OC_SetCompareCH1(TIM14, 750);
      LL_mDelay(100);  // 鸣 100ms

      // STAT=HIGH=充电中 (超级电容未就绪), 延长蜂鸣提示用户等待
      if (LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin)
      {
        LL_WWDG_SetCounter(WWDG, 64);
        LL_TIM_OC_SetCompareCH1(TIM14, 0);
        LL_mDelay(100);
        LL_WWDG_SetCounter(WWDG, 64);
        LL_TIM_OC_SetCompareCH1(TIM14, 750);
        LL_mDelay(100);
      }

      // 停止蜂鸣
      LL_WWDG_SetCounter(WWDG, 64);
      LL_TIM_OC_SetCompareCH1(TIM14, 0);
      LL_TIM_CC_DisableChannel(TIM14, LL_TIM_CHANNEL_CH1);
      LL_TIM_DisableCounter(TIM14);
      LL_mDelay(100);
      LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);

      // 保持确认: 等待 1 秒确认用户持续双触摸, 防止误触发
      for (int i = 0; i < 10; i++)
      {
        LL_WWDG_SetCounter(WWDG, 64);  // 每 100ms 刷新 WWDG
        if (!touch1 || !touch2)
        {
          touch1 = false;
          touch2 = false;
          break;  // 中途松手, 放弃解锁
        }
        LL_mDelay(100);
      }

      // STAT=LOW=充电完成 (超级电容就绪), 执行开锁
      if (touch1 && touch2 && !(LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin))
      {
        touch1 = false;
        touch2 = false;
        LL_GPIO_SetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);   // CE=HIGH, 关断充电器, 防止锁脉冲影响充电回路
        LL_mDelay(10);
        LL_WWDG_SetCounter(WWDG, 64);                                    // 刷新 WWDG
        LL_GPIO_SetOutputPin(LOCK_OUT_CTRL_GPIO_Port, LOCK_OUT_CTRL_Pin); // 脉冲开锁
        LL_mDelay(150);                                                   // 前半段 150ms
        LL_WWDG_SetCounter(WWDG, 64);                                    // 刷新 WWDG
        LL_mDelay(150);                                                   // 后半段 150ms, 合计 300ms
        LL_GPIO_ResetOutputPin(LOCK_OUT_CTRL_GPIO_Port, LOCK_OUT_CTRL_Pin); // 关断锁驱动
        LL_mDelay(10);
        LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);   // CE=LOW, 重新使能超级电容充电
      }
    }
    else
    {
      // --- 警告态: 仅单个触摸触发 ---
      sleep_counter = 0;
      // STAT=LOW=充电完成 (超级电容就绪), 仅单触摸触发短促蜂鸣警告
      if (!beep_status && !(LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin))
      {
        beep_status = true;
        LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM14);
        LL_mDelay(2);
        LL_WWDG_SetCounter(WWDG, 64);  // 刷新 WWDG
        LL_GPIO_ResetOutputPin(LOCK_OUT_CTRL_GPIO_Port, LOCK_OUT_CTRL_Pin);
        LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);

        LL_TIM_CC_EnableChannel(TIM14, LL_TIM_CHANNEL_CH1);
        LL_TIM_EnableCounter(TIM14);
        LL_TIM_OC_SetCompareCH1(TIM14, 750);
        LL_mDelay(100);  // 短鸣 100ms
        LL_TIM_OC_SetCompareCH1(TIM14, 0);
        LL_TIM_CC_DisableChannel(TIM14, LL_TIM_CHANNEL_CH1);
        LL_TIM_DisableCounter(TIM14);
        LL_mDelay(100);
        LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);
      }
    }

    // 主循环 100ms 节拍, 同时作为休眠倒计时
    LL_mDelay(100);

    // 空闲累计约 1 秒 (10 × 100ms) 后进入 STOP0 低功耗模式
    // 任意 EXTI 事件 (触摸 / 电源切换 / RTC 闹钟) 可唤醒
    // STM32C0 仅支持 STOP0, 唤醒后 HSI 自动恢复, 无需重配时钟
    sleep_counter++;
    if (sleep_counter >= 10)
    {
      sleep_counter = 0;

      if (rtc_alarm_fired && !power_good && locks_are_closed() && !touch1 && !touch2)
      {
        // --- 深度休眠: 8小时无活动, 电池供电, 锁关闭 ---
        deep_sleep_active = true;
        // 关闭充电以节省功耗
        LL_GPIO_SetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);
        LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);

#if DEBUG_FAST_IDLE
        LL_PWR_SetPowerMode(LL_PWR_MODE_SLEEP);
        LL_LPM_EnableSleep();
#else
        LL_PWR_SetPowerMode(LL_PWR_MODE_STOP0);
        LL_PWR_EnableFlashPowerDownInStop();
        LL_LPM_EnableDeepSleep();
#endif
        LL_WWDG_SetCounter(WWDG, 64);
        __WFI();  // 等待触摸EXTI唤醒

        // 从深度休眠唤醒
        deep_sleep_active = false;
        touch1 = false;
        touch2 = false;
        rtc_alarm_fired = false;

        // 重新使能充电
        LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port, BQ25173_CE_Pin);
        LL_mDelay(50);

        // 等待超级电容充满
        while (LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin) {
          for (int i = 0; i < 10; i++) {
            LL_WWDG_SetCounter(WWDG, 64);
            LL_mDelay(100);
          }
        }

        // 蜂鸣3次提示
        buzzer_beep_times(3);
        rtc_set_alarm_delta(IDLE_TIMEOUT_SEC);
      }
      else
      {
        // --- 常规低功耗: 1秒无触摸进入STOP ---
#if DEBUG_FAST_IDLE
        LL_PWR_SetPowerMode(LL_PWR_MODE_SLEEP);
        LL_LPM_EnableSleep();
#else
        LL_PWR_SetPowerMode(LL_PWR_MODE_STOP0);
        LL_PWR_EnableFlashPowerDownInStop();
        LL_LPM_EnableDeepSleep();
#endif
        __WFI();  // 等待中断唤醒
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
