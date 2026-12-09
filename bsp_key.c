/**
 ******************************************************************************
 * @file    bsp_key.c
 * @brief   按键扫描：软件延时消抖，等待松开，不使用中断和定时器
 ******************************************************************************
 */
#include "bsp_key.h"
#include "bsp_delay_sw.h"

/**
 * @brief  初始化 K1(PA0)、K2(PC13) 为下拉输入
 */
void KEY_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(KEY1_GPIO_CLK | KEY2_GPIO_CLK, ENABLE);

    /* 外部已有 4.7K 下拉，这里再使能内部下拉，抗干扰更稳 */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY1_GPIO_PIN;
    GPIO_Init(KEY1_GPIO_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_GPIO_PIN;
    GPIO_Init(KEY2_GPIO_PORT, &GPIO_InitStructure);
}

/**
 * @brief  直接读某个按键电平（不消抖）
 * @param  key_no 1=K1, 2=K2
 * @retval 当前电平：0 或 1
 */
uint8_t KEY_Read(uint8_t key_no)
{
    if (key_no == 1)
    {
        return (uint8_t)GPIO_ReadInputDataBit(KEY1_GPIO_PORT, KEY1_GPIO_PIN);
    }
    if (key_no == 2)
    {
        return (uint8_t)GPIO_ReadInputDataBit(KEY2_GPIO_PORT, KEY2_GPIO_PIN);
    }
    return 0;
}

/**
 * @brief  内部通用按键扫描：按下->消抖->等待松开->消抖
 */
static uint8_t KEY_Scan(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin)
{
    if (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == KEY_PRESSED_LEVEL)
    {
        SW_Delay_ms(20);                                  /* 按下消抖 */

        if (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == KEY_PRESSED_LEVEL)
        {
            while (GPIO_ReadInputDataBit(GPIOx, GPIO_Pin) == KEY_PRESSED_LEVEL)
            {
                /* 等待按键松开，保证“按一下”只触发一次 */
            }

            SW_Delay_ms(20);                              /* 松开消抖 */
            return 1;
        }
    }

    return 0;
}

/**
 * @brief  K1 是否完成一次按下
 */
uint8_t KEY1_Press(void)
{
    return KEY_Scan(KEY1_GPIO_PORT, KEY1_GPIO_PIN);
}

/**
 * @brief  K2 是否完成一次按下
 */
uint8_t KEY2_Press(void)
{
    return KEY_Scan(KEY2_GPIO_PORT, KEY2_GPIO_PIN);
}
