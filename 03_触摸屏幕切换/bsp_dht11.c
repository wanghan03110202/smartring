/* ============================================================
 * bsp_dht11.c —— 野火"指南者" DHT11 温湿度驱动（PE6，裸机查询）
 * 时序：主机拉低>=18ms -> 拉高20-40us -> DHT 回 80us低 + 80us高 ->
 *       40bit 数据（每 bit 50us 低 + 高电平长短表示 0/1）
 * ============================================================ */
#include "bsp_dht11.h"

#define DHT_PORT     GPIOE
#define DHT_CLK      RCC_APB2Periph_GPIOE
#define DHT_PIN      GPIO_Pin_6

#define DHT_H()      GPIO_SetBits(DHT_PORT, DHT_PIN)
#define DHT_L()      GPIO_ResetBits(DHT_PORT, DHT_PIN)
#define DHT_READ()   GPIO_ReadInputDataBit(DHT_PORT, DHT_PIN)

/* 72MHz 下粗略 us 延时 */
static void DHT11_Delay_us(uint32_t us)
{
    while (us--)
    {
        volatile uint8_t i = 9;
        while (i--) { }
    }
}

static void DHT11_Mode_Output(void)
{
    GPIO_InitTypeDef gpio;
    gpio.GPIO_Pin   = DHT_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(DHT_PORT, &gpio);
}

static void DHT11_Mode_Input(void)
{
    GPIO_InitTypeDef gpio;
    gpio.GPIO_Pin  = DHT_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;   /* DHT11 开漏，内部上拉 */
    GPIO_Init(DHT_PORT, &gpio);
}

void DHT11_Init(void)
{
    RCC_APB2PeriphClockCmd(DHT_CLK, ENABLE);
    DHT11_Mode_Output();
    DHT_H();
}

uint8_t DHT11_Read(DHT11_Data *data)
{
    uint8_t bits[5] = {0};
    uint8_t i, j;
    uint16_t t;

    /* 起始信号 */
    DHT11_Mode_Output();
    DHT_L();
    DHT11_Delay_us(18000);   /* >=18ms */
    DHT_H();
    DHT11_Delay_us(30);
    DHT11_Mode_Input();

    /* 等待 DHT 响应低电平 80us */
    t = 0; while (DHT_READ() && (t++ < 200)) DHT11_Delay_us(1);
    if (t >= 200) return 1;
    /* 等待响应高电平 80us */
    t = 0; while (!DHT_READ() && (t++ < 200)) DHT11_Delay_us(1);
    if (t >= 200) return 1;
    /* 等待数据位起始低电平 */
    t = 0; while (DHT_READ() && (t++ < 200)) DHT11_Delay_us(1);
    if (t >= 200) return 1;

    /* 读取 5 字节 */
    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 8; j++)
        {
            t = 0; while (!DHT_READ() && (t++ < 200)) DHT11_Delay_us(1);
            if (t >= 200) return 1;
            DHT11_Delay_us(40);   /* 40us 后采样：>28us 为 1，否则 0 */
            bits[i] <<= 1;
            if (DHT_READ()) bits[i] |= 1;
            t = 0; while (DHT_READ() && (t++ < 200)) DHT11_Delay_us(1);
            if (t >= 200) return 1;
        }
    }

    /* 校验和 */
    if ((uint8_t)(bits[0] + bits[1] + bits[2] + bits[3]) != bits[4]) return 1;

    data->humi_int = bits[0];
    data->humi_dec = bits[1];
    data->temp_int = bits[2];
    data->temp_dec = bits[3];
    return 0;
}
