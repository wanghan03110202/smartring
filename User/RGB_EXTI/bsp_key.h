/**
 * @file    bsp_key.h
 * @brief   K1/K2 外部中断驱动（非阻塞消抖，不占用任何定时器）
 *
 * 硬件（原理图第 2 页“按键”）：
 *   K1 = PA0  -> EXTI0，外部 4.7K 下拉，按下接 3V3（按下为高）
 *   K2 = PC13 -> EXTI13，按下接 3V3（按下为高）
 *
 * 灵敏设计：
 *   1) EXTI 上升沿中断里【只置边沿标志 + 清挂起位】，立刻退出，绝不在 ISR 里死等；
 *   2) 消抖放到主循环的 KEY_Check() 状态机，8ms 窗口，非阻塞；
 *   3) 主循环 ~1ms 调用一次 Tick，故按键最快约 9ms 即可响应（旧版 ISR 内 20ms 死等 + 等松开）。
 */
#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/* K1 : PA0 -> EXTI0 */
#define KEY1_GPIO_PORT     GPIOA
#define KEY1_GPIO_CLK      RCC_APB2Periph_GPIOA
#define KEY1_GPIO_PIN      GPIO_Pin_0
#define KEY1_PORT_SOURCE   GPIO_PortSourceGPIOA
#define KEY1_PIN_SOURCE    GPIO_PinSource0
#define KEY1_EXTI_LINE     EXTI_Line0
#define KEY1_EXTI_IRQn     EXTI0_IRQn

/* K2 : PC13 -> EXTI13 */
#define KEY2_GPIO_PORT     GPIOC
#define KEY2_GPIO_CLK      RCC_APB2Periph_GPIOC
#define KEY2_GPIO_PIN      GPIO_Pin_13
#define KEY2_PORT_SOURCE   GPIO_PortSourceGPIOC
#define KEY2_PIN_SOURCE    GPIO_PinSource13
#define KEY2_EXTI_LINE     EXTI_Line13
#define KEY2_EXTI_IRQn     EXTI15_10_IRQn

#define KEY_PRESSED_LEVEL  1

/* 消抖窗口（单位：KEY_Check 调用次数，主循环约 1ms 一次） */
#define KEY_DEBOUNCE_TICKS 8

void KEY_GPIO_Config(void);
void KEY_Check(void);
uint8_t KEY1_PressedFlag(void);
uint8_t KEY2_PressedFlag(void);

#endif /* __BSP_KEY_H */
