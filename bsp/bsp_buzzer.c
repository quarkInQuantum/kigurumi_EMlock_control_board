/**
  ******************************************************************************
  * @file    bsp_buzzer.c
  * @brief   蜂鸣器驱动实现
  * @note    硬件: TIM14_CH1 → PA4 → 无源蜂鸣器
  *          - PWM 基频 1kHz (ARR=1499, PSC=0, CLK=1.5MHz)
  *          - 占空比 50% (CCR=750) 为蜂鸣音, 0% 为静音
  *          - 每次调用完毕后关闭 TIM14 时钟以节省功耗
  ******************************************************************************
  */
#include "bsp_buzzer.h"
#include "main.h"
#include "tim.h"
#include "wwdg.h"

/**
  * @brief  蜂鸣器鸣叫指定次数
  * @param  times: 鸣叫次数 (1~N), 每声 100ms 鸣 / 100ms 停
  * @note   TIM14 PWM 频率 = 1.5MHz / 1500 = 1kHz
  *         CCR=750 → 50% 占空比, 输出标准蜂鸣音
  *         CCR=0   → 静音 (输出恒低)
  *         每声之间刷新 WWDG 以防止长蜂鸣序列触发看门狗复位
  * @retval None
  */
void BSP_Buzzer_BeepTimes(int times)
{
    /* 使能 TIM14 时钟, 等待 2ms 稳定 */
    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM14);
    LL_mDelay(2);
    LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);  /* 喂狗 */

    /* 使能 PWM 输出和计数器 */
    LL_TIM_CC_EnableChannel(TIM14, LL_TIM_CHANNEL_CH1);
    LL_TIM_EnableCounter(TIM14);

    for (int i = 0; i < times; i++) {
        LL_TIM_OC_SetCompareCH1(TIM14, 750);    /* 50% 占空比 → 蜂鸣音响 */
        LL_mDelay(100);
        LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);  /* 喂狗 */
        LL_TIM_OC_SetCompareCH1(TIM14, 0);      /* 0% 占空比 → 静音 */
        if (i < times - 1) {
            LL_mDelay(100);                      /* 鸣叫间隔 (最后一响不延时) */
            LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
        }
    }

    /* 关闭 PWM 和计数器, 关闭时钟以省电 */
    LL_TIM_CC_DisableChannel(TIM14, LL_TIM_CHANNEL_CH1);
    LL_TIM_DisableCounter(TIM14);
    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);
}
