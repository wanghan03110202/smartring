/* ============================================================
 * bsp_dht11.h —— 野火"指南者" DHT11 温湿度传感器驱动（裸机）
 *
 * 依据：《野火_指南者原理图_2020-05-06.pdf》DHT11/DS18B20 接口
 * 数据脚：PE6（单总线，开漏，需内部上拉）
 * 说明：野火指南者默认未焊接 DHT11，需用户在 J 接口外接传感器。
 * ============================================================ */
#ifndef __BSP_DHT11_H
#define __BSP_DHT11_H

#include "stm32f10x.h"

typedef struct
{
    uint8_t humi_int;    /* 湿度整数 */
    uint8_t humi_dec;    /* 湿度小数 */
    uint8_t temp_int;    /* 温度整数 */
    uint8_t temp_dec;    /* 温度小数 */
    uint8_t err;         /* 失败阶段诊断：1无响应低 2无响应高 3无数据起始 4位超时 5校验错 */
} DHT11_Data;

void DHT11_Init(void);
uint8_t DHT11_Read(DHT11_Data *data);   /* 0=成功 1=失败 */

#endif /* __BSP_DHT11_H */
