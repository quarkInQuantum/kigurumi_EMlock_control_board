#include "bsp_lock.h"
#include "main.h"
#include "gpio.h"
#include "wwdg.h"

/* 两个电磁锁是否均处于关闭状态(IO低电平) */
bool BSP_Lock_AllClosed(void)
{
    return !(LL_GPIO_ReadInputPort(LOCK_SW1_GPIO_Port) & LOCK_SW1_Pin)
        && !(LL_GPIO_ReadInputPort(LOCK_SW2_GPIO_Port) & LOCK_SW2_Pin);
}

/* ── 脉冲开锁 ────────────────────────────────────────────── */

void BSP_Lock_PulseOpen(void)
{
    BSP_Charger_Disable();                                   /* 关断充电器, 防止锁脉冲影响充电回路 */
    LL_mDelay(10);
    LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);       /* 刷新 WWDG */
    BSP_LockOutput_Enable();                                  /* 脉冲开锁 */
    LL_mDelay(150);
    LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);
    LL_mDelay(150);                                          /* 合计 300ms */
    BSP_LockOutput_Disable();                                 /* 关断锁驱动 */
    LL_mDelay(10);
    BSP_Charger_Enable();                                    /* 重新使能充电 */
}
