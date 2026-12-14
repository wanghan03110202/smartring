/**
 ******************************************************************************
 * @file    rgb_key2beep.c
 * @brief   K1 控制 RGB LED 亮/灭，K2 控制蜂鸣器响/不响
 *
 * 本文件不是 main.c，但包含程序入口 main()，Keil 工程中已把本文件加入 USER 组，
 * 原来的 main.c 已从工程中移除（文件仍保留在磁盘上，供其他任务使用）。
 *
 * 硬件（野火“指南者”STM32F103VET6，依据原理图）：
 *   RGB LED：共阳极接 3V3，低电平点亮
 *             R = PB5 (R26 470R)，G = PB0 (R24 330R)，B = PB1 (R44 100R)
 *   按  键：K1 = PA0，K2 = PC13，按下为高电平（外部 4.7K 下拉）
 *   蜂鸣器：PA8 经跳帽 J16、R19(1K) 驱动 Q4(S8050,NPN)，高电平响
 *
 * 功能：
 *   K1 按一下：LED 点亮，依次循环显示
 *              红 -> 绿 -> 蓝 -> 红绿 -> 红蓝 -> 绿蓝 -> 红绿蓝(白) -> ...
 *              （“两两结合”按红绿/红蓝/绿蓝命名，不写成黄/品红/青）
 *   K1 再按一下：LED 全部熄灭
 *   K2 按一下：蜂鸣器响；再按一下：蜂鸣器不响（状态保持）
 *
 * 重要：全程不使用任何定时器（不用 SysTick，也不用 TIM2~TIM5）；
 *       K1/K2 已改为外部中断（EXTI0 / EXTI13）触发，按下即刻响应；
 *       消抖和颜色节奏仍由纯软件空循环延时实现。
 ******************************************************************************
 */

#include "stm32f10x.h"
#include "bsp_led.h"
#include "bsp_beep.h"
#include "bsp_key2.h"
#include "bsp_delaykey2_sw.h"

/* 每种颜色保持的大致时间 */
#define COLOR_HOLD_MS     1000
/* 主循环软件节拍：只影响颜色计时精度，按键已由中断即时响应 */
#define LOOP_TICK_MS      10

/* 颜色步骤：红、绿、蓝、红绿、红蓝、绿蓝、白 */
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
        case STEP_RED:    LED_COLOR_RED();   break;  /* 红：R */
        case STEP_GREEN:  LED_COLOR_GREEN(); break;  /* 绿：G */
        case STEP_BLUE:   LED_COLOR_BLUE();  break;  /* 蓝：B */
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
    uint8_t led_enable = 0;      /* 0=灭，1=亮 */
    uint8_t beep_enable = 0;     /* 0=不响，1=响 */
    uint8_t color_step = STEP_RED;
    uint16_t hold_ms = 0;

    LED_GPIO_Config();           /* PB5/PB0/PB1 推挽输出，默认全灭 */
    BEEP_GPIO_Config();          /* PA8 推挽输出，默认静音 */
    KEY_GPIO_Config();           /* PA0/PC13 下拉输入 */

    LED_ALL_OFF();
    BEEP_OFF();

    while (1)
    {
        /* ---- K1：外部中断标志，切换 LED 亮/灭 ---- */
        if (KEY1_PressedFlag())
        {
            KEY1_ClearFlag();             /* 先清标志，避免重复响应 */
            led_enable = !led_enable;

            if (led_enable)
            {
                color_step = STEP_RED;   /* 每次点亮都从红色开始 */
                hold_ms = 0;
            }
            else
            {
                LED_ALL_OFF();           /* 熄灭时三路都关 */
                hold_ms = 0;
            }
        }

        /* ---- K2：外部中断标志，切换蜂鸣器响/不响 ---- */
        if (KEY2_PressedFlag())
        {
            KEY2_ClearFlag();             /* 先清标志 */
            beep_enable = !beep_enable;

            if (beep_enable)
                BEEP_ON();               /* PA8 = 1，响 */
            else
                BEEP_OFF();              /* PA8 = 0，不响 */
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
                    color_step = STEP_RED;
            }
        }

        /* 纯软件节拍：不使用 SysTick / TIM */
        SW_Delay_ms(LOOP_TICK_MS);
    }
}
