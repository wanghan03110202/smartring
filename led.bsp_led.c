/**
 ******************************************************************************
 * @file    bsp_led.c
 * @brief   RGB LED 驱动：PB5=红，PB0=绿，PB1=蓝，低电平点亮
 ******************************************************************************
 */

#include "bsp_led.h"

/**
 * @brief  初始化 RGB LED 的 GPIO：推挽输出，上电默认全灭
 */
void LED_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(LED_GPIO_CLK, ENABLE);        /* 1. 开 GPIOB 时钟 */

    GPIO_InitStructure.GPIO_Pin   = LED_GPIO_PIN_ALL;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;    /* 2. 推挽输出 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_GPIO_PORT, &GPIO_InitStructure);       /* 3. 写入寄存器 */

    LED_ALL_OFF();                                      /* 4. 共阳极：输出高电平即熄灭 */
}
