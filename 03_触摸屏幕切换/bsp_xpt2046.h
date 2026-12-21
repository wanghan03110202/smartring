/* ============================================================
 * bsp_xpt2046.h —— 野火"指南者"电阻触摸屏 XPT2046 驱动（软件模拟 SPI）
 *
 * 依据：《野火_指南者原理图_2020-05-06.pdf》+ 野火官方触摸画板例程
 * 引脚（对应原理图中 WF3.2LCD 触摸接口 JP8）：
 *   CS#    = PD13
 *   DCLK   = PE0
 *   DIN(MOSI) = PE2
 *   DOUT(MISO)= PE3
 *   PENIRQ   = PE4   （低电平表示被触摸）
 *
 * 说明：XPT2046 采用软件模拟 SPI，PENIRQ 轮询检测（不使用中断）。
 *       ADC 原始值经 6 系数线性变换得到屏幕像素坐标。
 * ============================================================ */
#ifndef __BSP_XPT2046_H
#define __BSP_XPT2046_H

#include "stm32f10x.h"

typedef struct
{
    int16_t x;      /* 屏幕像素 X（校准后），负值表示无触摸 */
    int16_t y;      /* 屏幕像素 Y（校准后） */
    int16_t adc_x;  /* 原始 ADC X（12bit）*/
    int16_t adc_y;  /* 原始 ADC Y（12bit）*/
} XPT2046_Coord;

void XPT2046_Init(void);
uint8_t XPT2046_IsPressed(void);              /* PENIRQ 电平：1=按下 0=松开 */
uint8_t XPT2046_ReadXY(XPT2046_Coord *pt);    /* 读取并转换坐标：1=成功 */
void XPT2046_SetMode(uint8_t mode);           /* 设置扫描模式(0-7)，用于校准系数 */

#endif /* __BSP_XPT2046_H */
