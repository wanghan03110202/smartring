/**
 ******************************************************************************
 * @file    bsp_delaykey2_sw.c
 * @brief   纯软件延时：volatile 空循环，不占用 SysTick / TIM2~TIM5
 *
 * 说明：本任务要求“不准使用定时器”，因此这里不用 SysTick，也不用 TIM。
 *       延时精度为大致毫秒级，足够用于按键消抖和 LED 颜色切换节奏。
 ******************************************************************************
 */
#include "bsp_delaykey2_sw.h"

/**
 * @brief  软件毫秒延时（近似）
 * @param  ms 延时的毫秒数
 */
void SW_Delay_ms(uint32_t ms)
{
    volatile uint32_t i;

    while (ms--)
    {
        i = SW_LOOP_PER_MS;
        while (i--)
        {
            /* 空循环，volatile 保证不会被编译器优化掉 */
        }
    }
}
