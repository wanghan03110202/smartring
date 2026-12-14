/**
 ******************************************************************************
 * @file    bsp_delaykey2_sw.h
 * @brief   纯软件延时（不使用 SysTick，也不使用任何 TIM 定时器）
 ******************************************************************************
 */
#ifndef __BSP_DELAYKEY2_SW_H
#define __BSP_DELAYKEY2_SW_H

#include "stm32f10x.h"

/* 72MHz 下约 1ms 的空循环次数；只用于按键消抖和颜色保持，不要求精确 */
#define SW_LOOP_PER_MS   12000UL

void SW_Delay_ms(uint32_t ms);

#endif /* __BSP_DELAYKEY2_SW_H */
