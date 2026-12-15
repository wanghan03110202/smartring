/**
 ******************************************************************************
 * @file    main_uart_systick_led.c
 * @brief   串口回显 + SysTick 控制 RGB LED 闪烁（单文件，自包含）
 *
 * 功能：
 *   1. USART1 收到一个字符立刻原样回一个字符（野火调试助手验证）
 *   2. SysTick 做毫秒延时，红/绿/蓝 LED 轮流闪烁
 *
 * 硬件：野火“指南者”STM32F103VET6
 *   USART1 : TX = PA9, RX = PA10, 115200-8-N-1
 *   RGB LED: PB5 = 红, PB0 = 绿, PB1 = 蓝，共阳极低电平点亮
 *
 * 说明：SysTick 采用轮询 COUNTFLAG 的方式（不进中断），
 *       因此不会与 stm32f10x_it.c 里已有的 SysTick_Handler 冲突。
 *
 * 注意：本文件含 main() 和 USART1_IRQHandler()，
 *       一个工程只能有一个 main，请用本文件替换工程里的 User\main.c
 *       （移除原 main.c 后添加本文件，或直接把内容覆盖到 main.c）。
 ******************************************************************************
 */

#include "stm32f10x.h"

/* ========== RGB LED 引脚：PB5=红, PB0=绿, PB1=蓝 ========== */
#define LED_R_PORT    GPIOB
#define LED_R_PIN     GPIO_Pin_5
#define LED_G_PORT    GPIOB
#define LED_G_PIN     GPIO_Pin_0
#define LED_B_PORT    GPIOB
#define LED_B_PIN     GPIO_Pin_1

#define LED_PORT      GPIOB
#define LED_CLK       RCC_APB2Periph_GPIOB
#define LED_PIN_ALL   (GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_5)

/* 共阳极接法：输出低电平点亮，输出高电平熄灭 */
#define LED_R_ON()    GPIO_ResetBits(LED_R_PORT, LED_R_PIN)
#define LED_R_OFF()   GPIO_SetBits(LED_R_PORT, LED_R_PIN)
#define LED_G_ON()    GPIO_ResetBits(LED_G_PORT, LED_G_PIN)
#define LED_G_OFF()   GPIO_SetBits(LED_G_PORT, LED_G_PIN)
#define LED_B_ON()    GPIO_ResetBits(LED_B_PORT, LED_B_PIN)
#define LED_B_OFF()   GPIO_SetBits(LED_B_PORT, LED_B_PIN)
#define LED_ALL_OFF() do { LED_R_OFF(); LED_G_OFF(); LED_B_OFF(); } while (0)

/* ========== SysTick 毫秒延时：轮询 COUNTFLAG，不占用中断 ========== */
static void SysTick_Delay_ms(uint32_t ms)
{
    while (ms--)
    {
        SysTick->CTRL = 0UL;                                   /* 关闭并清状态 */
        SysTick->LOAD = (SystemCoreClock / 1000UL) - 1UL;      /* 1ms 重装值 */
        SysTick->VAL  = 0UL;                                   /* 写 VAL 清 COUNTFLAG */
        SysTick->CTRL = SysTick_CTRL_ENABLE_Msk | SysTick_CTRL_CLKSOURCE_Msk;
                                                               /* 使能，时钟源 = HCLK */
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0UL)
        {
            /* 等待计数到 0 */
        }
        SysTick->CTRL = 0UL;                                   /* 关闭 SysTick */
    }
}

/* ========== LED GPIO 初始化 ========== */
static void LED_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;

    RCC_APB2PeriphClockCmd(LED_CLK, ENABLE);

    GPIO_InitStructure.GPIO_Pin   = LED_PIN_ALL;
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_Out_PP;          /* 推挽输出 */
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LED_PORT, &GPIO_InitStructure);

    LED_ALL_OFF();                                            /* 上电全灭 */
}

/* ========== USART1 初始化：115200-8-N-1，接收中断 ========== */
static void USART1_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA |
                           RCC_APB2Periph_USART1 |
                           RCC_APB2Periph_AFIO, ENABLE);

    /* PA9 -> USART1_TX，复用推挽输出 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    /* PA10 -> USART1_RX，浮空输入 */
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate = 115200;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx;
    USART_Init(USART1, &USART_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = USART1_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    USART_ITConfig(USART1, USART_IT_RXNE, ENABLE);
    USART_Cmd(USART1, ENABLE);
}

/* ========== 串口1中断：收一个字节，立刻原样回发一个字节 ========== */
void USART1_IRQHandler(void)
{
    uint8_t ch;

    if (USART_GetITStatus(USART1, USART_IT_RXNE) == SET)
    {
        ch = (uint8_t)USART_ReceiveData(USART1);   /* 读 DR 自动清 RXNE */
        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
        USART_SendData(USART1, ch);
    }
}

/* ========== 主函数：红绿蓝轮流闪烁，串口独立回显 ========== */
int main(void)
{
    LED_GPIO_Init();      /* LED 初始化，默认全灭 */
    USART1_Init();        /* 串口初始化，收到字符进中断回显 */

    while (1)
    {
        LED_R_ON();       /* 红灯亮 */
        SysTick_Delay_ms(500);
        LED_R_OFF();      /* 红灯灭 */

        LED_G_ON();       /* 绿灯亮 */
        SysTick_Delay_ms(500);
        LED_G_OFF();      /* 绿灯灭 */

        LED_B_ON();       /* 蓝灯亮 */
        SysTick_Delay_ms(500);
        LED_B_OFF();      /* 蓝灯灭 */
    }
}
