/* ============================================================
 * bsp_delay.h —— 基于 SysTick 的精确延时（72MHz 内核时钟）
 *   提供 Delay_Init / Delay_us / Delay_ms
 *   不占用 SysTick 中断，纯轮询，裸机可用
 * ============================================================ */
#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#include "stm32f10x.h"

void Delay_Init(void);
void Delay_us(uint32_t us);
void Delay_ms(uint32_t ms);

#endif /* __BSP_DELAY_H */
