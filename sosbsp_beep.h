/**
 ******************************************************************************
 * @file    bsp_beep.h
 * @brief   野火“指南者”STM32F103 板载蜂鸣器驱动头文件
 *
 * 硬件依据（原理图第 3 页 BEEP 电路）：
 *   PA8 --[R18 1K]-- Q4(S8050, NPN) 基极
 *   Q4 发射极 -> GND，集电极 -> 蜂鸣器 BEEP1 负极
 *   蜂鸣器正极 -> 3V3，两端并联续流二极管 D6
 *
 *   因此：PA8 = 1  ->  Q4 导通  ->  蜂鸣器响
 *         PA8 = 0  ->  Q4 截止  ->  蜂鸣器静音
 ******************************************************************************
 */

#ifndef __BSP_BEEP_H
#define __BSP_BEEP_H

#include "stm32f10x.h"

/* 蜂鸣器连接的 GPIO */
#define BEEP_GPIO_PORT        GPIOA
#define BEEP_GPIO_CLK         RCC_APB2Periph_GPIOA
#define BEEP_GPIO_PIN         GPIO_Pin_8

/* 底层电平控制：1 = 响，0 = 静音 */
#define BEEP_ON()             GPIO_SetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)
#define BEEP_OFF()            GPIO_ResetBits(BEEP_GPIO_PORT, BEEP_GPIO_PIN)
#define BEEP_READ()           GPIO_ReadOutputDataBit(BEEP_GPIO_PORT, BEEP_GPIO_PIN)

/* 函数接口 */
void BEEP_Init(void);                 /* 初始化 PA8 为推挽输出，并默认静音 */
void BEEP_GPIO_Config(void);          /* 兼容旧工程调用名，等同于 BEEP_Init */
void BEEP_On(void);                   /* 响 */
void BEEP_Off(void);                  /* 静音 */
void BEEP_Set(uint8_t state);         /* state=1 响；state=0 静音 */

#endif /* __BSP_BEEP_H */
