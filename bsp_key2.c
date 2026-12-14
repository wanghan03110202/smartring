/**
 ******************************************************************************
 * @file    bsp_key2.c
 * @brief   按键驱动（EXTI 外部中断 + 软件消抖），不使用任何定时器
 *
 * 中断触发：上升沿（按键按下）
 * 消抖方式：进中断后软件延时 20ms 再确认电平，确认有效后置标志位并等待松开
 * 标志位：主循环读 KEY1_PressedFlag() / KEY2_PressedFlag()，读完清标志
 ******************************************************************************
 */
#include "bsp_key2.h"
#include "bsp_delaykey2_sw.h"

/* 按键中断标志，volatile 保证主循环能及时看到中断里的修改 */
static volatile uint8_t s_key1_flag = 0;
static volatile uint8_t s_key2_flag = 0;

/**
 * @brief  初始化 K1(PA0/EXTI0)、K2(PC13/EXTI13)
 */
void KEY_GPIO_Config(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    EXTI_InitTypeDef EXTI_InitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    /* 1. 开 GPIOA / GPIOC / AFIO 时钟 */
    RCC_APB2PeriphClockCmd(KEY1_GPIO_CLK | KEY2_GPIO_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* 2. GPIO 配置为下拉输入（外部已有 4.7K 下拉） */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY1_GPIO_PIN;
    GPIO_Init(KEY1_GPIO_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_GPIO_PIN;
    GPIO_Init(KEY2_GPIO_PORT, &GPIO_InitStructure);

    /* 3. 把 PA0 / PC13 映射到 EXTI0 / EXTI13 */
    GPIO_EXTILineConfig(KEY1_GPIO_SOURCE, KEY1_PIN_SOURCE);
    GPIO_EXTILineConfig(KEY2_GPIO_SOURCE, KEY2_PIN_SOURCE);

    /* 4. EXTI：上升沿中断（按下为高电平） */
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;

    EXTI_InitStructure.EXTI_Line = KEY1_EXTI_LINE;
    EXTI_Init(&EXTI_InitStructure);

    EXTI_InitStructure.EXTI_Line = KEY2_EXTI_LINE;
    EXTI_Init(&EXTI_InitStructure);

    /* 5. NVIC：使能 EXTI0 与 EXTI15_10 中断 */
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;

    NVIC_InitStructure.NVIC_IRQChannel = KEY1_EXTI_IRQn;
    NVIC_Init(&NVIC_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = KEY2_EXTI_IRQn;
    NVIC_Init(&NVIC_InitStructure);
}

/**
 * @brief  直接读某个按键电平（不消抖，调试用）
 */
uint8_t KEY_Read(uint8_t key_no)
{
    if (key_no == 1)
        return (uint8_t)GPIO_ReadInputDataBit(KEY1_GPIO_PORT, KEY1_GPIO_PIN);
    if (key_no == 2)
        return (uint8_t)GPIO_ReadInputDataBit(KEY2_GPIO_PORT, KEY2_GPIO_PIN);
    return 0;
}

/** 读取/清除 K1 标志 */
uint8_t KEY1_PressedFlag(void) { return s_key1_flag; }
void    KEY1_ClearFlag(void)   { s_key1_flag = 0; }

/** 读取/清除 K2 标志 */
uint8_t KEY2_PressedFlag(void) { return s_key2_flag; }
void    KEY2_ClearFlag(void)   { s_key2_flag = 0; }

/**
 * @brief  通用中断处理：延时消抖 -> 确认按下 -> 置标志 -> 等松开
 * @note   最后统一清 EXTI 挂起位，可吃掉消抖期间产生的重复边沿，避免一次 pressing 触发多次
 */
static void KEY_EXTI_Handler(uint32_t line, GPIO_TypeDef* port, uint16_t pin,
                             volatile uint8_t* flag)
{
    volatile uint32_t timeout = (uint32_t)SW_LOOP_PER_MS * 100UL;  /* 约 100ms 防死等 */

    SW_Delay_ms(20);   /* 按下消抖，软件空循环，不用定时器 */

    if (GPIO_ReadInputDataBit(port, pin) == KEY_PRESSED_LEVEL)
    {
        *flag = 1;

        /* 等待松开，保证“按一下”只记一次 */
        while ((GPIO_ReadInputDataBit(port, pin) == KEY_PRESSED_LEVEL) && (timeout--))
        {
            /* 空等 */
        }

        SW_Delay_ms(10);   /* 松开消抖 */
    }

    /* 在最后清挂起位：消抖期间抖动产生的重复中断会被一并清掉 */
    EXTI_ClearITPendingBit(line);
}

/**
 * @brief  K1 中断服务程序：PA0 -> EXTI0
 */
void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET)
    {
        KEY_EXTI_Handler(KEY1_EXTI_LINE, KEY1_GPIO_PORT, KEY1_GPIO_PIN, &s_key1_flag);
    }
}

/**
 * @brief  K2 中断服务程序：PC13 -> EXTI13（与 EXTI10~15 共用）
 */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET)
    {
        KEY_EXTI_Handler(KEY2_EXTI_LINE, KEY2_GPIO_PORT, KEY2_GPIO_PIN, &s_key2_flag);
    }
    else
    {
        /* 其它 EXTI10~15 线路若被使能，需在此自行清除，本工程只用了 EXTI13 */
    }
}
