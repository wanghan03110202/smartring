/**
 ******************************************************************************
 * @file    bsp_usart.h
 * @brief   USART1 串口驱动头文件（中断接收 + 原样回显）
 *
 * 硬件：STM32F103ZE，USART1  TX = PA9, RX = PA10
 *       115200-8-N-1；USB 转串口模块 TX/RX 与 PA10/PA9 交叉相接并共地
 ******************************************************************************
 */

#ifndef __BSP_USART_H
#define __BSP_USART_H

#include "stm32f10x.h"

/* 串口参数，改波特率只需改这一处 */
#define USART1_BAUDRATE        115200

/* 函数接口 */
void USART1_Config(void);     /* 初始化 PA9/PA10、USART1、接收中断 */

#endif /* __BSP_USART_H */
