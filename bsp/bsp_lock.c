/**
  ******************************************************************************
  * @file    bsp_lock.c
  * @brief   电磁锁驱动实现
  * @note    硬件连接:
  *          - LOCK_OUT_CTRL (PA5): 锁驱动脉冲输出, HIGH=开锁
  *          - LOCK_SW1 (PA7): 左锁微动开关反馈, HIGH=锁开
  *          - LOCK_SW2 (PA8): 右锁微动开关反馈, HIGH=锁开
  *          - BQ25173_CE (PC14): 超级电容充电器使能, LOW=使能充电
  *
  *          脉冲时序:
  *          关充电器 → 10ms 稳定 → 开锁 300ms → 关锁 → 10ms → 重新开充电器
  ******************************************************************************
  */
#include "bsp_lock.h"
#include "main.h"
#include "gpio.h"
#include "wwdg.h"

/**
  * @brief  检测两个电磁锁是否均处于关闭状态
  * @retval true:  两锁均关闭 (LOCK_SW1=LOW AND LOCK_SW2=LOW)
  * @retval false: 至少一锁打开 (任一微动开关 = HIGH)
  */
bool BSP_Lock_AllClosed(void)
{
    return !(LL_GPIO_ReadInputPort(LOCK_SW1_GPIO_Port) & LOCK_SW1_Pin)
        && !(LL_GPIO_ReadInputPort(LOCK_SW2_GPIO_Port) & LOCK_SW2_Pin);
}

/**
  * @brief  发送 300ms 脉冲驱动电磁锁开锁
  * @note   时序: 关充电器(防干扰) → 10ms 稳定 → 300ms 脉冲 → 10ms 稳定 → 重新开充电器
  * @note   300ms 期间分两段 150ms 并刷新 WWDG, 防止看门狗超时
  * @retval None
  */
void BSP_Lock_PulseOpen(void)
{
    BSP_Charger_Disable();                                   /* 关断充电器, 防止锁脉冲影响充电回路 */
    LL_mDelay(10);                                           /* 等待电源稳定 */
    LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);       /* 喂狗 */
    BSP_LockOutput_Enable();                                  /* 脉冲开锁 (LOCK_OUT_CTRL = HIGH) */
    LL_mDelay(150);
    LL_WWDG_SetCounter(WWDG, APP_WWDG_RELOAD_COUNTER);       /* 喂狗 */
    LL_mDelay(150);                                           /* 合计 300ms 脉冲宽度 */
    BSP_LockOutput_Disable();                                 /* 关断锁驱动 (LOCK_OUT_CTRL = LOW) */
    LL_mDelay(10);                                           /* 等待驱动回路稳定 */
    BSP_Charger_Enable();                                    /* 重新使能充电 (CE = LOW) */
}
