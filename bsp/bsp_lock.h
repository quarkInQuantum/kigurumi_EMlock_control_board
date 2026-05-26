/**
  ******************************************************************************
  * @file    bsp_lock.h
  * @brief   电磁锁与超级电容充电器驱动头文件
  *
  *          硬件连接:
  *          - BQ25173_CE    (PC14): 充电器使能, LOW=充电 / HIGH=关断
  *          - BQ25173_STAT  (PC15): 充电状态, LOW=完成 / HIGH=充电中
  *          - LOCK_OUT_CTRL (PA5):  锁驱动输出, HIGH=开锁脉冲
  *          - LOCK_SW1      (PA7):  左锁微动开关, HIGH=左锁开
  *          - LOCK_SW2      (PA8):  右锁微动开关, HIGH=右锁开
  *
  *          开锁流程:
  *          双触摸确认 → 关充电器(防干扰) → 300ms脉冲 → 关锁 → 重新充电
  ******************************************************************************
  */
#ifndef BSP_LOCK_H
#define BSP_LOCK_H

#include <stdbool.h>
#include "main.h"

/** @defgroup BSP_Charger_Control BQ25173 超级电容充电器控制宏
  * @brief  CE 低有效使能充电, STAT 低有效表示充电完成
  * @{
  */
/** 使能充电: CE = LOW, BQ25173 开始给超级电容充电 */
#define BSP_Charger_Enable()        LL_GPIO_ResetOutputPin(BQ25173_CE_GPIO_Port,    BQ25173_CE_Pin)
/** 关断充电: CE = HIGH, 锁脉冲前关断以保护充电回路 */
#define BSP_Charger_Disable()       LL_GPIO_SetOutputPin(BQ25173_CE_GPIO_Port,      BQ25173_CE_Pin)
/** 查询充电状态: 读 STAT 引脚, 返回 true 表示充电中 (超级电容未就绪) */
#define BSP_Charger_IsCharging()    ((LL_GPIO_ReadInputPort(BQ25173_STAT_GPIO_Port) & BQ25173_STAT_Pin) != 0U)
/** 查询充电完成: STAT = LOW → 充电完成 (超级电容就绪), 该状态下可安全开锁 */
#define BSP_Charger_IsChargeDone()  (!BSP_Charger_IsCharging())
/**
  * @}
  */

/** @defgroup BSP_Lock_Output 电磁锁驱动输出控制宏
  * @brief  LOCK_OUT_CTRL (PA5) 推挽输出, HIGH = 开锁脉冲
  * @{
  */
/** 使能锁驱动输出: LOCK_OUT_CTRL = HIGH → 电磁锁通电开锁 */
#define BSP_LockOutput_Enable()     LL_GPIO_SetOutputPin(LOCK_OUT_CTRL_GPIO_Port,    LOCK_OUT_CTRL_Pin)
/** 关闭锁驱动输出: LOCK_OUT_CTRL = LOW → 电磁锁断电关闭 */
#define BSP_LockOutput_Disable()    LL_GPIO_ResetOutputPin(LOCK_OUT_CTRL_GPIO_Port,  LOCK_OUT_CTRL_Pin)
/**
  * @}
  */

/** @defgroup BSP_Lock_Functions 电磁锁功能函数
  * @{
  */
/** @brief 检测两个电磁锁是否均处于关闭状态
  * @retval true:  两锁均关闭 (LOCK_SW1=LOW 且 LOCK_SW2=LOW)
  * @retval false: 至少一锁打开
  */
bool BSP_Lock_AllClosed(void);

/** @brief 发送 300ms 脉冲驱动电磁锁开锁
  * @note  时序: 关充电器 → 10ms → 300ms脉冲 → 10ms → 重新开充电器
  * @note  脉冲期间分两段各 150ms 并刷新 WWDG, 防止看门狗超时
  * @retval None
  */
void BSP_Lock_PulseOpen(void);
/**
  * @}
  */

#endif /* BSP_LOCK_H */
