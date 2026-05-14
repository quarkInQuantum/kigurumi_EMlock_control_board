#ifndef BSP_LOCK_H
#define BSP_LOCK_H

#include <stdbool.h>
#include "main.h"

/* 锁状态 */
bool BSP_Lock_AllClosed(void);

/* ── BQ25173 超级电容充电器 (CE 低有效, STAT 低=充电完成) ── */
#define BSP_Charger_Enable()        LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port,    BQ25173_CE_Pin)
#define BSP_Charger_Disable()       LL_GPIO_SetOutputPin(BQ25173_CE_GPIO_Port,      BQ25173_CE_Pin)
#define BSP_Charger_IsCharging()    ((LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin) != 0U)
#define BSP_Charger_IsChargeDone()  (!BSP_Charger_IsCharging())

/* ── 锁驱动输出 ─────────────────────────────────────────── */
#define BSP_LockOutput_Enable()     LL_GPIO_SetOutputPin(LOCK_OUT_CTRL_GPIO_Port,    LOCK_OUT_CTRL_Pin)
#define BSP_LockOutput_Disable()    LL_GPIO_ResetOutputPin(LOCK_OUT_CTRL_GPIO_Port,  LOCK_OUT_CTRL_Pin)

/* ── 脉冲开锁: 关充电 → 300ms 脉冲 → 恢复充电 ──────────── */
void BSP_Lock_PulseOpen(void);

#endif
