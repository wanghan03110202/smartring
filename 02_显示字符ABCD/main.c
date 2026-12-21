/* ============================================================
 * main.c —— 野火"指南者" ILI9341 屏幕显示 "ABCD"（独立工程 / 裸机）
 *
 * 这是一个全新的独立文件，不依赖原工程的 FreeRTOS 或任何旧任务代码。
 * 用配套的 LCD_Light_Demo.uvprojx 工程直接编译、下载即可。
 *
 * 现象（含诊断信号）：
 *   1. 上电先显示 1.5 秒纯红色 —— 用于确认背光/FSMC/初始化是否正常
 *   2. 之后显示蓝底大号 "ABCD"，字母颜色每 1.5 秒轮播一次
 *   若只能看到红色看不到 ABCD，说明底层显示正常、字符绘制有问题；
 *   若红色都看不到，说明初始化/FSMC 仍有问题。
 *
 * 硬件：野火指南者 STM32F103VET6/ZE，ILI9341 液晶（FSMC 16 位并口）
 *       详细引脚见 bsp_ili9341_lcd.h
 * ============================================================ */
#include "stm32f10x.h"
#include "bsp_ili9341_lcd.h"

/*---------- 不占用 SysTick 的毫秒延时（裸机轮询）---------- */
static void Delay_ms(uint32_t ms)
{
    volatile uint32_t i;
    while (ms--)
    {
        for (i = 0; i < 30000U; i++)
        {
            __NOP();
        }
    }
}

/* 轮播的字母颜色（RGB565） */
static const uint16_t letter_color[] = {
    LCD_COLOR_WHITE,
    LCD_COLOR_YELLOW,
    LCD_COLOR_CYAN,
    LCD_COLOR_GREEN,
    LCD_COLOR_MAGENTA
};
#define COLOR_COUNT  ((uint16_t)(sizeof(letter_color) / sizeof(letter_color[0])))

int main(void)
{
    uint16_t idx = 0;

    /* 初始化 ILI9341（FSMC + 复位 + 寄存器序列 + 开背光） */
    ILI9341_Init();

    /* 诊断信号：全屏红色 1.5 秒。能看到红色即证明底层显示链路正常 */
    ILI9341_FillColor(LCD_COLOR_RED);
    Delay_ms(1500);

    for (;;)
    {
        /* 蓝色背景 */
        ILI9341_FillColor(LCD_COLOR_BLUE);

        /* 横屏 320x240，"ABCD" 每个字母 5*scale 宽、间隔 1*scale
         * 4 字符总宽 = 4 * 6 * scale；scale=12 时约 288px，居中显示 */
        ILI9341_DrawString(16, 78, "ABCD",
                           letter_color[idx], LCD_COLOR_BLUE, 12);

        idx++;
        if (idx >= COLOR_COUNT)
        {
            idx = 0;
        }
        Delay_ms(1500);
    }
}
