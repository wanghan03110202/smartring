/**
 * @file    bsp_led.h
 * @brief   野火“指南者”板载 RGB 全彩 LED 驱动
 *
 * 依据原理图第 2 页 LED 电路：
 *   LED_R = PB5，LED_G = PB0，LED_B = PB1
 *   三个 LED 共阳极接 3V3，阴极经限流电阻接 GPIO，
 *   因此【低电平点亮、高电平熄灭】。
 */
#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "stm32f10x.h"

#define LED_R_GPIO_PORT     GPIOB
#define LED_R_GPIO_CLK      RCC_APB2Periph_GPIOB
#define LED_R_GPIO_PIN      GPIO_Pin_5   /* 红 R */

#define LED_G_GPIO_PORT     GPIOB
#define LED_G_GPIO_CLK      RCC_APB2Periph_GPIOB
#define LED_G_GPIO_PIN      GPIO_Pin_0   /* 绿 G */

#define LED_B_GPIO_PORT     GPIOB
#define LED_B_GPIO_CLK      RCC_APB2Periph_GPIOB
#define LED_B_GPIO_PIN      GPIO_Pin_1   /* 蓝 B */

#define LED_GPIO_PORT       GPIOB
#define LED_GPIO_CLK        RCC_APB2Periph_GPIOB
#define LED_GPIO_PIN_ALL    (GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5)

#define LED_R_ON()          GPIO_ResetBits(LED_R_GPIO_PORT, LED_R_GPIO_PIN)
#define LED_R_OFF()         GPIO_SetBits(LED_R_GPIO_PORT, LED_R_GPIO_PIN)
#define LED_G_ON()          GPIO_ResetBits(LED_G_GPIO_PORT, LED_G_GPIO_PIN)
#define LED_G_OFF()         GPIO_SetBits(LED_G_GPIO_PORT, LED_G_GPIO_PIN)
#define LED_B_ON()          GPIO_ResetBits(LED_B_GPIO_PORT, LED_B_GPIO_PIN)
#define LED_B_OFF()         GPIO_SetBits(LED_B_GPIO_PORT, LED_B_GPIO_PIN)

#define LED_ALL_OFF()       do { LED_R_OFF(); LED_G_OFF(); LED_B_OFF(); } while (0)

/* 单色 */
#define LED_COLOR_RED()     do { LED_R_ON();  LED_G_OFF(); LED_B_OFF(); } while (0)
#define LED_COLOR_GREEN()   do { LED_R_OFF(); LED_G_ON();  LED_B_OFF(); } while (0)
#define LED_COLOR_BLUE()    do { LED_R_OFF(); LED_G_OFF(); LED_B_ON();  } while (0)

/* 两两组合（按用户要求：红绿 / 红蓝 / 绿蓝，不写成黄/品红/青） */
#define LED_COLOR_RG()      do { LED_R_ON();  LED_G_ON();  LED_B_OFF(); } while (0)
#define LED_COLOR_RB()      do { LED_R_ON();  LED_G_OFF(); LED_B_ON();  } while (0)
#define LED_COLOR_GB()      do { LED_R_OFF(); LED_G_ON();  LED_B_ON();  } while (0)

/* 三色全开 = 白 */
#define LED_COLOR_WHITE()   do { LED_R_ON();  LED_G_ON();  LED_B_ON();  } while (0)

void LED_GPIO_Config(void);

#endif /* __BSP_LED_H */
