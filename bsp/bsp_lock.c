#include "bsp_lock.h"
#include "main.h"
#include "gpio.h"

/* 两个电磁锁是否均处于关闭状态(IO低电平) */
bool BSP_Lock_AllClosed(void)
{
    return !(LL_GPIO_ReadInputPort(LOCK_SW1_GPIO_Port) & LOCK_SW1_Pin)
        && !(LL_GPIO_ReadInputPort(LOCK_SW2_GPIO_Port) & LOCK_SW2_Pin);
}
