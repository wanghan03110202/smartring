/* ============================================================
 * main.c —— STM32F103 + DHT11 + MPU6050 + LCD 综合演示
 *
 * 功能：
 *   1. 读取 DHT11 温湿度（PE6），在 LCD 上显示
 *   2. 读取 MPU6050 三轴加速度（模拟 IIC：SCL=PB6 SDA=PB7），
 *      基于合矢量动态基线检测计步，晃动开发板即可计步
 *   3. 温湿度、步数、加速度、实时诊断值在 LCD 横屏界面展示
 *
 * 延时与时间基准统一使用 SysTick（bsp_delay.c），精确可靠。
 * ============================================================ */
#include "stm32f10x.h"
#include "bsp_delay.h"
#include "bsp_ili9341_lcd.h"
#include "bsp_dht11.h"
#include "bsp_mpu6050.h"
#include "bsp_step_counter.h"

/*---------- 颜色 ---------- */
#define C_BG        LCD_COLOR_BLACK
#define C_HEAD      LCD_COLOR_CYAN
#define C_TEXT      LCD_COLOR_WHITE
#define C_DIM       0x8410U
#define C_ACCENT    LCD_COLOR_YELLOW
#define C_OK        LCD_COLOR_GREEN
#define C_WARN      LCD_COLOR_RED

/*---------- 系统状态 ---------- */
static uint8_t  g_temp = 0, g_humi = 0;
static uint8_t  g_sensor_ok = 0;
static uint8_t  g_dht_err = 0;
static uint32_t g_ms = 0;                 /* 毫秒计时（SysTick 累加） */
static uint8_t  g_mpu_ok = 0;
static uint8_t  g_mpu_id = 0;

/*---------- 数值转固定位宽字符串（前导 0）---------- */
static void FormatN(uint16_t v, char *buf, uint8_t digits)
{
    uint8_t i;
    for (i = digits; i > 0; i--)
    {
        buf[i - 1U] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    buf[digits] = '\0';
}

/*---------- 有符号 16 位转字符串（5 位数值 + 可选负号）---------- */
static void FormatI16(int16_t v, char *buf)
{
    uint8_t i;
    uint16_t mag;
    char tmp[6];

    if (v < 0) { mag = (uint16_t)(-v); }
    else       { mag = (uint16_t)v; }

    for (i = 0; i < 5; i++)
    {
        tmp[4 - i] = (char)('0' + (mag % 10U));
        mag /= 10U;
    }

    if (v < 0)
    {
        buf[0] = '-';
        for (i = 0; i < 5; i++) buf[i + 1U] = tmp[i];
        buf[6] = '\0';
    }
    else
    {
        for (i = 0; i < 5; i++) buf[i] = tmp[i];
        buf[5] = '\0';
    }
}

/*---------- 绘制静态界面框架 ---------- */
static void DrawUI(void)
{
    ILI9341_FillColor(C_BG);

    ILI9341_DrawString(8, 4,  "Smart Step Counter", C_HEAD, C_BG, 2);
    ILI9341_FillRect(8, 24, 304, 1, C_DIM);

    ILI9341_DrawString(8, 32,  "DHT11 (PE6)", C_DIM, C_BG, 1);
    ILI9341_DrawString(8, 78,  "MPU6050 ACCEL", C_DIM, C_BG, 1);
    ILI9341_FillRect(8, 92, 304, 1, C_DIM);

    ILI9341_DrawString(8, 214, "SHAKE BOARD TO COUNT", C_DIM, C_BG, 1);
}

/*---------- 刷新温湿度显示 ---------- */
static void UpdateTempHumi(void)
{
    char buf[16];

    if (g_sensor_ok)
    {
        buf[0]='T'; buf[1]='e'; buf[2]='m'; buf[3]='p'; buf[4]=' ';
        buf[5]=':'; buf[6]=' '; FormatN(g_temp, buf + 7, 3);
        buf[10]=' '; buf[11]='C'; buf[12]='\0';
    }
    else
    {
        buf[0]='T'; buf[1]='e'; buf[2]='m'; buf[3]='p'; buf[4]=' ';
        buf[5]=':'; buf[6]=' '; buf[7]='-'; buf[8]='-'; buf[9]='-';
        buf[10]=' '; buf[11]='C'; buf[12]='\0';
    }
    ILI9341_DrawString(8, 46, buf, C_TEXT, C_BG, 2);

    if (g_sensor_ok)
    {
        buf[0]='H'; buf[1]='u'; buf[2]='m'; buf[3]='i'; buf[4]=' ';
        buf[5]=':'; buf[6]=' '; FormatN(g_humi, buf + 7, 3);
        buf[10]=' '; buf[11]='%'; buf[12]='\0';
    }
    else
    {
        buf[0]='H'; buf[1]='u'; buf[2]='m'; buf[3]='i'; buf[4]=' ';
        buf[5]=':'; buf[6]=' '; buf[7]='-'; buf[8]='-'; buf[9]='-';
        buf[10]=' '; buf[11]='%'; buf[12]='\0';
    }
    ILI9341_DrawString(8, 66, buf, C_TEXT, C_BG, 2);

    /* DHT11 错误码诊断：读失败时显示 E:1~5，成功显示 DHT OK */
    if (!g_sensor_ok)
    {
        buf[0]='D'; buf[1]='H'; buf[2]='T'; buf[3]=' ';
        buf[4]='E'; buf[5]=':'; buf[6]=' ';
        buf[7]=(char)('0' + g_dht_err); buf[8]='\0';
        ILI9341_DrawString(160, 78, buf, C_WARN, C_BG, 1);
    }
    else
    {
        ILI9341_DrawString(160, 78, "DHT OK", C_OK, C_BG, 1);
    }
}

/*---------- PE6 实时电平诊断（接线自检用）----------
 * 用杜邦线把 PE6 碰 GND，屏幕应从 PE6:H 变为 PE6:L。
 * 会变=接线和GPIO正常；不变=DATA接错引脚。 */
static void UpdatePinDiag(void)
{
    char buf[8];
    buf[0]='P'; buf[1]='E'; buf[2]='6'; buf[3]=':';
    buf[4] = GPIO_ReadInputDataBit(GPIOE, GPIO_Pin_6) ? 'H' : 'L';
    buf[5]='\0';
    ILI9341_DrawString(160, 32, buf, C_DIM, C_BG, 1);
}

/*---------- 刷新步数显示 ---------- */
static void UpdateSteps(void)
{
    char buf[16];
    uint32_t steps = StepCounter_Get();

    buf[0]='S'; buf[1]='T'; buf[2]='E'; buf[3]='P'; buf[4]='S'; buf[5]=':';
    buf[6]=' ';
    FormatN((uint16_t)(steps % 100000UL), buf + 7, 5);
    buf[12]='\0';

    ILI9341_DrawString(8, 168, buf, C_ACCENT, C_BG, 2);
}

/*---------- 刷新三轴加速度显示 ---------- */
static void UpdateAccel(const MPU6050_Accel *acc)
{
    char buf[16];

    buf[0]='A'; buf[1]='X'; buf[2]=':'; buf[3]=' '; FormatI16(acc->ax, buf + 4);
    ILI9341_DrawString(8, 100, buf, C_TEXT, C_BG, 1);

    buf[0]='A'; buf[1]='Y'; buf[2]=':'; buf[3]=' '; FormatI16(acc->ay, buf + 4);
    ILI9341_DrawString(8, 114, buf, C_TEXT, C_BG, 1);

    buf[0]='A'; buf[1]='Z'; buf[2]=':'; buf[3]=' '; FormatI16(acc->az, buf + 4);
    ILI9341_DrawString(8, 128, buf, C_TEXT, C_BG, 1);
}

/*---------- 刷新实时诊断（MAG/DEV，放大 100 显示）---------- */
static void UpdateDiag(void)
{
    char buf[16];
    uint16_t mag100 = (uint16_t)(StepCounter_GetMag() * 100.0f);
    uint16_t dev100 = (uint16_t)(StepCounter_GetDev() * 100.0f);

    buf[0]='M'; buf[1]='A'; buf[2]='G'; buf[3]=':'; buf[4]=' ';
    FormatN(mag100, buf + 5, 3); buf[8]='\0';
    ILI9341_DrawString(8, 142, buf, C_DIM, C_BG, 1);

    buf[0]='D'; buf[1]='E'; buf[2]='V'; buf[3]=':'; buf[4]=' ';
    FormatN(dev100, buf + 5, 3); buf[8]='\0';
    ILI9341_DrawString(120, 142, buf, C_DIM, C_BG, 1);
}

/*---------- 刷新 MPU6050 状态显示 ---------- */
static void UpdateMpuStatus(void)
{
    char buf[16];

    buf[0]='I'; buf[1]='D'; buf[2]=':'; buf[3]=' ';
    buf[4]='0'; buf[5]=(char)('0' + (g_mpu_id / 16U));
    buf[6]=(char)('0' + (g_mpu_id % 16U)); buf[7]='\0';

    ILI9341_DrawString(8, 196, buf, C_DIM, C_BG, 1);
    ILI9341_DrawString(80, 196, g_mpu_ok ? "MPU OK" : "MPU ERR",
                       g_mpu_ok ? (uint16_t)C_OK : (uint16_t)C_WARN,
                       C_BG, 1);
}

/*---------- 主程序 ---------- */
int main(void)
{
    MPU6050_Accel acc;
    DHT11_Data dht;
    uint32_t last_dht_ms = 0;
    uint32_t last_disp_ms = 0;
    uint32_t last_steps_shown = 0xFFFFFFFFUL;

    /* 精确延时初始化（必须先于其他外设时序） */
    Delay_Init();

    /* 初始化外设 */
    ILI9341_Init();
    DHT11_Init();
    MPU6050_Init();
    StepCounter_Init();

    /* 检测 MPU6050 是否在线 */
    g_mpu_id = MPU6050_ReadID();
    g_mpu_ok = (g_mpu_id == 0x68U) ? 1U : 0U;

    /* 绘制界面并首次刷新 */
    DrawUI();
    UpdateMpuStatus();
    UpdateSteps();
    Delay_ms(300);

    for (;;)
    {
        /*--- 每 20ms 采样加速度并计步 --- */
        if (g_mpu_ok)
        {
            MPU6050_ReadAccel(&acc);
            StepCounter_Update(&acc, g_ms);
        }
        else
        {
            acc.ax = 0; acc.ay = 0; acc.az = 0;
        }

        /*--- 每 100ms 刷新加速度/诊断/步数 --- */
        if ((g_ms - last_disp_ms) >= 100U)
        {
            last_disp_ms = g_ms;
            UpdatePinDiag();

            if (g_mpu_ok)
            {
                UpdateAccel(&acc);
                UpdateDiag();
            }

            if (StepCounter_Get() != last_steps_shown)
            {
                last_steps_shown = StepCounter_Get();
                UpdateSteps();
            }
        }

        /*--- 每 2 秒读取一次 DHT11 --- */
        if ((g_ms - last_dht_ms) >= 2000U)
        {
            last_dht_ms = g_ms;
            if (DHT11_Read(&dht) == 0U)
            {
                g_temp = dht.temp_int;
                g_humi = dht.humi_int;
                g_sensor_ok = 1U;
                g_dht_err = 0;
            }
            else
            {
                g_sensor_ok = 0U;
                g_dht_err = dht.err;
            }
            UpdateTempHumi();
        }

        Delay_ms(20);
        g_ms += 20U;
    }
}
