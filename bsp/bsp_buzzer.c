#include "bsp_buzzer.h"
#include "main.h"
#include "tim.h"
#include "wwdg.h"

/* 蜂鸣器响 times 次, 每次100ms鸣/100ms停 */
void BSP_Buzzer_BeepTimes(int times)
{
    LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_TIM14);
    LL_mDelay(2);
    LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
    LL_TIM_CC_EnableChannel(TIM14, LL_TIM_CHANNEL_CH1);
    LL_TIM_EnableCounter(TIM14);

    for (int i = 0; i < times; i++) {
        LL_TIM_OC_SetCompareCH1(TIM14, 750);
        LL_mDelay(100);
        LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
        LL_TIM_OC_SetCompareCH1(TIM14, 0);
        if (i < times - 1) {
            LL_mDelay(100);
            LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
        }
    }

    LL_TIM_CC_DisableChannel(TIM14, LL_TIM_CHANNEL_CH1);
    LL_TIM_DisableCounter(TIM14);
    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_TIM14);
}
