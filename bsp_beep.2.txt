/**
 ******************************************************************************
 * @file    bsp_beep.c
 * @brief   蜂鸣器 GPIO 驱动：PA8 推挽输出，高电平响、低电平静音
 ******************************************************************************
 */

#include "bsp_beep.h"

/**
 * @brief  初始化蜂鸣器 IO：开时钟 -> 配推挽输出 -> 默认静音
 */
void BEEP_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(BEEP_GPIO_CLK, ENABLE);   /* 1. 使能 GPIOA 时钟 */

    GPIO_InitStructure.GPIO_Pin   = BEEP_GPIO_PIN;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP; /* 2. 推挽输出，能直接驱动 Q4 基极 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_GPIO_PORT, &GPIO_InitStructure);  /* 3. 写入寄存器 */

    BEEP_OFF();                                      /* 4. 上电默认不响 */
}

/**
 * @brief  兼容旧工程调用名
 */
void BEEP_GPIO_Config(void)
{
    BEEP_Init();
}

/**
 * @brief  蜂鸣器响：PA8 输出高电平
 */
void BEEP_On(void)
{
    BEEP_ON();
}

/**
 * @brief  蜂鸣器静音：PA8 输出低电平
 */
void BEEP_Off(void)
{
    BEEP_OFF();
}

/**
 * @brief  按状态控制蜂鸣器
 * @param  state 1=响，0=静音
 */
void BEEP_Set(uint8_t state)
{
    if (state)
        BEEP_On();
    else
        BEEP_Off();
}
