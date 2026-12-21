/* ============================================================
 * bsp_ili9341_lcd.h —— 野火"指南者" ILI9341 液晶驱动（标准库 / FSMC）
 *
 * 依据：《野火_指南者原理图_2020-05-06.pdf》"液晶接口(WF3.2LCD)"部分
 *   MCU : STM32F103VET6 / ZE（FSMC Bank1 NOR/SRAM1, NE1）
 *   数据: FSMC_D0..D15 -> PD14,PD15,PD0,PD1, PE7..PE15, PD8,PD9,PD10
 *   RS  : FSMC_A16     -> PD11   (A16=0 写命令, A16=1 写数据)
 *   CS  : FSMC_NE1     -> PD7
 *   RD  : FSMC_NOE     -> PD4
 *   WR  : FSMC_NWE     -> PD5
 *   RST :              -> PE1
 *   BLK :              -> PD12   (高电平点亮，经三极管驱动)
 *
 * 说明：FSMC 16 位模式下 FSMC_A16 对应 HADDR[17]，故：
 *   命令地址 = 0x60000000 (A16=0)
 *   数据地址 = 0x60020000 (A16=1)
 * ============================================================ */
#ifndef __BSP_ILI9341_LCD_H
#define __BSP_ILI9341_LCD_H

#include "stm32f10x.h"

/*---------- 屏幕参数（MADCTL=0x48 横屏）---------- */
#define ILI9341_WIDTH            320
#define ILI9341_HEIGHT           240

/*---------- RGB565 常用颜色 ---------- */
#define LCD_COLOR_WHITE          0xFFFF
#define LCD_COLOR_BLACK          0x0000
#define LCD_COLOR_BLUE           0x001F
#define LCD_COLOR_RED            0xF800
#define LCD_COLOR_GREEN          0x07E0
#define LCD_COLOR_CYAN           0x07FF
#define LCD_COLOR_MAGENTA        0xF81F
#define LCD_COLOR_YELLOW         0xFFE0
#define LCD_COLOR_ORANGE         0xFC00
#define LCD_COLOR_GRAY           0x8410

/* 由 8 位 RGB 组合 RGB565 */
#define LCD_RGB565(r, g, b)      (((uint16_t)(r) >> 3) << 11 | \
                                  ((uint16_t)(g) >> 2) << 5  | \
                                  ((uint16_t)(b) >> 3))

/*---------- 对外接口 ---------- */
void ILI9341_Init(void);                 /* FSMC + ILI9341 全初始化，开背光，显示测试色条 */
void ILI9341_FillColor(uint16_t color);  /* 全屏填充单色 */
void ILI9341_DisplayColorBar(void);      /* 8 色色条：直观判断屏幕是否点亮/缺色 */
void ILI9341_FillRect(uint16_t x, uint16_t y,
                      uint16_t w, uint16_t h, uint16_t color);  /* 矩形填充 */
void ILI9341_SetBacklight(uint8_t on);   /* 背光开关：1=亮 0=灭 */

/*---------- 字符显示（内置 5x7 点阵，scale 为放大倍数，1~20）---------- */
void ILI9341_DrawChar(uint16_t x, uint16_t y, uint8_t ch,
                      uint16_t fg, uint16_t bg, uint8_t scale);
void ILI9341_DrawString(uint16_t x, uint16_t y, const char *str,
                        uint16_t fg, uint16_t bg, uint8_t scale);
void ILI9341_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                      uint16_t color);  /* 空心矩形边框 */

#endif /* __BSP_ILI9341_LCD_H */
