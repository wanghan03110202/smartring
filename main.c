/**
 ******************************************************************************
 * @file    main.c
 * @brief   蜂鸣器演示：g_beep_enable = 1 时循环播放“短短长”，= 0 时静音
 *
 * 硬件：野火“指南者”STM32F103VET6，板载蜂鸣器接 PA8（高电平响）
 * 编译：直接用 Keil MDK5 打开工程 Project/RVMDK（uv4）/iSO-STM32.uvprojx，Rebuild
 ******************************************************************************
 */

#include "stm32f10x.h"
#include "bsp_beep.h"
#include "bsp_delay.h"

/* 节奏参数，单位 ms，可按听觉效果微调 */
#define BEEP_SHORT_MS       120    /* 短音 */
#define BEEP_GAP_MS         120    /* 音与音之间的停顿 */
#define BEEP_LONG_MS        500    /* 长音 */
#define BEEP_ROUND_GAP_MS   1000   /* 一轮结束后的停顿 */

/**
 * 蜂鸣器总开关：
 *   1 = 响（循环播放“滴 停 滴 停 滴——”）
 *   0 = 静音（PA8 持续输出低电平）
 * 直接改这里的初值，或在调试时把该变量改成 0/1 即可控制。
 */
volatile uint8_t g_beep_enable = 1;

/**
 * @brief  延时 ms 毫秒；期间若 g_beep_enable 变为 0 则立即退出
 */
static void BEEP_Wait(uint16_t ms)
{
    while ((ms-- > 0) && g_beep_enable)
    {
        Delay_ms(1);
    }
}

/**
 * @brief  响 ms 毫秒后自动关闭；中途关闭开关也会立即静音
 */
static void BEEP_Tone(uint16_t ms)
{
    if (!g_beep_enable)
        return;

    BEEP_On();                 /* PA8 = 1，蜂鸣器响 */
    BEEP_Wait(ms);
    BEEP_Off();                /* PA8 = 0，蜂鸣器静音 */
}

/**
 * @brief  播放一次“两短一长”：短 - 停 - 短 - 停 - 长
 */
static void BEEP_TwoShortOneLong(void)
{
    BEEP_Tone(BEEP_SHORT_MS);  /* 第 1 声：短 */
    BEEP_Wait(BEEP_GAP_MS);

    BEEP_Tone(BEEP_SHORT_MS);  /* 第 2 声：短 */
    BEEP_Wait(BEEP_GAP_MS);

    BEEP_Tone(BEEP_LONG_MS);   /* 第 3 声：长 */
}

/**
 * @brief  主函数
 */
int main(void)
{
    BEEP_Init();               /* PA8 推挽输出，默认静音 */
    Delay_Init();              /* SysTick 延时初始化 */

    while (1)
    {
        if (g_beep_enable)
        {
            BEEP_TwoShortOneLong();       /* 1：响，“短短长” */
            BEEP_Wait(BEEP_ROUND_GAP_MS); /* 一轮结束停顿，便于分辨 */
        }
        else
        {
            BEEP_Off();                   /* 0：静音 */
            Delay_ms(10);                 /* 短暂等待，避免空转 */
        }
    }
}
