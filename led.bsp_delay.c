/**
 ******************************************************************************
 * @file    bsp_delay.c
 * @brief   毫秒延时：SysTick 查询 COUNTFLAG，不开启中断
 *
 * 注意：SysTick->CTRL 必须置位 CLKSOURCE(bit2)，时钟源才是 HCLK；
 *       若不置位则使用 HCLK/8，延时会变成 8 倍。
 ******************************************************************************
 */

#include "bsp_delay.h"
#include "system_stm32f10x.h"

/**
 * @brief  延时初始化（SysTick 在每次 Delay_ms 中动态装载，这里留空）
 */
void Delay_Init(void)
{
}

/**
 * @brief  毫秒延时
 * @param  ms 需要延时的毫秒数
 */
void Delay_ms(uint32_t ms)
{
    uint32_t i;

    for (i = 0; i < ms; i++)
    {
        /* 关闭 SysTick，防止上一次状态影响本次装载 */
        SysTick->CTRL = 0UL;

        /* SystemCoreClock 由 system_stm32f10x.c 提供，指南者板为 72MHz */
        SysTick->LOAD = (SystemCoreClock / 1000UL) - 1UL;   /* 1ms 装载值 */

        SysTick->VAL  = 0UL;                                /* 写 VAL 清 COUNTFLAG */
        SysTick->CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_CLKSOURCE_Msk;
                                                            /* 使能，时钟源 = HCLK，无中断 */

        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0UL)
        {
            /* 等待计数到 0，COUNTFLAG 置位 */
        }

        SysTick->CTRL = 0UL;                                /* 关闭 SysTick */
    }
}
