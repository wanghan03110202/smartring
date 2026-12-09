/**
 ******************************************************************************
 * @file    main.c
 * @brief   RGB LED 演示：依次显示 红、绿、蓝、红绿、红蓝、绿蓝、白，循环
 *
 * 硬件：野火“指南者”STM32F103VET6，板载 RGB LED
 *       LED_R=PB5，LED_G=PB0，LED_B=PB1，低电平点亮（共阳极接法）
 *       蜂鸣器不参与本演示，保持静音
 * 编译：Keil MDK5 打开工程 Project/RVMDK（uv4）/iSO-STM32.uvprojx，Rebuild
 ******************************************************************************
 */

#include "stm32f10x.h"
#include "bsp_led.h"
#include "bsp_delay.h"

/* 每种颜色保持的时间，单位 ms，可自行调整 */
#define LED_STEP_MS   1000

/**
 * @brief  主函数
 */
int main(void)
{
    LED_GPIO_Config();         /* PB5(红)/PB0(绿)/PB1(蓝) 推挽输出，默认全灭 */
    Delay_Init();              /* SysTick 毫秒延时初始化 */

    while (1)
    {
        /* 三种基本颜色 */
        LED_COLOR_RED();       Delay_ms(LED_STEP_MS);   /* 红：R */
        LED_COLOR_GREEN();     Delay_ms(LED_STEP_MS);   /* 绿：G */
        LED_COLOR_BLUE();      Delay_ms(LED_STEP_MS);   /* 蓝：B */

        /* 两两组合：红绿、红蓝、绿蓝 */
        LED_COLOR_RG();        Delay_ms(LED_STEP_MS);   /* 红 + 绿 */
        LED_COLOR_RB();        Delay_ms(LED_STEP_MS);   /* 红 + 蓝 */
        LED_COLOR_GB();        Delay_ms(LED_STEP_MS);   /* 绿 + 蓝 */

        /* 三色全亮 = 白 */
        LED_COLOR_WHITE();     Delay_ms(LED_STEP_MS);   /* 红 + 绿 + 蓝 = 白 */
    }
}
