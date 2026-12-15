/**
 * @file    bsp_delay.h
 * @brief   纯软件毫秒延时（不使用 SysTick，也不使用 TIM2~TIM5）
 */
#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#include "stm32f10x.h"

/* 72MHz 下约 1ms 的空循环次数，只作节奏/节拍用，不要求精确 */
#define DELAY_LOOP_PER_MS  12000UL

void Delay_ms(uint32_t ms);

#endif /* __BSP_DELAY_H */
