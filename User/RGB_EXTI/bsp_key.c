/**
 * @file    bsp_key.c
 * @brief   K1/K2 外部中断 + 非阻塞软件消抖
 *
 * ISR 极短：置边沿标志、清 EXTI 挂起位即退出。
 * 消抖与“等松开”都在 KEY_Check() 里用状态机完成，主循环不会被卡住。
 * 全程不使用 SysTick / TIM2~TIM5。
 */
#include "bsp_key.h"

/* ISR 与主循环之间共享，必须 volatile */
static volatile uint8_t s_k1_edge = 0;   /* ISR 收到 K1 上升沿 */
static volatile uint8_t s_k2_edge = 0;   /* ISR 收到 K2 上升沿 */
static volatile uint8_t s_k1_event = 0;  /* 一次有效“按下”事件，供主循环读取 */
static volatile uint8_t s_k2_event = 0;

/* 以下状态只在主循环（KEY_Check）中访问，无需 volatile */
static uint8_t  k1_state = 0;   /* 0=空闲 1=按下消抖 2=等待松开 */
static uint8_t  k2_state = 0;
static uint16_t k1_count = 0;
static uint16_t k2_count = 0;

/**
 * @brief  初始化 PA0(EXTI0) 与 PC13(EXTI13)，上升沿中断
 */
void KEY_GPIO_Config(void)
{
    GPIO_InitTypeDef  GPIO_InitStructure;
    EXTI_InitTypeDef  EXTI_InitStructure;
    NVIC_InitTypeDef  NVIC_InitStructure;

    /* 1. 开 GPIOA / GPIOC / AFIO 时钟（EXTI 映射需要 AFIO） */
    RCC_APB2PeriphClockCmd(KEY1_GPIO_CLK | KEY2_GPIO_CLK | RCC_APB2Periph_AFIO, ENABLE);

    /* 2. 按键 GPIO：下拉输入，未按下为低，按下为高 */
    GPIO_InitStructure.GPIO_Mode  = GPIO_Mode_IPD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;

    GPIO_InitStructure.GPIO_Pin = KEY1_GPIO_PIN;
    GPIO_Init(KEY1_GPIO_PORT, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = KEY2_GPIO_PIN;
    GPIO_Init(KEY2_GPIO_PORT, &GPIO_InitStructure);

    /* 3. GPIO 映射到 EXTI 线 */
    GPIO_EXTILineConfig(KEY1_PORT_SOURCE, KEY1_PIN_SOURCE);
    GPIO_EXTILineConfig(KEY2_PORT_SOURCE, KEY2_PIN_SOURCE);

    /* 4. EXTI：上升沿中断 */
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;

    EXTI_InitStructure.EXTI_Line = KEY1_EXTI_LINE;
    EXTI_Init(&EXTI_InitStructure);

    EXTI_InitStructure.EXTI_Line = KEY2_EXTI_LINE;
    EXTI_Init(&EXTI_InitStructure);

    /* 5. NVIC：K1、K2 都用最高抢占优先级，保证第一时间响应 */
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0x00;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;

    NVIC_InitStructure.NVIC_IRQChannel = KEY1_EXTI_IRQn;
    NVIC_Init(&NVIC_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = KEY2_EXTI_IRQn;
    NVIC_Init(&NVIC_InitStructure);
}

/**
 * @brief  单个按键的非阻塞状态机
 */
static void KEY_StateMachine(volatile uint8_t *edge,
                             volatile uint8_t *event,
                             uint8_t *state,
                             uint16_t *count,
                             GPIO_TypeDef *port,
                             uint16_t pin,
                             uint32_t line)
{
    uint8_t level = (uint8_t)GPIO_ReadInputDataBit(port, pin);

    switch (*state)
    {
        case 0:  /* 空闲：等 ISR 报上升沿 */
            if (*edge)
            {
                *edge = 0;
                *count = 0;
                *state = 1;
            }
            break;

        case 1:  /* 按下消抖：累计 8 次 Tick 后确认 */
            (*count)++;
            if (*count >= KEY_DEBOUNCE_TICKS)
            {
                if (level == KEY_PRESSED_LEVEL)
                {
                    *event = 1;      /* 确认一次有效按下 */
                    *state = 2;      /* 转去等松开，防止长按重复触发 */
                }
                else
                {
                    *state = 0;      /* 抖动/干扰，丢弃 */
                }
                /* 吃掉消抖期间抖动产生的多余边沿 */
                *edge = 0;
                EXTI_ClearITPendingBit(line);
            }
            break;

        case 2:  /* 等待松开：松开后回到空闲，可接收下一次按下 */
            if (level != KEY_PRESSED_LEVEL)
            {
                *edge = 0;
                EXTI_ClearITPendingBit(line);
                *state = 0;
            }
            break;

        default:
            *state = 0;
            break;
    }
}

/**
 * @brief  主循环每 ~1ms 调用一次
 */
void KEY_Check(void)
{
    KEY_StateMachine(&s_k1_edge, &s_k1_event, &k1_state, &k1_count,
                     KEY1_GPIO_PORT, KEY1_GPIO_PIN, KEY1_EXTI_LINE);

    KEY_StateMachine(&s_k2_edge, &s_k2_event, &k2_state, &k2_count,
                     KEY2_GPIO_PORT, KEY2_GPIO_PIN, KEY2_EXTI_LINE);
}

/** 读取并清除 K1 事件 */
uint8_t KEY1_PressedFlag(void)
{
    uint8_t e = s_k1_event;
    if (e) { s_k1_event = 0; }
    return e;
}

/** 读取并清除 K2 事件 */
uint8_t KEY2_PressedFlag(void)
{
    uint8_t e = s_k2_event;
    if (e) { s_k2_event = 0; }
    return e;
}

/**
 * @brief  K1 中断服务程序：PA0 -> EXTI0
 * @note   只做两件事，越短越好，保证灵敏
 */
void EXTI0_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY1_EXTI_LINE) != RESET)
    {
        s_k1_edge = 1;
        EXTI_ClearITPendingBit(KEY1_EXTI_LINE);
    }
}

/**
 * @brief  K2 中断服务程序：PC13 -> EXTI13（与 EXTI10~15 共用）
 */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_GetITStatus(KEY2_EXTI_LINE) != RESET)
    {
        s_k2_edge = 1;
        EXTI_ClearITPendingBit(KEY2_EXTI_LINE);
    }
}
