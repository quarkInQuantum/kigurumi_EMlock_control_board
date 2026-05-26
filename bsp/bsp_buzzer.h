/**
  ******************************************************************************
  * @file    bsp_buzzer.h
  * @brief   蜂鸣器驱动头文件
  *
  *          硬件: TIM14_CH1 (PA4, AF4) → 无源蜂鸣器
  *          PWM 基频 1kHz (1.5MHz / 1500), 占空比 50% (CCR=750) 为标准蜂鸣音
  *          每次使用完毕后关闭 TIM14 时钟以节省功耗
  ******************************************************************************
  */
#ifndef BSP_BUZZER_H
#define BSP_BUZZER_H

/** @defgroup BSP_Buzzer 蜂鸣器驱动函数
  * @{
  */
/** @brief 蜂鸣器鸣叫指定次数
  * @param times: 鸣叫次数 (1~N)
  * @note  每声 100ms 鸣 / 100ms 停, 最后一响后不留间隔
  * @note  使用前使能 TIM14 时钟和 PWM, 使用后全部关闭以省电
  * @note  每声之间刷新 WWDG 防止看门狗复位
  * @retval None
  */
void BSP_Buzzer_BeepTimes(int times);
/**
  * @}
  */

#endif /* BSP_BUZZER_H */
