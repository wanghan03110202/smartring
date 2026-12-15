/**
 * @file    bsp_delay.c
 * @brief   volatile 空循环实现近似毫秒延时，不占用任何硬件定时器
 */
#include "bsp_delay.h"

void Delay_ms(uint32_t ms)
{
    volatile uint32_t i;

    while (ms--)
    {
        i = DELAY_LOOP_PER_MS;
        while (i--)
        {
            /* 空循环，volatile 防止被优化掉 */
        }
    }
}
