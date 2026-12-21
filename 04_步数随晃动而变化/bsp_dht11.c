/* ============================================================
 * bsp_dht11.c —— 野火"指南者" DHT11 温湿度驱动（PE6，裸机查询）
 * 时序：主机拉低>=18ms -> 拉高20-40us -> DHT 回 80us低 + 80us高 ->
 *       40bit 数据（每 bit 50us 低 + 高电平长短表示 0/1）
 *
 * 延时统一使用 SysTick 精确延时（bsp_delay.c），不受优化影响。
 * 调用前必须先 Delay_Init()。
 * ============================================================ */
#include "bsp_dht11.h"
#include "bsp_delay.h"

#define DHT_PORT     GPIOE
#define DHT_CLK      RCC_APB2Periph_GPIOE
#define DHT_PIN      GPIO_Pin_6

#define DHT_H()      GPIO_SetBits(DHT_PORT, DHT_PIN)
#define DHT_L()      GPIO_ResetBits(DHT_PORT, DHT_PIN)
#define DHT_READ()   GPIO_ReadInputDataBit(DHT_PORT, DHT_PIN)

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
    Delay_ms(1000);   /* 上电后延时 1s 让传感器稳定 */
}

/* 返回 0=成功 1=失败
 * data->err 记录失败阶段，便于诊断：
 *   1=无响应低  2=无响应高  3=无数据起始  4=数据位超时  5=校验错 */
uint8_t DHT11_Read(DHT11_Data *data)
{
    uint8_t bits[5] = {0};
    uint8_t i, j;
    uint16_t t;

    /*--- 起始信号：拉低 >=18ms --- */
    DHT11_Mode_Output();
    DHT_L();
    Delay_us(18000);          /* 精确 18ms（关键） */
    DHT_H();
    Delay_us(30);             /* 拉高 20~40us */
    DHT11_Mode_Input();

    /*--- 等待 DHT 响应低电平 ~80us --- */
    t = 0;
    while (DHT_READ() && (t++ < 200)) Delay_us(1);
    if (t >= 200) { data->err = 1; return 1; }

    /*--- 等待响应高电平 ~80us --- */
    t = 0;
    while (!DHT_READ() && (t++ < 200)) Delay_us(1);
    if (t >= 200) { data->err = 2; return 1; }

    /*--- 等待数据位起始低电平 --- */
    t = 0;
    while (DHT_READ() && (t++ < 200)) Delay_us(1);
    if (t >= 200) { data->err = 3; return 1; }

    /*--- 读取 5 字节（40bit） --- */
    for (i = 0; i < 5; i++)
    {
        for (j = 0; j < 8; j++)
        {
            /* 每 bit 前导低电平 ~50us */
            t = 0;
            while (!DHT_READ() && (t++ < 200)) Delay_us(1);
            if (t >= 200) { data->err = 4; return 1; }

            /* 延时 40us 后采样：高电平维持 >28us 为 1，否则 0 */
            Delay_us(40);
            bits[i] <<= 1;
            if (DHT_READ()) bits[i] |= 1;

            /* 等待本 bit 剩余高电平结束 */
            t = 0;
            while (DHT_READ() && (t++ < 200)) Delay_us(1);
            if (t >= 200) { data->err = 4; return 1; }
        }
    }

    /*--- 校验和 --- */
    if ((uint8_t)(bits[0] + bits[1] + bits[2] + bits[3]) != bits[4])
    {
        data->err = 5;
        return 1;
    }

    data->humi_int = bits[0];
    data->humi_dec = bits[1];
    data->temp_int = bits[2];
    data->temp_dec = bits[3];
    data->err = 0;
    return 0;
}
