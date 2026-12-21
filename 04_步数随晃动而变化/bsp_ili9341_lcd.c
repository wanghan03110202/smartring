/* ============================================================
 * bsp_ili9341_lcd.c —— 野火"指南者" ILI9341 液晶驱动（标准库 / FSMC）
 *
 * 引脚与地址定义见 bsp_ili9341_lcd.h，来源：野火指南者原理图。
 * 本文件只负责"让屏幕亮起来"：FSMC 初始化 + ILI9341 初始化序列 +
 * 全屏填充/色条/矩形，作为后续 GUI 的底层。
 * ============================================================ */
#include "bsp_ili9341_lcd.h"

/*---------- FSMC Bank1 NOR/SRAM1 (NE1) 访问地址 ---------- */
/* 16 位数据宽度：FSMC_A16 接 HADDR[17]，A16=1 时地址偏移 1<<17 */
#define FSMC_LCD_CMD_ADDR        (*(volatile uint16_t *)0x60000000U)  /* A16=0：写命令 */
#define FSMC_LCD_DATA_ADDR       (*(volatile uint16_t *)0x60020000U)  /* A16=1：写数据 */

/*---------- 控制引脚（普通 GPIO）---------- */
#define LCD_RST_PORT             GPIOE
#define LCD_RST_CLK              RCC_APB2Periph_GPIOE
#define LCD_RST_PIN              GPIO_Pin_1

#define LCD_BLK_PORT             GPIOD
#define LCD_BLK_CLK              RCC_APB2Periph_GPIOD
#define LCD_BLK_PIN              GPIO_Pin_12

#define LCD_RST_LOW()            GPIO_ResetBits(LCD_RST_PORT, LCD_RST_PIN)
#define LCD_RST_HIGH()           GPIO_SetBits(LCD_RST_PORT, LCD_RST_PIN)
/* 野火指南者背光为低电平点亮（经三极管反向驱动）：
 *   PD12 输出低 -> 亮；输出高 -> 灭 */
#define LCD_BLK_ON()             GPIO_ResetBits(LCD_BLK_PORT, LCD_BLK_PIN)
#define LCD_BLK_OFF()            GPIO_SetBits(LCD_BLK_PORT, LCD_BLK_PIN)

/*---------- 扫描方向（MADCTL, 0x36）----------
 * 0x48 = mode2 竖屏 240x320（之前用它，导致只显示3/4、D被裁到屏幕外）
 * 0x68 = mode3 横屏 320x240  <-- 本程序坐标系为横屏，用这个
 * 若显示左右镜像/上下颠倒，可依次试其它横屏模式：0x28 / 0xA8 / 0xE8
 */
#define ILI9341_MADCTL          0x68

/*---------- 内部延时（不占用 SysTick）---------- */
/* 说明：volatile 防止编译器优化掉空循环。
 * 72MHz 下每次循环约 4 个周期，30000 次 ≈ 1.7ms，
 * 延时取偏大值，确保 ILI9341 复位/Sleep Out 等待充足。 */
static void LCD_Delay_ms(uint32_t ms)
{
    volatile uint32_t i;
    while (ms--)
    {
        for (i = 0; i < 30000U; i++)
        {
            __NOP();
        }
    }
}

/*---------- 写命令 / 写数据 ---------- */
static inline void ILI9341_WriteCmd(uint16_t cmd)
{
    FSMC_LCD_CMD_ADDR = cmd;
}

static inline void ILI9341_WriteData(uint16_t data)
{
    FSMC_LCD_DATA_ADDR = data;
}

/* ============================================================
 * ILI9341_GPIO_FSMC_Init —— 初始化 FSMC 相关 GPIO 与 Bank1
 * ============================================================ */
static void ILI9341_GPIO_FSMC_Init(void)
{
    GPIO_InitTypeDef gpio;
    FSMC_NORSRAMInitTypeDef fsmc;
    FSMC_NORSRAMTimingInitTypeDef timing;

    /* 打开 GPIOD / GPIOE / AFIO / FSMC 时钟 */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_GPIOE |
                           RCC_APB2Periph_AFIO, ENABLE);
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_FSMC, ENABLE);

    /*--- 控制线：NE1(CS)=PD7, NOE(RD)=PD4, NWE(WR)=PD5, A16(RS)=PD11 ---*/
    gpio.GPIO_Pin   = GPIO_Pin_4 | GPIO_Pin_5 | GPIO_Pin_7 | GPIO_Pin_11;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOD, &gpio);

    /*--- 数据线 D0-D3 = PD14,PD15,PD0,PD1 ; D13-D15 = PD8,PD9,PD10 ---*/
    gpio.GPIO_Pin = GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_8 |
                    GPIO_Pin_9 | GPIO_Pin_10 | GPIO_Pin_14 | GPIO_Pin_15;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOD, &gpio);

    /*--- 数据线 D4-D12 = PE7..PE15 ---*/
    gpio.GPIO_Pin = GPIO_Pin_7  | GPIO_Pin_8  | GPIO_Pin_9  | GPIO_Pin_10 |
                    GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 |
                    GPIO_Pin_15;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOE, &gpio);

    /*--- 复位脚 PE1：普通推挽输出 ---*/
    gpio.GPIO_Pin   = LCD_RST_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LCD_RST_PORT, &gpio);

    /*--- 背光 PD12：普通推挽输出，默认关 ---*/
    gpio.GPIO_Pin   = LCD_BLK_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(LCD_BLK_PORT, &gpio);
    LCD_BLK_OFF();

    /*--- FSMC 时序：使用异步 Mode B（野火例程参数）---*/
    timing.FSMC_AddressSetupTime      = 0x02;
    timing.FSMC_AddressHoldTime       = 0x00;
    timing.FSMC_DataSetupTime         = 0x05;
    timing.FSMC_BusTurnAroundDuration = 0x00;
    timing.FSMC_CLKDivision           = 0x00;
    timing.FSMC_DataLatency           = 0x00;
    timing.FSMC_AccessMode            = FSMC_AccessMode_B;

    fsmc.FSMC_Bank                    = FSMC_Bank1_NORSRAM1;
    fsmc.FSMC_DataAddressMux          = FSMC_DataAddressMux_Disable;
    fsmc.FSMC_MemoryType              = FSMC_MemoryType_NOR;
    fsmc.FSMC_MemoryDataWidth         = FSMC_MemoryDataWidth_16b;
    fsmc.FSMC_BurstAccessMode         = FSMC_BurstAccessMode_Disable;
    fsmc.FSMC_WaitSignalPolarity      = FSMC_WaitSignalPolarity_Low;
    fsmc.FSMC_WrapMode                = FSMC_WrapMode_Disable;
    fsmc.FSMC_WaitSignalActive        = FSMC_WaitSignalActive_BeforeWaitState;
    fsmc.FSMC_WriteOperation          = FSMC_WriteOperation_Enable;
    fsmc.FSMC_WaitSignal              = FSMC_WaitSignal_Disable;
    fsmc.FSMC_ExtendedMode            = FSMC_ExtendedMode_Disable;
    fsmc.FSMC_WriteBurst              = FSMC_WriteBurst_Disable;
    fsmc.FSMC_ReadWriteTimingStruct   = &timing;
    fsmc.FSMC_WriteTimingStruct       = &timing;

    FSMC_NORSRAMInit(&fsmc);
    FSMC_NORSRAMCmd(FSMC_Bank1_NORSRAM1, ENABLE);
}

/* ============================================================
 * ILI9341_RegConfig —— 野火官方 ILI9341 初始化序列（原样移植）
 * 参数来自野火指南者标准例程，经过实机验证
 * ============================================================ */
static void ILI9341_RegConfig(void)
{
    /* Power control B (CFh) */
    ILI9341_WriteCmd(0xCF);
    ILI9341_WriteData(0x00); ILI9341_WriteData(0x81); ILI9341_WriteData(0x30);

    /* Power on sequence control (EDh) */
    ILI9341_WriteCmd(0xED);
    ILI9341_WriteData(0x64); ILI9341_WriteData(0x03);
    ILI9341_WriteData(0x12); ILI9341_WriteData(0x81);

    /* Driver timing control A (E8h) */
    ILI9341_WriteCmd(0xE8);
    ILI9341_WriteData(0x85); ILI9341_WriteData(0x10); ILI9341_WriteData(0x78);

    /* Power control A (CBh) */
    ILI9341_WriteCmd(0xCB);
    ILI9341_WriteData(0x39); ILI9341_WriteData(0x2C); ILI9341_WriteData(0x00);
    ILI9341_WriteData(0x34); ILI9341_WriteData(0x02);

    /* Pump ratio control (F7h) */
    ILI9341_WriteCmd(0xF7);
    ILI9341_WriteData(0x20);

    /* Driver timing control B (EAh) */
    ILI9341_WriteCmd(0xEA);
    ILI9341_WriteData(0x00); ILI9341_WriteData(0x00);

    /* Frame Rate Control (B1h) */
    ILI9341_WriteCmd(0xB1);
    ILI9341_WriteData(0x00); ILI9341_WriteData(0x1B);

    /* Display Function Control (B6h) */
    ILI9341_WriteCmd(0xB6);
    ILI9341_WriteData(0x0A); ILI9341_WriteData(0xA2);

    /* Power Control 1 (C0h) */
    ILI9341_WriteCmd(0xC0);
    ILI9341_WriteData(0x35);

    /* Power Control 2 (C1h) */
    ILI9341_WriteCmd(0xC1);
    ILI9341_WriteData(0x11);

    /* VCOM Control 1 (C5h) */
    ILI9341_WriteCmd(0xC5);
    ILI9341_WriteData(0x45); ILI9341_WriteData(0x45);

    /* VCOM Control 2 (C7h) */
    ILI9341_WriteCmd(0xC7);
    ILI9341_WriteData(0xA2);

    /* Enable 3G (F2h) */
    ILI9341_WriteCmd(0xF2);
    ILI9341_WriteData(0x00);

    /* Gamma Set (26h) */
    ILI9341_WriteCmd(0x26);
    ILI9341_WriteData(0x01);

    /* Positive Gamma Correction (E0h) */
    ILI9341_WriteCmd(0xE0);
    ILI9341_WriteData(0x0F); ILI9341_WriteData(0x26); ILI9341_WriteData(0x24);
    ILI9341_WriteData(0x0B); ILI9341_WriteData(0x0E); ILI9341_WriteData(0x09);
    ILI9341_WriteData(0x54); ILI9341_WriteData(0xA8); ILI9341_WriteData(0x46);
    ILI9341_WriteData(0x0C); ILI9341_WriteData(0x17); ILI9341_WriteData(0x09);
    ILI9341_WriteData(0x0F); ILI9341_WriteData(0x07); ILI9341_WriteData(0x00);

    /* Negative Gamma Correction (E1h) */
    ILI9341_WriteCmd(0xE1);
    ILI9341_WriteData(0x00); ILI9341_WriteData(0x19); ILI9341_WriteData(0x1B);
    ILI9341_WriteData(0x04); ILI9341_WriteData(0x10); ILI9341_WriteData(0x07);
    ILI9341_WriteData(0x2A); ILI9341_WriteData(0x47); ILI9341_WriteData(0x39);
    ILI9341_WriteData(0x03); ILI9341_WriteData(0x06); ILI9341_WriteData(0x06);
    ILI9341_WriteData(0x30); ILI9341_WriteData(0x38); ILI9341_WriteData(0x0F);

    /* Memory Access Control (36h)：横屏 mode3，X=320 Y=240 */
    ILI9341_WriteCmd(0x36);
    ILI9341_WriteData(ILI9341_MADCTL);

    /* 设置整屏坐标范围：X 0~319, Y 0~239（横屏） */
    ILI9341_WriteCmd(0x2A);
    ILI9341_WriteData(0x00); ILI9341_WriteData(0x00);
    ILI9341_WriteData((uint16_t)((ILI9341_WIDTH - 1) >> 8));
    ILI9341_WriteData((uint16_t)((ILI9341_WIDTH - 1) & 0xFF));

    ILI9341_WriteCmd(0x2B);
    ILI9341_WriteData(0x00); ILI9341_WriteData(0x00);
    ILI9341_WriteData((uint16_t)((ILI9341_HEIGHT - 1) >> 8));
    ILI9341_WriteData((uint16_t)((ILI9341_HEIGHT - 1) & 0xFF));

    /* Pixel Format Set (3Ah)：16bit/pixel */
    ILI9341_WriteCmd(0x3A);
    ILI9341_WriteData(0x55);

    /* Sleep Out (11h) */
    ILI9341_WriteCmd(0x11);
    LCD_Delay_ms(150);

    /* Display ON (29h) */
    ILI9341_WriteCmd(0x29);
    LCD_Delay_ms(50);
}

/* ============================================================
 * ILI9341_Init —— 完整初始化
 * ============================================================ */
void ILI9341_Init(void)
{
    ILI9341_GPIO_FSMC_Init();

    /* 硬件复位：低 -> 延时 -> 高 -> 等待稳定 */
    LCD_RST_HIGH();
    LCD_Delay_ms(10);
    LCD_RST_LOW();
    LCD_Delay_ms(50);
    LCD_RST_HIGH();
    LCD_Delay_ms(120);

    ILI9341_RegConfig();

    /* 先填黑底，再开背光，避免上电花屏 */
    ILI9341_FillColor(LCD_COLOR_BLACK);
    LCD_BLK_ON();
}

/* ============================================================
 * ILI9341_SetBacklight —— 背光开关
 * ============================================================ */
void ILI9341_SetBacklight(uint8_t on)
{
    if (on) LCD_BLK_ON();
    else    LCD_BLK_OFF();
}

/* ============================================================
 * ILI9341_FillRect —— 矩形区域填充（x/y 为起点，w/h 为宽高）
 * ============================================================ */
void ILI9341_FillRect(uint16_t x, uint16_t y,
                      uint16_t w, uint16_t h, uint16_t color)
{
    uint32_t i;
    uint32_t total;

    if (w == 0 || h == 0) return;

    /* 设置列地址 0x2A */
    ILI9341_WriteCmd(0x2A);
    ILI9341_WriteData((uint16_t)(x >> 8));
    ILI9341_WriteData((uint16_t)(x & 0xFF));
    ILI9341_WriteData((uint16_t)((x + w - 1) >> 8));
    ILI9341_WriteData((uint16_t)((x + w - 1) & 0xFF));

    /* 设置页地址 0x2B */
    ILI9341_WriteCmd(0x2B);
    ILI9341_WriteData((uint16_t)(y >> 8));
    ILI9341_WriteData((uint16_t)(y & 0xFF));
    ILI9341_WriteData((uint16_t)((y + h - 1) >> 8));
    ILI9341_WriteData((uint16_t)((y + h - 1) & 0xFF));

    /* 写 GRAM 0x2C */
    ILI9341_WriteCmd(0x2C);
    total = (uint32_t)w * h;
    for (i = 0; i < total; i++)
    {
        FSMC_LCD_DATA_ADDR = color;
    }
}

/* ============================================================
 * ILI9341_FillColor —— 全屏单色填充
 * ============================================================ */
void ILI9341_FillColor(uint16_t color)
{
    ILI9341_FillRect(0, 0, ILI9341_WIDTH, ILI9341_HEIGHT, color);
}

/* ============================================================
 * ILI9341_DisplayColorBar —— 8 色色条（点亮/缺色检测）
 * ============================================================ */
void ILI9341_DisplayColorBar(void)
{
    static const uint16_t bar_color[8] = {
        LCD_COLOR_BLACK,   LCD_COLOR_WHITE,  LCD_COLOR_RED,    LCD_COLOR_GREEN,
        LCD_COLOR_BLUE,    LCD_COLOR_CYAN,   LCD_COLOR_MAGENTA, LCD_COLOR_YELLOW
    };
    uint16_t bar_w = ILI9341_WIDTH / 8;
    uint8_t i;

    for (i = 0; i < 8; i++)
    {
        ILI9341_FillRect((uint16_t)(i * bar_w), 0, bar_w,
                         ILI9341_HEIGHT, bar_color[i]);
    }
}

/* ============================================================
 * 5x7 ASCII 点阵字模（列优先：每字节代表一列，bit0=最上一行）
 * 来源：标准 Adafruit glcdfont，仅取 0-9 / A-Z / 空格
 * ============================================================ */
static const uint8_t g_font_num[10][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, /* 0 */
    {0x00,0x42,0x7F,0x40,0x00}, /* 1 */
    {0x42,0x61,0x51,0x49,0x46}, /* 2 */
    {0x21,0x41,0x45,0x4B,0x31}, /* 3 */
    {0x18,0x14,0x12,0x7F,0x10}, /* 4 */
    {0x27,0x45,0x45,0x45,0x39}, /* 5 */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 6 */
    {0x01,0x71,0x09,0x05,0x03}, /* 7 */
    {0x36,0x49,0x49,0x49,0x36}, /* 8 */
    {0x06,0x49,0x49,0x29,0x1E}  /* 9 */
};
static const uint8_t g_font_upper[26][5] = {
    {0x7E,0x11,0x11,0x11,0x7E}, /* A */
    {0x7F,0x49,0x49,0x49,0x36}, /* B */
    {0x3E,0x41,0x41,0x41,0x22}, /* C */
    {0x7F,0x41,0x41,0x22,0x1C}, /* D */
    {0x7F,0x49,0x49,0x49,0x41}, /* E */
    {0x7F,0x09,0x09,0x09,0x01}, /* F */
    {0x3E,0x41,0x49,0x49,0x7A}, /* G */
    {0x7F,0x08,0x08,0x08,0x7F}, /* H */
    {0x00,0x41,0x7F,0x41,0x00}, /* I */
    {0x20,0x40,0x41,0x3F,0x01}, /* J */
    {0x7F,0x08,0x14,0x22,0x41}, /* K */
    {0x7F,0x40,0x40,0x40,0x40}, /* L */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* M */
    {0x7F,0x04,0x08,0x10,0x7F}, /* N */
    {0x3E,0x41,0x41,0x41,0x3E}, /* O */
    {0x7F,0x09,0x09,0x09,0x06}, /* P */
    {0x3E,0x41,0x51,0x21,0x5E}, /* Q */
    {0x7F,0x09,0x19,0x29,0x46}, /* R */
    {0x46,0x49,0x49,0x49,0x31}, /* S */
    {0x01,0x01,0x7F,0x01,0x01}, /* T */
    {0x3F,0x40,0x40,0x40,0x3F}, /* U */
    {0x1F,0x20,0x40,0x20,0x1F}, /* V */
    {0x3F,0x40,0x38,0x40,0x3F}, /* W */
    {0x63,0x14,0x08,0x14,0x63}, /* X */
    {0x07,0x08,0x70,0x08,0x07}, /* Y */
    {0x61,0x51,0x49,0x45,0x43}  /* Z */
};
static const uint8_t g_font_space[5] = {0,0,0,0,0};

/* 常用标点 5x7（列优先，bit0=最上一行）：任务二显示数值/单位需要 */
static const uint8_t g_font_colon[5]    = {0x00,0x36,0x36,0x00,0x00}; /* : */
static const uint8_t g_font_percent[5]  = {0x23,0x13,0x08,0x64,0x62}; /* % */
static const uint8_t g_font_dot[5]      = {0x00,0x00,0x00,0x00,0x30}; /* . */
static const uint8_t g_font_dash[5]     = {0x08,0x08,0x08,0x08,0x08}; /* - */
static const uint8_t g_font_lt[5]       = {0x08,0x14,0x22,0x41,0x00}; /* < */
static const uint8_t g_font_gt[5]       = {0x41,0x22,0x14,0x08,0x00}; /* > */
static const uint8_t g_font_slash[5]    = {0x01,0x02,0x04,0x08,0x10}; /* / */
static const uint8_t g_font_equal[5]    = {0x00,0x3E,0x00,0x3E,0x00}; /* = */

/* 取字符字模：小写按大写显示，未知字符显示空格 */
static const uint8_t *ILI9341_GetGlyph(uint8_t ch)
{
    if (ch >= '0' && ch <= '9') return g_font_num[ch - '0'];
    if (ch >= 'A' && ch <= 'Z') return g_font_upper[ch - 'A'];
    if (ch >= 'a' && ch <= 'z') return g_font_upper[ch - 'a'];
    switch (ch)
    {
        case ':': return g_font_colon;
        case '%': return g_font_percent;
        case '.': return g_font_dot;
        case '-': return g_font_dash;
        case '<': return g_font_lt;
        case '>': return g_font_gt;
        case '/': return g_font_slash;
        case '=': return g_font_equal;
        default:  return g_font_space;
    }
}

/* ============================================================
 * ILI9341_DrawChar —— 在 (x,y) 画一个放大 scale 倍的 5x7 字符
 *   fg/bg 为前景/背景色；字符占 5*scale 宽、7*scale 高
 * ============================================================ */
void ILI9341_DrawChar(uint16_t x, uint16_t y, uint8_t ch,
                      uint16_t fg, uint16_t bg, uint8_t scale)
{
    const uint8_t *glyph = ILI9341_GetGlyph(ch);
    uint8_t col, row, sx, sy;

    if (scale == 0) return;
    if (scale > 20) scale = 20;   /* 防止溢出屏幕 */

    /* 设置 GRAM 窗口：一次设好，之后顺序写像素 */
    ILI9341_WriteCmd(0x2A);
    ILI9341_WriteData((uint16_t)(x >> 8));
    ILI9341_WriteData((uint16_t)(x & 0xFF));
    ILI9341_WriteData((uint16_t)((x + 5U * scale - 1U) >> 8));
    ILI9341_WriteData((uint16_t)((x + 5U * scale - 1U) & 0xFF));

    ILI9341_WriteCmd(0x2B);
    ILI9341_WriteData((uint16_t)(y >> 8));
    ILI9341_WriteData((uint16_t)(y & 0xFF));
    ILI9341_WriteData((uint16_t)((y + 7U * scale - 1U) >> 8));
    ILI9341_WriteData((uint16_t)((y + 7U * scale - 1U) & 0xFF));

    ILI9341_WriteCmd(0x2C);

    /* 按行扫描写入，顺序须与 GRAM 自增一致 */
    for (row = 0; row < 7; row++)
    {
        for (sy = 0; sy < scale; sy++)
        {
            for (col = 0; col < 5; col++)
            {
                uint16_t pixel = (glyph[col] & (uint8_t)(1U << row)) ? fg : bg;
                for (sx = 0; sx < scale; sx++)
                {
                    FSMC_LCD_DATA_ADDR = pixel;
                }
            }
        }
    }
}

/* ============================================================
 * ILI9341_DrawString —— 在 (x,y) 显示字符串，字符间距 1 列*scale
 * ============================================================ */
void ILI9341_DrawString(uint16_t x, uint16_t y, const char *str,
                        uint16_t fg, uint16_t bg, uint8_t scale)
{
    while (*str)
    {
        ILI9341_DrawChar(x, y, (uint8_t)*str, fg, bg, scale);
        x = (uint16_t)(x + 6U * scale);   /* 5 列字宽 + 1 列间隔 */
        str++;
    }
}

/* ============================================================
 * ILI9341_DrawRect —— 画空心矩形边框（4 条 1 像素边）
 * 用于任务二虚拟按键的边框
 * ============================================================ */
void ILI9341_DrawRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                      uint16_t color)
{
    if (w == 0 || h == 0) return;
    ILI9341_FillRect(x, y, w, 1, color);              /* 上边 */
    ILI9341_FillRect(x, (uint16_t)(y + h - 1), w, 1, color); /* 下边 */
    ILI9341_FillRect(x, y, 1, h, color);              /* 左边 */
    ILI9341_FillRect((uint16_t)(x + w - 1), y, 1, h, color); /* 右边 */
}
