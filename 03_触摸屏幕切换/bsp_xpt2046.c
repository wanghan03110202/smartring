/* ============================================================
 * bsp_xpt2046.c —— 野火"指南者"电阻触摸屏 XPT2046 驱动
 * 采用软件模拟 SPI；PENIRQ 轮询；多次采样中值滤波；6 系数校准。
 * 坐标转换公式：
 *   x = dX_X*adc_x + dX_Y*adc_y + dX
 *   y = dY_X*adc_x + dY_Y*adc_y + dY
 * ============================================================ */
#include "bsp_xpt2046.h"

/*---------- 引脚宏 ---------- */
#define XPT2046_SPI_CLK        RCC_APB2Periph_GPIOE | RCC_APB2Periph_GPIOD

#define XPT2046_CS_PORT        GPIOD
#define XPT2046_CS_PIN         GPIO_Pin_13
#define XPT2046_CLK_PORT       GPIOE
#define XPT2046_CLK_PIN        GPIO_Pin_0
#define XPT2046_MOSI_PORT      GPIOE
#define XPT2046_MOSI_PIN       GPIO_Pin_2
#define XPT2046_MISO_PORT      GPIOE
#define XPT2046_MISO_PIN       GPIO_Pin_3
#define XPT2046_PEN_PORT       GPIOE
#define XPT2046_PEN_PIN        GPIO_Pin_4

#define XPT2046_CS_ENABLE()    GPIO_ResetBits(XPT2046_CS_PORT, XPT2046_CS_PIN)
#define XPT2046_CS_DISABLE()   GPIO_SetBits(XPT2046_CS_PORT, XPT2046_CS_PIN)
#define XPT2046_CLK_HIGH()     GPIO_SetBits(XPT2046_CLK_PORT, XPT2046_CLK_PIN)
#define XPT2046_CLK_LOW()      GPIO_ResetBits(XPT2046_CLK_PORT, XPT2046_CLK_PIN)
#define XPT2046_MOSI_1()       GPIO_SetBits(XPT2046_MOSI_PORT, XPT2046_MOSI_PIN)
#define XPT2046_MOSI_0()       GPIO_ResetBits(XPT2046_MOSI_PORT, XPT2046_MOSI_PIN)
#define XPT2046_MISO()         GPIO_ReadInputDataBit(XPT2046_MISO_PORT, XPT2046_MISO_PIN)

/* PENIRQ 低电平 = 触摸按下 */
#define XPT2046_PEN_ACTIVE_LEVEL  0
#define XPT2046_PEN_READ()        GPIO_ReadInputDataBit(XPT2046_PEN_PORT, XPT2046_PEN_PIN)

/* 通道命令字：X+ 与 Y+ */
#define XPT2046_CHANNEL_X   0x90
#define XPT2046_CHANNEL_Y   0xD0

/* 触摸校准系数（野火官方默认，8 种扫描模式）
 * 本任务二 LCD 使用 MADCTL=0x68 → scan mode 3（横屏 320x240）。
 * 若触摸点有偏差，可在 XPT2046_SetMode() 切换模式，或按实际修改对应系数。 */
typedef struct
{
    float dX_X, dX_Y, dX;
    float dY_X, dY_Y, dY;
} XPT2046_TouchPara;

static const XPT2046_TouchPara s_touch_para[8] = {
    {-0.006464f, -0.073259f, 280.358032f,  0.074878f,  0.002052f,  -6.545977f}, /* 0 */
    { 0.086314f,  0.001891f, -12.836658f, -0.003722f, -0.065799f, 254.715714f}, /* 1 */
    { 0.002782f,  0.061522f, -11.595689f,  0.083393f,  0.005159f, -15.650089f}, /* 2 */
    { 0.089743f, -0.000289f, -20.612209f, -0.001374f,  0.064451f, -16.054003f}, /* 3: 横屏320x240 */
    { 0.000767f, -0.068258f, 250.891769f, -0.085559f, -0.000195f, 334.747650f}, /* 4 */
    {-0.084744f,  0.000047f, 323.163147f, -0.002109f, -0.066371f, 260.985809f}, /* 5 */
    {-0.001848f,  0.066984f, -12.807136f, -0.084858f, -0.000805f, 333.395386f}, /* 6 */
    {-0.085470f, -0.000876f, 334.023163f, -0.003390f,  0.064725f,  -6.211169f}  /* 7 */
};

static uint8_t s_mode = 3;   /* 默认 mode3：横屏 320x240 */

/*---------- 微秒延时：72MHz 下约 1us/次 ---------- */
static void XPT2046_DelayUS(uint32_t n)
{
    while (n--)
    {
        volatile uint8_t uc = 12;
        while (uc--) { }
    }
}

/*---------- 初始化 ---------- */
void XPT2046_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(XPT2046_SPI_CLK, ENABLE);

    /* CLK / MOSI / CS：推挽输出 */
    gpio.GPIO_Speed = GPIO_Speed_10MHz;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;

    gpio.GPIO_Pin = XPT2046_CLK_PIN;
    GPIO_Init(XPT2046_CLK_PORT, &gpio);
    gpio.GPIO_Pin = XPT2046_MOSI_PIN;
    GPIO_Init(XPT2046_MOSI_PORT, &gpio);
    gpio.GPIO_Pin = XPT2046_CS_PIN;
    GPIO_Init(XPT2046_CS_PORT, &gpio);

    /* MISO：上拉输入 */
    gpio.GPIO_Pin  = XPT2046_MISO_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(XPT2046_MISO_PORT, &gpio);

    /* PENIRQ：上拉输入（低=按下） */
    gpio.GPIO_Pin  = XPT2046_PEN_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(XPT2046_PEN_PORT, &gpio);

    XPT2046_CS_DISABLE();
}

void XPT2046_SetMode(uint8_t mode)
{
    if (mode < 8) s_mode = mode;
}

uint8_t XPT2046_IsPressed(void)
{
    return (XPT2046_PEN_READ() == XPT2046_PEN_ACTIVE_LEVEL) ? 1 : 0;
}

/*---------- 软件 SPI：写 8 位命令 ---------- */
static void XPT2046_WriteCMD(uint8_t cmd)
{
    uint8_t i;
    XPT2046_MOSI_0();
    XPT2046_CLK_LOW();
    for (i = 0; i < 8; i++)
    {
        if ((cmd >> (7 - i)) & 0x01) XPT2046_MOSI_1();
        else                         XPT2046_MOSI_0();
        XPT2046_DelayUS(2);
        XPT2046_CLK_HIGH();
        XPT2046_DelayUS(2);
        XPT2046_CLK_LOW();
    }
}

/*---------- 软件 SPI：读 12 位 ADC ---------- */
static uint16_t XPT2046_ReadCMD(void)
{
    uint8_t i;
    uint16_t buf = 0;
    XPT2046_MOSI_0();
    XPT2046_CLK_HIGH();
    for (i = 0; i < 12; i++)
    {
        XPT2046_CLK_LOW();
        if (XPT2046_MISO()) buf |= (uint16_t)(1U << (11 - i));
        XPT2046_CLK_HIGH();
    }
    return buf;
}

/*---------- 读单通道 ADC ---------- */
static uint16_t XPT2046_ReadAdc(uint8_t ch)
{
    uint16_t val;
    XPT2046_CS_ENABLE();
    XPT2046_WriteCMD(ch);
    XPT2046_DelayUS(2);
    val = XPT2046_ReadCMD();
    XPT2046_CS_DISABLE();
    return val;
}

/*---------- 多次采样（10 次去极值求平均） ---------- */
#define SAMPLE_N  10
static uint16_t XPT2046_Smooth(uint8_t ch)
{
    uint16_t buf[SAMPLE_N];
    uint16_t min, max;
    uint32_t sum = 0;
    uint8_t i, j;

    for (i = 0; i < SAMPLE_N; i++)
    {
        buf[i] = XPT2046_ReadAdc(ch);
        XPT2046_DelayUS(20);
    }
    min = max = buf[0];
    for (i = 0; i < SAMPLE_N; i++)
    {
        if (buf[i] < min) min = buf[i];
        if (buf[i] > max) max = buf[i];
        sum += buf[i];
    }
    /* 有按压时 ADC 不会为 0；全 0 视为无效 */
    if (sum == 0) return 0;
    return (uint16_t)((sum - min - max) / (SAMPLE_N - 2));
}

/*---------- 读取并转换坐标 ---------- */
uint8_t XPT2046_ReadXY(XPT2046_Coord *pt)
{
    int16_t adc_x, adc_y;
    float fx, fy;
    const XPT2046_TouchPara *p = &s_touch_para[s_mode];

    if (!XPT2046_IsPressed()) return 0;   /* 未按下 */

    adc_x = (int16_t)XPT2046_Smooth(XPT2046_CHANNEL_X);
    adc_y = (int16_t)XPT2046_Smooth(XPT2046_CHANNEL_Y);

    /* 松开或读到无效值 */
    if (adc_x <= 0 || adc_y <= 0 || !XPT2046_IsPressed())
    {
        pt->x = pt->y = -1;
        return 0;
    }

    fx = p->dX_X * adc_x + p->dX_Y * adc_y + p->dX;
    fy = p->dY_X * adc_x + p->dY_Y * adc_y + p->dY;

    pt->adc_x = adc_x;
    pt->adc_y = adc_y;
    pt->x = (fx < 0) ? 0 : (fx > 319 ? 319 : (int16_t)fx);
    pt->y = (fy < 0) ? 0 : (fy > 239 ? 239 : (int16_t)fy);
    return 1;
}
