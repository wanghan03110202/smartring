/**
 ******************************************************************************
 * @file    bsp_delay.h
 * @brief   毫秒延时（SysTick 查询方式，不占用中断）
 ******************************************************************************
 */

#ifndef __BSP_DELAY_H
#define __BSP_DELAY_H

#include "stm32f10x.h"

void Delay_Init(void);
void Delay_ms(uint32_t ms);

#endif /* __BSP_DELAY_H */
