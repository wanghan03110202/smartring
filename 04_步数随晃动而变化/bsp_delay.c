/* ============================================================
 * bsp_delay.c —— SysTick 精确延时实现
 *
 * 原理：SysTick 是 24 位向下计数器，时钟源设为 HCLK(72MHz)。
 *       重装载值设为 0xFFFFFF，让它一直循环计数。
 *       通过读取当前 VAL 的差值累计经过的周期数，精确延时。
 *
 * 72MHz 下 1us = 72 个周期。用 SysTick 不受编译器优化影响，
 * 彻底解决"空循环 NOP 延时不准"的问题（DHT11 时序关键）。
 * ============================================================ */
#include "bsp_delay.h"

static uint32_t g_fac_us = 0;   /* 每 us 对应的 SysTick 周期数 */

void Delay_Init(void)
{
    /* SysTick 时钟源 = HCLK = 72MHz，不使用中断（纯轮询） */
    SysTick_CLKSourceConfig(SysTick_CLKSource_HCLK);
    g_fac_us = SystemCoreClock / 1000000UL;   /* 72 */

    /* 装载最大值，启动循环计数，不使能中断
     * 关键：必须显式保留 CLKSOURCE 位（=HCLK 72MHz）。
     * 若只写 ENABLE 位，会把时钟源清成 HCLK/8=9MHz，
     * 导致所有延时慢 8 倍，DHT11 时序窗口完全错乱（实测 E:1）。 */
    SysTick->LOAD = 0x00FFFFFFUL;
    SysTick->VAL  = 0x00;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
}

void Delay_us(uint32_t us)
{
    uint32_t ticks = us * g_fac_us;
    uint32_t last = SysTick->VAL;
    uint32_t elapsed = 0;
    const uint32_t reload = SysTick->LOAD;

    while (elapsed < ticks)
    {
        uint32_t now = SysTick->VAL;
        if (now != last)
        {
            if (now < last)      elapsed += last - now;              /* 未重载 */
            else                 elapsed += reload - now + last;     /* 跨越重载点 */
            last = now;
        }
    }
}

void Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        Delay_us(1000UL);
    }
}
