/* ============================================================
 * bsp_mpu6050.c —— MPU6050 驱动（软件模拟 IIC，SCL=PB6 SDA=PB7）
 *
 * 模拟 IIC 实现说明：
 *   SCL 推挽输出；SDA 在输出/输入(上拉)之间动态切换以读应答。
 *   器件地址 0x68（AD0 接地），写 0xD0 / 读 0xD1。
 * ============================================================ */
#include "bsp_mpu6050.h"
#include "bsp_delay.h"

/*---------------- IIC 引脚定义 ----------------*/
#define IIC_SCL_PORT     GPIOB
#define IIC_SCL_CLK      RCC_APB2Periph_GPIOB
#define IIC_SCL_PIN      GPIO_Pin_6

#define IIC_SDA_PORT     GPIOB
#define IIC_SDA_CLK      RCC_APB2Periph_GPIOB
#define IIC_SDA_PIN      GPIO_Pin_7

#define SCL_HIGH()       GPIO_SetBits(IIC_SCL_PORT, IIC_SCL_PIN)
#define SCL_LOW()        GPIO_ResetBits(IIC_SCL_PORT, IIC_SCL_PIN)
#define SDA_HIGH()       GPIO_SetBits(IIC_SDA_PORT, IIC_SDA_PIN)
#define SDA_LOW()        GPIO_ResetBits(IIC_SDA_PORT, IIC_SDA_PIN)
#define SDA_READ()       GPIO_ReadInputDataBit(IIC_SDA_PORT, IIC_SDA_PIN)

/*---------------- MPU6050 寄存器 ----------------*/
#define MPU6050_ADDR             0x68U
#define MPU6050_WHO_AM_I         0x75U
#define MPU6050_PWR_MGMT_1       0x6BU
#define MPU6050_SMPLRT_DIV       0x19U
#define MPU6050_CONFIG           0x1AU
#define MPU6050_ACCEL_CONFIG     0x1CU
#define MPU6050_ACCEL_XOUT_H     0x3BU

static uint8_t s_accel_fs = MPU6050_ACCEL_FS_2G;   /* 当前加速度量程 */

/*---------------- 短延时（SysTick 精确延时，72MHz）---------------- */
static void IIC_Delay_us(uint32_t us)
{
    Delay_us(us);
}

/*---------------- SDA 方向切换 ---------------- */
static void SDA_Output(void)
{
    GPIO_InitTypeDef gpio;
    gpio.GPIO_Pin   = IIC_SDA_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(IIC_SDA_PORT, &gpio);
}

static void SDA_Input(void)
{
    GPIO_InitTypeDef gpio;
    gpio.GPIO_Pin  = IIC_SDA_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;      /* 内部上拉，读 SDA/ACK */
    GPIO_Init(IIC_SDA_PORT, &gpio);
}

/*---------------- IIC 起始 / 停止 ---------------- */
static void IIC_Start(void)
{
    SDA_Output();
    SDA_HIGH();
    SCL_HIGH();
    IIC_Delay_us(4);
    SDA_LOW();
    IIC_Delay_us(4);
    SCL_LOW();                           /* 时钟拉低，准备发数据 */
}

static void IIC_Stop(void)
{
    SDA_Output();
    SCL_LOW();
    SDA_LOW();
    IIC_Delay_us(4);
    SCL_HIGH();
    IIC_Delay_us(4);
    SDA_HIGH();                          /* SCL 高时 SDA 由低变高 = 停止 */
}

/*---------------- 等待应答：0=有应答 1=无应答 ---------------- */
static uint8_t IIC_WaitAck(void)
{
    uint8_t ack;
    SDA_Input();
    IIC_Delay_us(2);
    SCL_HIGH();
    IIC_Delay_us(2);
    ack = (SDA_READ() != 0U) ? 1U : 0U;  /* SDA=0 表示应答 */
    SCL_LOW();
    return ack;
}

static void IIC_Ack(void)
{
    SDA_Output();
    SDA_LOW();
    IIC_Delay_us(2);
    SCL_HIGH();
    IIC_Delay_us(2);
    SCL_LOW();
}

static void IIC_NoAck(void)
{
    SDA_Output();
    SDA_HIGH();
    IIC_Delay_us(2);
    SCL_HIGH();
    IIC_Delay_us(2);
    SCL_LOW();
}

/*---------------- 发送一个字节 ---------------- */
static void IIC_SendByte(uint8_t byte)
{
    uint8_t i;
    SDA_Output();
    for (i = 0; i < 8; i++)
    {
        SCL_LOW();
        if (byte & 0x80U) SDA_HIGH();
        else              SDA_LOW();
        byte <<= 1;
        IIC_Delay_us(2);
        SCL_HIGH();
        IIC_Delay_us(2);
    }
    SCL_LOW();
}

/*---------------- 读取一个字节 ---------------- */
static uint8_t IIC_ReadByte(void)
{
    uint8_t i, byte = 0;
    SDA_Input();
    for (i = 0; i < 8; i++)
    {
        SCL_LOW();
        IIC_Delay_us(2);
        SCL_HIGH();
        byte <<= 1;
        if (SDA_READ()) byte |= 0x01U;
        IIC_Delay_us(2);
    }
    SCL_LOW();
    return byte;
}

/*---------------- 写单个寄存器 ---------------- */
static void MPU6050_WriteReg(uint8_t reg, uint8_t data)
{
    IIC_Start();
    IIC_SendByte((uint8_t)(MPU6050_ADDR << 1));   /* 0xD0 写 */
    IIC_WaitAck();
    IIC_SendByte(reg);
    IIC_WaitAck();
    IIC_SendByte(data);
    IIC_WaitAck();
    IIC_Stop();
}

/*---------------- 读单个寄存器 ---------------- */
static uint8_t MPU6050_ReadReg(uint8_t reg)
{
    uint8_t data;
    IIC_Start();
    IIC_SendByte((uint8_t)(MPU6050_ADDR << 1));   /* 写地址 */
    IIC_WaitAck();
    IIC_SendByte(reg);                            /* 寄存器地址 */
    IIC_WaitAck();
    IIC_Start();                                  /* 重复起始 */
    IIC_SendByte((uint8_t)((MPU6050_ADDR << 1) | 0x01U)); /* 0xD1 读 */
    IIC_WaitAck();
    data = IIC_ReadByte();
    IIC_NoAck();
    IIC_Stop();
    return data;
}

/*---------------- 连续读取 len 字节 ---------------- */
static void MPU6050_ReadBytes(uint8_t reg, uint8_t *buf, uint8_t len)
{
    uint8_t i;
    IIC_Start();
    IIC_SendByte((uint8_t)(MPU6050_ADDR << 1));
    IIC_WaitAck();
    IIC_SendByte(reg);
    IIC_WaitAck();
    IIC_Start();
    IIC_SendByte((uint8_t)((MPU6050_ADDR << 1) | 0x01U));
    IIC_WaitAck();
    for (i = 0; i < len; i++)
    {
        buf[i] = IIC_ReadByte();
        if (i == (uint8_t)(len - 1U)) IIC_NoAck();
        else                          IIC_Ack();
    }
    IIC_Stop();
}

/*---------------- 初始化 ---------------- */
void MPU6050_Init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(IIC_SCL_CLK | IIC_SDA_CLK, ENABLE);

    /* SCL 推挽输出 */
    gpio.GPIO_Pin   = IIC_SCL_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(IIC_SCL_PORT, &gpio);

    /* SDA 先推挽输出（后续读时动态切输入） */
    SDA_Output();
    SCL_HIGH();
    SDA_HIGH();

    IIC_Delay_us(100);

    /* 唤醒 MPU6050（复位后默认睡眠） */
    MPU6050_WriteReg(MPU6050_PWR_MGMT_1, 0x00U);
    IIC_Delay_us(100);

    /* 采样率分频：1kHz / (1+7) = 125Hz */
    MPU6050_WriteReg(MPU6050_SMPLRT_DIV, 0x07U);
    /* 配置：低通滤波 DLPF_CFG=0 (260Hz) */
    MPU6050_WriteReg(MPU6050_CONFIG, 0x00U);
    /* 加速度量程：±2g（FS_SEL=0），计步阈值按 16384 LSB/g 换算 */
    MPU6050_WriteReg(MPU6050_ACCEL_CONFIG, (uint8_t)(s_accel_fs << 3));
}

/*---------------- 读器件 ID ---------------- */
uint8_t MPU6050_ReadID(void)
{
    return MPU6050_ReadReg(MPU6050_WHO_AM_I);
}

/*---------------- 读三轴加速度（高位在前，16 位有符号）---------------- */
void MPU6050_ReadAccel(MPU6050_Accel *acc)
{
    uint8_t buf[6];
    MPU6050_ReadBytes(MPU6050_ACCEL_XOUT_H, buf, 6);
    acc->ax = (int16_t)((uint16_t)buf[0] << 8 | buf[1]);
    acc->ay = (int16_t)((uint16_t)buf[2] << 8 | buf[3]);
    acc->az = (int16_t)((uint16_t)buf[4] << 8 | buf[5]);
}

/*---------------- 返回当前量程的 LSB/g ---------------- */
float MPU6050_GetLSBperG(void)
{
    switch (s_accel_fs)
    {
        case MPU6050_ACCEL_FS_4G:  return MPU6050_LSB_PER_G_4G;
        case MPU6050_ACCEL_FS_8G:  return MPU6050_LSB_PER_G_8G;
        case MPU6050_ACCEL_FS_16G: return MPU6050_LSB_PER_G_16G;
        case MPU6050_ACCEL_FS_2G:
        default:                   return MPU6050_LSB_PER_G_2G;
    }
}
