/**
 ******************************************************************************
 * @file    bsp_key.h
 * @brief   野火“指南者”板载按键驱动
 *
 * 硬件依据（原理图第 2 页“按键”）：
 *   KEY1(K1) -> PA0，外部 4.7K 下拉到 GND，按键另一端接 3V3
 *   KEY2(K2) -> PC13，外部 4.7K 下拉到 GND，按键另一端接 3V3
 *   因此：未按下 = 0，按下 = 1（高电平有效）
 ******************************************************************************
 */
#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#include "stm32f10x.h"

/* K1 */
#define KEY1_GPIO_PORT        GPIOA
#define KEY1_GPIO_CLK         RCC_APB2Periph_GPIOA
#define KEY1_GPIO_PIN         GPIO_Pin_0      /* PA0 */

/* K2 */
#define KEY2_GPIO_PORT        GPIOC
#define KEY2_GPIO_CLK         RCC_APB2Periph_GPIOC
#define KEY2_GPIO_PIN         GPIO_Pin_13     /* PC13 */

/* 原理图：按键接 3V3，4.7K 下拉，故按下读到高电平 */
#define KEY_PRESSED_LEVEL     1
#define KEY_RELEASED_LEVEL    0

void KEY_GPIO_Config(void);     /* 初始化 PA0 / PC13 为下拉输入 */
uint8_t KEY1_Press(void);       /* 返回 1 表示 K1 完成一次“按下并松开” */
uint8_t KEY2_Press(void);       /* 返回 1 表示 K2 完成一次“按下并松开” */
uint8_t KEY_Read(uint8_t key_no); /* 1=K1, 2=K2；直接读电平，不消抖 */

#endif /* __BSP_KEY_H */
