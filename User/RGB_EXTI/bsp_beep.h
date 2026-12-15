/**
 * @file    bsp_beep.h
 * @brief   野火“指南者”蜂鸣器驱动
 *
 * 依据原理图第 3 页 BEEP 电路：
 *   PA8 --[R19 1K]-- Q4(S8050,NPN) 基极，蜂鸣器正极接 3V3。
 *   因此 PA8 = 1 导通响，PA8 = 0 截止不响。
 */
#ifndef __BSP_BEEP_H
#define __BSP_BEEP_H

#include "stm32f10x.h"

#define BEEP_GPIO_PORT    GPIOA
#define BEEP_GPIO_CLK     RCC_APB2Periph_GPIOA
#define BEEP_GPIO_PIN     GPIO_Pin_8

#define BEEP_ON()         GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)
#define BEEP_OFF()        GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)
#define BEEP_READ()       GPIO_ReadOutputDataBit(BEEP_GPIO_PORT, BEEP_GPIO_PIN)

void BEEP_GPIO_Config(void);

#endif /* __BSP_BEEP_H */
