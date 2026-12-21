/* ============================================================
 * main.c —— 任务二：双页面切换演示（仿照片）
 *
 * 独立裸机工程（配套 LCD_Task2_Demo.uvprojx），不依赖原 FreeRTOS 工程。
 *
 * 交互流程：
 *   上电  -> 主界面（黑底）：Smart Band - Task11 / Temp / Humi /
 *            Run / Sensor OK / [ TOUCH DIG ] / PEN CAL X Y / ADC ADY
 *            右下角有白色按钮 "About >"
 *   点击 "About >" -> About 页面（蓝底）：About / StemWin v5.22 /
 *            ILI9341 240x320 / XPT2046 touch / FreeRTOS v9.0.0 /
 *            [ TOUCH DIG ] / 触摸数据，左下角白色按钮 "< Back"
 *   点击 "< Back"   -> 回到主界面
 *
 * 硬件：野火指南者 STM32F103VET6/ZE
 *   LCD    : ILI9341 FSMC 16 位并口（见 bsp_ili9341_lcd.h）
 *   TOUCH  : XPT2046 软件 SPI（CS=PD13 CLK=PE0 MOSI=PE2 MISO=PE3 PEN=PE4）
 *   DHT11  : PE6（读到真实值后覆盖默认显示；未接传感器保持默认）
 * ============================================================ */
#include "stm32f10x.h"
#include "bsp_ili9341_lcd.h"
#include "bsp_xpt2046.h"
#include "bsp_dht11.h"

/*---------- 颜色 ---------- */
#define C_BLACK          LCD_COLOR_BLACK
#define C_ABOUT_BG       0x0C7DU          /* 照片中的亮蓝色 */
#define C_TEXT            LCD_COLOR_WHITE
#define C_MAGENTA         LCD_COLOR_MAGENTA
#define C_GREEN           LCD_COLOR_GREEN
#define C_RED             LCD_COLOR_RED
#define C_BTN_FILL        LCD_COLOR_WHITE  /* 白底按钮 */
#define C_BTN_TEXT        LCD_COLOR_BLACK  /* 黑字 */
#define C_BTN_PRESS       0x8410U          /* 按下时灰底 */

/*---------- 页面 ---------- */
#define PAGE_MAIN        0U
#define PAGE_ABOUT       1U

/*---------- 虚拟按键（320x240 横屏坐标）---------- */
#define BTN_W            96U
#define BTN_H            28U
#define BTN_Y            202U

typedef struct
{
    uint16_t x, y, w, h;
    const char *label;
} VirtualButtonTag;

static const VirtualButtonTag g_btn_about = { 216U, BTN_Y, BTN_W, BTN_H, "About >" };  /* 主界面右下角 */
static const VirtualButtonTag g_btn_back  = {   8U, BTN_Y, BTN_W, BTN_H, "< Back"  };  /* About 页左下角 */

/*---------- 系统状态 ---------- */
static uint8_t   g_page         = PAGE_MAIN;
static uint8_t   g_prev_pressed = 0;
static uint8_t   g_pen          = 0;      /* 触摸状态 0/1 */
static uint8_t   g_cal          = 1;      /* 照片固定显示 CAL:1 */
static int16_t   g_pix_x        = 0;      /* 校准后的像素坐标 */
static int16_t   g_pix_y        = 0;
static uint16_t  g_adc_x        = 0;      /* 未触摸时 X=0 */
static uint16_t  g_adc_y        = 4095U;  /* 未触摸时 Y=4095（与照片一致） */
static uint8_t   g_temp         = 20;     /* 照片 020 C */
static uint8_t   g_humi         = 16;     /* 照片 016 % */
static uint8_t   g_sensor_ok    = 1;      /* 初始 Sensor OK（与照片一致） */
static uint32_t  g_run_sec      = 0;      /* 运行秒数 */

/*---------- 毫秒延时（裸机轮询，不占 SysTick）---------- */
static void Delay_ms(uint32_t ms)
{
    volatile uint32_t i;
    while (ms--)
        for (i = 0; i < 30000U; i++) { __NOP(); }
}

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

/*---------- 数值转 4 位宽（前导空格）---------- */
static void FormatN4(uint16_t v, char *buf)
{
    buf[0] = (v >= 1000U) ? (char)('0' + (v / 1000U) % 10U) : ' ';
    buf[1] = (v >=  100U) ? (char)('0' + (v /  100U) % 10U) : ' ';
    buf[2] = (v >=   10U) ? (char)('0' + (v /   10U) % 10U) : ' ';
    buf[3] = (char)('0' + (v % 10U));
}

/*---------- "Temp : 020 C" / "Humi : 016 %" ---------- */
static void MakeLineTH(char *buf, uint8_t v, uint8_t is_temp)
{
    buf[0]  = is_temp ? 'T' : 'H';
    buf[1]  = is_temp ? 'e' : 'u';
    buf[2]  = is_temp ? 'm' : 'm';
    buf[3]  = is_temp ? 'p' : 'i';
    buf[4]  = ' '; buf[5] = ':'; buf[6] = ' ';
    FormatN(v, buf + 7, 3);
    buf[10] = ' ';
    buf[11] = is_temp ? 'C' : '%';
    buf[12] = '\0';
}

/*---------- "Run : 019698 s" ---------- */
static void MakeLineRun(char *buf)
{
    buf[0]='R'; buf[1]='u'; buf[2]='n'; buf[3]=' ';
    buf[4]=':'; buf[5]=' ';
    FormatN((uint16_t)(g_run_sec % 1000000UL), buf + 6, 6);
    buf[12]=' '; buf[13]='s'; buf[14]='\0';
}

/*---------- "PEN:0 CAL:1 X:   0 Y:   0" ---------- */
static void MakeLineTouch(char *buf)
{
    buf[0]='P'; buf[1]='E'; buf[2]='N'; buf[3]=':';
    buf[4]= g_pen ? '1' : '0';
    buf[5]=' ';
    buf[6]='C'; buf[7]='A'; buf[8]='L'; buf[9]=':';
    buf[10]= g_cal ? '1' : '0';
    buf[11]=' '; buf[12]='X'; buf[13]=':'; buf[14]=' ';
    FormatN4((uint16_t)g_pix_x, buf + 15);
    buf[19]=' ';
    buf[20]='Y'; buf[21]=':'; buf[22]=' ';
    FormatN4((uint16_t)g_pix_y, buf + 23);
    buf[27]='\0';
}

/*---------- "ADC:0000 ADY:4095" ---------- */
static void MakeLineAdc(char *buf)
{
    buf[0]='A'; buf[1]='D'; buf[2]='C'; buf[3]=':'; buf[4]=' ';
    FormatN(g_adc_x, buf + 5, 4);
    buf[9]=' ';
    buf[10]='A'; buf[11]='D'; buf[12]='Y'; buf[13]=':';
    FormatN(g_adc_y, buf + 14, 4);
    buf[18]='\0';
}

/*---------- 取当前页面背景色 ---------- */
static uint16_t PageBg(void)
{
    return (g_page == PAGE_ABOUT) ? (uint16_t)C_ABOUT_BG : (uint16_t)C_BLACK;
}

/*---------- 绘制虚拟按键 ---------- */
static void DrawButton(const VirtualButtonTag *btn, uint8_t pressed)
{
    uint16_t fill = pressed ? (uint16_t)C_BTN_PRESS : (uint16_t)C_BTN_FILL;
    uint16_t fg   = pressed ? (uint16_t)C_TEXT      : (uint16_t)C_BTN_TEXT;
    uint8_t n = 0;
    const char *p = btn->label;
    uint16_t txt_w, lx, ly;

    ILI9341_FillRect(btn->x, btn->y, btn->w, btn->h, fill);
    ILI9341_DrawRect(btn->x, btn->y, btn->w, btn->h,
                     pressed ? (uint16_t)C_TEXT : (uint16_t)C_BTN_TEXT);

    while (*p++) n++;
    txt_w = (uint16_t)(n * 12U);               /* scale=2：每字符 12px */
    lx = (uint16_t)(btn->x + (btn->w - txt_w) / 2U);
    ly = (uint16_t)(btn->y + (btn->h - 14U) / 2U);
    ILI9341_DrawString(lx, ly, btn->label, fg, fill, 2);
}

/*---------- 绘制触摸诊断区（两页共用）---------- */
static void UpdateTouchDiag(void)
{
    char buf[32];
    uint16_t bg = PageBg();
    uint16_t y  = (g_page == PAGE_ABOUT) ? 158U : 164U;

    MakeLineTouch(buf);
    ILI9341_DrawString(8, y, buf, C_TEXT, bg, 1);
    MakeLineAdc(buf);
    ILI9341_DrawString(8, (uint16_t)(y + 16U), buf, C_TEXT, bg, 1);
}

/*---------- 更新温湿度（仅主界面）---------- */
static void UpdateTempHumi(void)
{
    char buf[16];
    MakeLineTH(buf, g_temp, 1);
    ILI9341_DrawString(8, 36, buf, C_TEXT, C_BLACK, 2);
    MakeLineTH(buf, g_humi, 0);
    ILI9341_DrawString(8, 60, buf, C_TEXT, C_BLACK, 2);
    ILI9341_DrawString(8, 114,
                       g_sensor_ok ? "Sensor  OK " : "Sensor OFF",
                       g_sensor_ok ? (uint16_t)C_GREEN : (uint16_t)C_RED,
                       C_BLACK, 2);
}

/*---------- 更新运行秒数（仅主界面）---------- */
static void UpdateRun(void)
{
    char buf[20];
    if (g_page != PAGE_MAIN) return;
    MakeLineRun(buf);
    ILI9341_DrawString(8, 84, buf, C_TEXT, C_BLACK, 2);
}

/*---------- 绘制主界面（照片左）---------- */
static void DrawMainPage(void)
{
    char buf[20];

    ILI9341_FillColor(C_BLACK);

    ILI9341_DrawString(8, 8,   "Smart Band - Task11", C_TEXT, C_BLACK, 2);
    MakeLineTH(buf, g_temp, 1);
    ILI9341_DrawString(8, 36, buf, C_TEXT, C_BLACK, 2);
    MakeLineTH(buf, g_humi, 0);
    ILI9341_DrawString(8, 60, buf, C_TEXT, C_BLACK, 2);
    MakeLineRun(buf);
    ILI9341_DrawString(8, 84, buf, C_TEXT, C_BLACK, 2);
    ILI9341_DrawString(8, 114,
                       g_sensor_ok ? "Sensor  OK " : "Sensor OFF",
                       g_sensor_ok ? (uint16_t)C_GREEN : (uint16_t)C_RED,
                       C_BLACK, 2);

    ILI9341_DrawString(8, 148, "[ TOUCH DIG ]", C_MAGENTA, C_BLACK, 1);
    UpdateTouchDiag();

    DrawButton(&g_btn_about, 0);
}

/*---------- 绘制 About 页面（照片右）---------- */
static void DrawAboutPage(void)
{
    ILI9341_FillColor(C_ABOUT_BG);

    ILI9341_DrawString(8, 8,   "About",           C_TEXT, C_ABOUT_BG, 2);
    ILI9341_DrawString(8, 34,  "StemWin v5.22",   C_TEXT, C_ABOUT_BG, 2);
    ILI9341_DrawString(8, 58,  "ILI9341 240x320", C_TEXT, C_ABOUT_BG, 2);
    ILI9341_DrawString(8, 82,  "XPT2046 touch",   C_TEXT, C_ABOUT_BG, 2);
    ILI9341_DrawString(8, 106, "FreeRTOS v9.0.0", C_TEXT, C_ABOUT_BG, 2);

    ILI9341_DrawString(8, 142, "[ TOUCH DIG ]", C_MAGENTA, C_ABOUT_BG, 1);
    UpdateTouchDiag();

    DrawButton(&g_btn_back, 0);
}

/*---------- 按键命中检测 ---------- */
static uint8_t HitButton(const VirtualButtonTag *btn, int16_t x, int16_t y)
{
    return (x >= btn->x) && (x < (int16_t)(btn->x + btn->w)) &&
           (y >= btn->y) && (y < (int16_t)(btn->y + btn->h));
}

/*---------- 主程序 ---------- */
int main(void)
{
    XPT2046_Coord pt;
    DHT11_Data dht;
    uint8_t pressed;
    uint16_t tick = 0;
    uint16_t dht_tick = 0;

    ILI9341_Init();
    XPT2046_Init();
    XPT2046_SetMode(3);         /* 与 LCD MADCTL=0x68（横屏 320x240）对应 */
    DHT11_Init();

    DrawMainPage();
    Delay_ms(300);

    for (;;)
    {
        /*--- 触摸检测（边沿触发）--- */
        pressed = XPT2046_IsPressed();
        if (pressed != g_prev_pressed)
        {
            g_pen = pressed;
            if (pressed && XPT2046_ReadXY(&pt))
            {
                g_pix_x = pt.x;
                g_pix_y = pt.y;
                g_adc_x = (uint16_t)pt.adc_x;
                g_adc_y = (uint16_t)pt.adc_y;

                /* 主界面右下角 About > -> 进入 About 页 */
                if ((g_page == PAGE_MAIN) && HitButton(&g_btn_about, pt.x, pt.y))
                {
                    g_page = PAGE_ABOUT;
                    DrawAboutPage();
                    Delay_ms(150);              /* 防抖 */
                    g_prev_pressed = pressed;
                    continue;
                }
                /* About 页左下角 < Back -> 返回主界面 */
                else if ((g_page == PAGE_ABOUT) && HitButton(&g_btn_back, pt.x, pt.y))
                {
                    g_page = PAGE_MAIN;
                    DrawMainPage();
                    Delay_ms(150);
                    g_prev_pressed = pressed;
                    continue;
                }
            }
            UpdateTouchDiag();                  /* PEN 状态变化也刷新显示 */
        }
        g_prev_pressed = pressed;

        /*--- 每秒更新运行时间 --- */
        tick++;
        if (tick >= 100U)
        {
            tick = 0;
            g_run_sec++;
            UpdateRun();
        }

        /*--- 每 2 秒读一次 DHT11 --- */
        dht_tick++;
        if (dht_tick >= 200U)
        {
            dht_tick = 0;
            if (DHT11_Read(&dht) == 0)
            {
                g_temp      = dht.temp_int;
                g_humi      = dht.humi_int;
                g_sensor_ok = 1;
            }
            else
            {
                g_sensor_ok = 0;
            }
            if (g_page == PAGE_MAIN) UpdateTempHumi();
        }

        Delay_ms(10);                           /* ~100Hz 轮询 */
    }
}
