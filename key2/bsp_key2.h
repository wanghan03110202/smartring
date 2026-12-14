/**
 ******************************************************************************
 * @file    bsp_key2.h
 * @brief   野火“指南者”板载按键驱动（外部中断 EXTI 版本）
 *
 * 硬件依据（原理图第 2 页“按键”）：
 *   KEY1(K1) -> PA0 -> EXTI0，外部 4.7K 下拉到 GND，按下接 3V3
 *   KEY2(K2) -> PC13 -> EXTI15_10 中的 EXTI13，按下接 3V3
 *   因此：未按下 = 0，按下 = 1（上升沿有效）
 *
 * 本版本用外部中断代替轮询，按键一按下就进中断置标志位，主循环立即响应。
 * 不使用 SysTick，也不使用 TIM2~TIM5；消抖仍用纯软件空循环。
 ******************************************************************************
 */
#ifndef __BSP_KEY2_H
#define __BSP_KEY2_H

#include "stm32f10x.h"

/* K1 : PA0 -> EXTI0 */
#define KEY1_GPIO_PORT        GPIOA
#define KEY1_GPIO_CLK         RCC_APB2Periph_GPIOA
#define KEY1_GPIO_PIN         GPIO_Pin_0
#define KEY1_GPIO_SOURCE      GPIO_PortSourceGPIOA
#define KEY1_PIN_SOURCE       GPIO_PinSource0
#define KEY1_EXTI_LINE        EXTI_Line0
#define KEY1_EXTI_IRQn        EXTI0_IRQn

/* K2 : PC13 -> EXTI13 */
#define KEY2_GPIO_PORT        GPIOC
#define KEY2_GPIO_CLK         RCC_APB2Periph_GPIOC
#define KEY2_GPIO_PIN         GPIO_Pin_13
#define KEY2_GPIO_SOURCE      GPIO_PortSourceGPIOC
#define KEY2_PIN_SOURCE       GPIO_PinSource13
#define KEY2_EXTI_LINE        EXTI_Line13
#define KEY2_EXTI_IRQn        EXTI15_10_IRQn

/* 原理图：按键接 3V3、4.7K 下拉，故按下为高电平 */
#define KEY_PRESSED_LEVEL     1
#define KEY_RELEASED_LEVEL    0

/* 初始化：GPIO + AFIO + EXTI + NVIC */
void KEY_GPIO_Config(void);

/* 中断置位的按键标志：1 表示有一次完整按下，读完请用 KEYx_ClearFlag 清掉 */
uint8_t KEY1_PressedFlag(void);
uint8_t KEY2_PressedFlag(void);
void KEY1_ClearFlag(void);
void KEY2_ClearFlag(void);

/* 直接读电平，不消抖，调试用 */
uint8_t KEY_Read(uint8_t key_no);

#endif /* __BSP_KEY2_H */
