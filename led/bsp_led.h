/**
 ******************************************************************************
 * @file    bsp_led.h
 * @brief   野火“指南者”板载 RGB 全彩 LED 驱动头文件
 *
 * 硬件依据（原理图第 2 页 LED 电路）：
 *   LED_R -> PB5（经 R26 470R，网络标号 TIM3_CH2 / LED_R）
 *   LED_G -> PB0（经 R24 330R，网络标号 TIM3_CH3 / LED_G）
 *   LED_B -> PB1（经 R44 100R，网络标号 TIM3_CH4 / LED_B）
 *   三个 LED 的公共端接 3V3，阴极经限流电阻接 GPIO。
 *
 *   因此是低电平有效（共阳极接法）：GPIO 输出低电平(0) 点亮，输出高电平(1) 熄灭。
 ******************************************************************************
 */

#ifndef __BSP_LED_H
#define __BSP_LED_H

#include "stm32f10x.h"

/* 红、绿、蓝三个通道对应的 GPIO */
#define LED_R_GPIO_PORT       GPIOB
#define LED_R_GPIO_CLK        RCC_APB2Periph_GPIOB
#define LED_R_GPIO_PIN        GPIO_Pin_5    /* 红 = PB5 */

#define LED_G_GPIO_PORT       GPIOB
#define LED_G_GPIO_CLK        RCC_APB2Periph_GPIOB
#define LED_G_GPIO_PIN        GPIO_Pin_0    /* 绿 = PB0 */

#define LED_B_GPIO_PORT       GPIOB
#define LED_B_GPIO_CLK        RCC_APB2Periph_GPIOB
#define LED_B_GPIO_PIN        GPIO_Pin_1    /* 蓝 = PB1 */

/* 所有 LED 引脚（同在 GPIOB：PB0/PB1/PB5） */
#define LED_GPIO_PORT         GPIOB
#define LED_GPIO_CLK          RCC_APB2Periph_GPIOB
#define LED_GPIO_PIN_ALL      (GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5)

/* 共阳极低电平点亮 */
#define LED_R_ON()            GPIO_ResetBits(LED_R_GPIO_PORT, LED_R_GPIO_PIN)
#define LED_R_OFF()           GPIO_SetBits(LED_R_GPIO_PORT, LED_R_GPIO_PIN)
#define LED_G_ON()            GPIO_ResetBits(LED_G_GPIO_PORT, LED_G_GPIO_PIN)
#define LED_G_OFF()           GPIO_SetBits(LED_G_GPIO_PORT, LED_G_GPIO_PIN)
#define LED_B_ON()            GPIO_ResetBits(LED_B_GPIO_PORT, LED_B_GPIO_PIN)
#define LED_B_OFF()           GPIO_SetBits(LED_B_GPIO_PORT, LED_B_GPIO_PIN)

/* 全灭 */
#define LED_ALL_OFF()         do { LED_R_OFF(); LED_G_OFF(); LED_B_OFF(); } while (0)

/* 七种颜色组合：红、绿、蓝、红绿、红蓝、绿蓝、红绿蓝(白) */
#define LED_COLOR_RED()       do { LED_R_ON();  LED_G_OFF(); LED_B_OFF(); } while (0)
#define LED_COLOR_GREEN()     do { LED_R_OFF(); LED_G_ON();  LED_B_OFF(); } while (0)
#define LED_COLOR_BLUE()      do { LED_R_OFF(); LED_G_OFF(); LED_B_ON();  } while (0)
#define LED_COLOR_RG()        do { LED_R_ON();  LED_G_ON();  LED_B_OFF(); } while (0)   /* 红 + 绿 */
#define LED_COLOR_RB()        do { LED_R_ON();  LED_G_OFF(); LED_B_ON();  } while (0)   /* 红 + 蓝 */
#define LED_COLOR_GB()        do { LED_R_OFF(); LED_G_ON();  LED_B_ON();  } while (0)   /* 绿 + 蓝 */
#define LED_COLOR_WHITE()     do { LED_R_ON();  LED_G_ON();  LED_B_ON();  } while (0)   /* 红 + 绿 + 蓝 = 白 */

/* 函数接口 */
void LED_GPIO_Config(void);   /* 初始化 GPIOB 的 PB0/PB1/PB5，默认全灭 */

#endif /* __BSP_LED_H */
