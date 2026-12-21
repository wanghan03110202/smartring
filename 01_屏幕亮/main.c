/* ============================================================
 * main.c —— 野火"指南者" ILI9341 屏幕点亮演示（独立工程 / 裸机）
 *
 * 这是一个全新的独立文件，不依赖原工程的 FreeRTOS 或任何旧任务代码。
 * 用配套的 LCD_Light_Demo.uvprojx 工程直接编译、下载即可。
 *
 * 现象：
 *   1. 上电先显示 8 色色条（检测屏幕是否点亮、是否缺色）
 *   2. 之后每 1.5 秒切换一种整屏纯色，循环往复
 *
 * 硬件：野火指南者 STM32F103VET6/ZE，ILI9341 液晶（FSMC 16 位并口）
 *       详细引脚见 bsp_ili9341_lcd.h
 * ============================================================ */
#include "stm32f10x.h"
#include "bsp_ili9341_lcd.h"

/*---------- 不占用 SysTick 的毫秒延时（裸机轮询，避免依赖任何库）---------- */
static void Delay_ms(uint32_t ms)
{
    uint32_t i;
    while (ms--)
    {
        for (i = 0; i < 9000U; i++)
        {
            __NOP();
        }
    }
}

/*---------- 演示轮播颜色 ---------- */
static const uint16_t demo_color[] = {
    LCD_COLOR_BLACK,
    LCD_COLOR_RED,
    LCD_COLOR_GREEN,
    LCD_COLOR_BLUE,
    LCD_COLOR_CYAN,
    LCD_COLOR_MAGENTA,
    LCD_COLOR_YELLOW,
    LCD_COLOR_WHITE
};
#define DEMO_COLOR_COUNT  ((uint16_t)(sizeof(demo_color) / sizeof(demo_color[0])))

int main(void)
{
    uint16_t idx = 0;

    /* 初始化 ILI9341（FSMC + 复位 + 寄存器序列 + 开背光） */
    ILI9341_Init();

    /* 先显示 8 色色条，确认屏幕点亮、无缺色 */
    ILI9341_DisplayColorBar();
    Delay_ms(1500);

    /* 之后循环切换整屏纯色 */
    for (;;)
    {
        ILI9341_FillColor(demo_color[idx]);
        idx++;
        if (idx >= DEMO_COLOR_COUNT)
        {
            idx = 0;
            ILI9341_DisplayColorBar();   /* 每轮回到色条 */
        }
        Delay_ms(1500);
    }
}
