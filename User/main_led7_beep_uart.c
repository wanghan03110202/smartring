/**
 ******************************************************************************
 * @file    main_led7_beep_uart.c
 * @brief   SysTick 精准 500ms 定时 + RGB LED 七色循环 + 串口指令控制
 *
 * 功能：
 *   1. RGB LED 自动循环显示 7 种颜色，每色精准 500ms（SysTick 定时）
 *      红 -> 绿 -> 蓝 -> 黄 -> 紫 -> 青 -> 白
 *   2. 串口 USART1（115200-8N1）指令：
 *        发 '1' -> 红灯亮（退出自动循环，固定红灯）
 *        发 '2' -> 红灯灭（全灭）
 *        发 '3' -> 蜂鸣器响
 *        发 '4' -> 蜂鸣器不响
 *      每发一个字符，串口原样回显一个字符。
 *
 * 硬件：野火“指南者”STM32F103VET6
 *   USART1 : TX=PA9, RX=PA10, 115200-8-N-1
 *   RGB LED: PB5=红, PB0=绿, PB1=蓝，共阳极低电平点亮
 *   蜂鸣器 : PA8，高电平响
 *
 * 说明：SysTick 采用轮询 COUNTFLAG 方式（精准到 1ms），不进中断，
 *       因此不与 stm32f10x_it.c 里的 SysTick_Handler 冲突，单文件自包含。
 *       一个工程只能有一个 main() 和 USART1_IRQHandler()，
 *       请用本文件替换 User\main.c（原文件已备份为 main.c.bak_*）。
 ******************************************************************************
 */

#include "stm32f10x.h"

/* ===== RGB LED：PB5=红, PB0=绿, PB1=蓝，低电平点亮 ===== */
#define LED_R_PORT    GPIOB
#define LED_R_PIN     GPIO_Pin_5
#define LED_G_PORT    GPIOB
#define LED_G_PIN     GPIO_Pin_0
#define LED_B_PORT    GPIOB
#define LED_B_PIN     GPIO_Pin_1
#define LED_PORT      GPIOB
#define LED_CLK       RCC_APB2Periph_GPIOB
#define LED_PIN_ALL   (GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5)

#define LED_R_ON()    GPIO_ResetBits(LED_R_PORT, LED_R_PIN)
#define LED_R_OFF()   GPIO_SetBits(LED_R_PORT, LED_R_PIN)
#define LED_G_ON()    GPIO_ResetBits(LED_G_PORT, LED_G_PIN)
#define LED_G_OFF()   GPIO_SetBits(LED_G_PORT, LED_G_PIN)
#define LED_B_ON()    GPIO_ResetBits(LED_B_PORT, LED_B_PIN)
#define LED_B_OFF()   GPIO_SetBits(LED_B_PORT, LED_B_PIN)
#define LED_ALL_OFF() do { LED_R_OFF(); LED_G_OFF(); LED_B_OFF(); } while (0)

/* 七种颜色组合 */
#define LED_COLOR_RED()    do { LED_R_ON();  LED_G_OFF(); LED_B_OFF(); } while (0)  /* 红 */
#define LED_COLOR_GREEN()  do { LED_R_OFF(); LED_G_ON();  LED_B_OFF(); } while (0)  /* 绿 */
#define LED_COLOR_BLUE()   do { LED_R_OFF(); LED_G_OFF(); LED_B_ON();  } while (0)  /* 蓝 */
#define LED_COLOR_YELLOW() do { LED_R_ON();  LED_G_ON();  LED_B_OFF(); } while (0)  /* 红+绿 = 黄 */
#define LED_COLOR_PURPLE() do { LED_R_ON();  LED_G_OFF(); LED_B_ON();  } while (0)  /* 红+蓝 = 紫 */
#define LED_COLOR_CYAN()   do { LED_R_OFF(); LED_G_ON();  LED_B_ON();  } while (0)  /* 绿+蓝 = 青 */
#define LED_COLOR_WHITE()  do { LED_R_ON();  LED_G_ON();  LED_B_ON();  } while (0)  /* 红+绿+蓝 = 白 */

/* ===== 蜂鸣器：PA8，高电平响 ===== */
#define BEEP_PORT   GPIOA
#define BEEP_CLK    RCC_APB2Periph_GPIOA
#define BEEP_PIN    GPIO_Pin_8
#define BEEP_ON()   GPIO_SetBits(BEEP_PORT, BEEP_PIN)
#define BEEP_OFF()  GPIO_ResetBits(BEEP_PORT, BEEP_PIN)

/* 自动循环标志：1 = 七色自动循环，0 = 串口已接管（手动） */
static volatile uint8_t g_auto_mode = 1;

/* ===== SysTick 精准毫秒延时：轮询 COUNTFLAG，不占用中断 ===== */
static void SysTick_Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        SysTick->CTRL = 0UL;                                    /* 关闭并清状态 */
        SysTick->LOAD = (SystemCoreClock / 1000UL) - 1UL;       /* 1ms 重装值 */
        SysTick->VAL  = 0UL;                                    /* 写 VAL 清 COUNTFLAG */
        SysTick->CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_CLKSOURCE_Msk;
                                                                /* 使能，时钟源 = HCLK */
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0UL)
        {
            /* 等待计数到 0，即 1ms 到 */
        }
        SysTick->CTRL = 0UL;                                    /* 关闭 SysTick */
    }
}

/* ===== LED GPIO 初始化 ===== */
static void LED_GPIO_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(LED_CLK, ENABLE);
    gpio.GPIO_Pin   = LED_PIN_ALL;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_PORT, &gpio);

    LED_ALL_OFF();                                              /* 上电全灭 */
}

/* ===== 蜂鸣器 GPIO 初始化 ===== */
static void BEEP_GPIO_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(BEEP_CLK, ENABLE);
    gpio.GPIO_Pin   = BEEP_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(BEEP_PORT, &gpio);

    BEEP_OFF();                                                 /* 上电静音 */
}

/* ===== USART1 初始化：115200-8-N-1，接收中断 ===== */
static void USART1_Init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;
    NVIC_InitTypeDef nvic;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    gpio.GPIO_Pin = GPIO_Pin_9;                                 /* PA9 = TX */
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &gpio);

    gpio.GPIO_Pin = GPIO_Pin_10;                                /* PA10 = RX */
    gpio.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &gpio);

    usart.USART_BaudRate = 115200;
    usart.USART_WordLength = USART_WordLength_8b;
    usart.USART_StopBits = USART_StopBits_1;
    usart.USART_Parity = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &usart);

    nvic.NVIC_IRQChannel = USART1_IRQn;
    nvic.NVIC_IRQChannelPreemptionPriority = 0;
    nvic.NVIC_IRQChannelSubPriority = 0;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART1, ENABLE);
}

/* ===== 串口1中断：回显 + 指令解析 ===== */
void USART1_IRQHandler(void)
{
    uint8_t ch;

    if (USART_GetITStatus(USART1, USART_IT_RXNE) == SET)
    {
        ch = (uint8_t)USART_ReceiveData(USART1);                /* 读 DR 自动清 RXNE */

        switch (ch)
        {
            case '1': g_auto_mode = 0; LED_COLOR_RED();   break;  /* 红灯亮 */
            case '2': g_auto_mode = 0; LED_ALL_OFF();      break;  /* 红灯灭（全灭）*/
            case '3': BEEP_ON();                           break;  /* 蜂鸣器响 */
            case '4': BEEP_OFF();                          break;  /* 蜂鸣器不响 */
            default: break;
        }

        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
        USART_SendData(USART1, ch);                             /* 原样回显 */
    }
}

/* ===== 主函数：默认七色循环，可被串口指令接管 ===== */
int main(void)
{
    LED_GPIO_Init();
    BEEP_GPIO_Init();
    USART1_Init();

    while (1)
    {
        if (g_auto_mode)
        {
            LED_COLOR_RED();    SysTick_Delay_ms(500); if (!g_auto_mode) break;
            LED_COLOR_GREEN();  SysTick_Delay_ms(500); if (!g_auto_mode) break;
            LED_COLOR_BLUE();   SysTick_Delay_ms(500); if (!g_auto_mode) break;
            LED_COLOR_YELLOW(); SysTick_Delay_ms(500); if (!g_auto_mode) break;
            LED_COLOR_PURPLE(); SysTick_Delay_ms(500); if (!g_auto_mode) break;
            LED_COLOR_CYAN();   SysTick_Delay_ms(500); if (!g_auto_mode) break;
            LED_COLOR_WHITE();  SysTick_Delay_ms(500); if (!g_auto_mode) break;
        }
        else
        {
            SysTick_Delay_ms(10);                               /* 手动模式，等待串口指令 */
        }
    }
}
