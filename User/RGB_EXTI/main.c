/**
 * @file    main.c
 * @brief   RGB 三色灯两两组合 -> 白色；K1 控制灯亮/灭；K2 控制蜂鸣器响/停
 *
 * 功能：
 *   K1 按一下：LED 点亮，并按以下顺序循环（每色约 1 秒）：
 *       红 -> 绿 -> 蓝 -> 红绿 -> 红蓝 -> 绿蓝 -> 红绿蓝(白) -> 红 ...
 *       注：“两两结合”严格按红绿/红蓝/绿蓝命名，不写成黄/品红/青。
 *   K1 再按一下：LED 全灭（再按又从红色开始）。
 *   K2 按一下：蜂鸣器响；再按一下：不响（状态保持）。
 *
 * 关键改进（相对旧的轮询/死等版本）：
 *   - K1/K2 使用 EXTI0 / EXTI13 外部中断，中断里只置标志，立即返回；
 *   - 消抖用主循环状态机（非阻塞），最快的按键响应约 9ms，_main loop 不再被卡住；
 *   - 全程【不使用任何定时器】：不用 SysTick，也不用 TIM2~TIM5。
 *
 * 硬件：野火“指南者”STM32F103VET6
 *   RGB LED：R=PB5，G=PB0，B=PB1，共阳极低电平点亮
 *   按  键：K1=PA0，K2=PC13，按下为高电平
 *   蜂鸣器：PA8，高电平响
 */
#include "stm32f10x.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_key.h"
#include "bsp_delay.h"

/* 每种颜色保持时间（ms） */
#define COLOR_HOLD_MS    1000
/* 主循环节拍（ms），同时作为按键消抖 Tick */
#define LOOP_TICK_MS     1

/* 颜色步骤：红、绿、蓝、红绿、红蓝、绿蓝、红绿蓝(白) */
typedef enum
{
    STEP_RED = 0,
    STEP_GREEN,
    STEP_BLUE,
    STEP_RG,
    STEP_RB,
    STEP_GB,
    STEP_WHITE,
    STEP_COUNT
} ColorStep_TypeDef;

/**
 * @brief  显示一步颜色
 */
static void LED_ShowColor(uint8_t step)
{
    switch (step)
    {
        case STEP_RED:    LED_COLOR_RED();   break;
        case STEP_GREEN:  LED_COLOR_GREEN(); break;
        case STEP_BLUE:   LED_COLOR_BLUE();  break;
        case STEP_RG:     LED_COLOR_RG();    break;  /* 红 + 绿 */
        case STEP_RB:     LED_COLOR_RB();    break;  /* 红 + 蓝 */
        case STEP_GB:     LED_COLOR_GB();    break;  /* 绿 + 蓝 */
        case STEP_WHITE:  LED_COLOR_WHITE(); break;  /* 红 + 绿 + 蓝 = 白 */
        default:          LED_ALL_OFF();     break;
    }
}

/**
 * @brief  程序入口
 */
int main(void)
{
    uint8_t  led_enable  = 0;         /* 0=灯灭，1=灯亮 */
    uint8_t  beep_enable = 0;         /* 0=不响，1=响 */
    uint8_t  color_step  = STEP_RED;
    uint16_t hold_ms     = 0;

    /* 设置 NVIC 优先级分组（misc.c 提供） */
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    LED_GPIO_Config();                /* PB5/PB0/PB1 推挽输出，全灭 */
    BEEP_GPIO_Config();               /* PA8 推挽输出，静音 */
    KEY_GPIO_Config();                /* PA0->EXTI0, PC13->EXTI13，上升沿中断 */

    LED_ALL_OFF();
    BEEP_OFF();

    while (1)
    {
        /* 每轮必须先跑一次按键状态机，保证中断边沿被及时处理 */
        KEY_Check();

        /* ---- K1：切换 LED 亮/灭（中断触发，非阻塞消抖） ---- */
        if (KEY1_PressedFlag())
        {
            led_enable = (uint8_t)!led_enable;

            if (led_enable)
            {
                color_step = STEP_RED;  /* 每次点亮都从红色开始 */
                hold_ms = 0;
            }
            else
            {
                LED_ALL_OFF();
                hold_ms = 0;
            }
        }

        /* ---- K2：切换蜂鸣器响/不响 ---- */
        if (KEY2_PressedFlag())
        {
            beep_enable = (uint8_t)!beep_enable;

            if (beep_enable)
                BEEP_ON();            /* PA8 = 1，响 */
            else
                BEEP_OFF();           /* PA8 = 0，不响 */
        }

        /* ---- LED 亮时循环播放颜色；灭时保持全关 ---- */
        if (led_enable)
        {
            LED_ShowColor(color_step);

            hold_ms += LOOP_TICK_MS;
            if (hold_ms >= COLOR_HOLD_MS)
            {
                hold_ms = 0;
                color_step++;
                if (color_step >= STEP_COUNT)
                    color_step = STEP_RED;   /* 白之后回到红，继续循环 */
            }
        }

        /* 纯软件节拍：不使用 SysTick / TIM */
        Delay_ms(LOOP_TICK_MS);
    }
}
