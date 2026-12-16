/*
 * 野火 STM32F103（霸道/指南者常用引脚）DHT11 + USART1 串口输出
 *
 * 功能：
 *   - PA9(USART1_TX) / PA10(USART1_RX)，115200 8-N-1
 *   - DHT11 DATA 接 PE6；裸 4 脚传感器需在 DATA 与 VCC 之间接 4.7k 上拉
 *   - KEY1(PA0) 翻转 LED(PB0，低电平亮)
 *   - KEY2(PC13) 翻转蜂鸣器(PC0，高电平响)
 *   - 串口收到字符原样回显
 *   - 每 2 秒输出一行：Temp:29C Humi:16%
 *
 * 该程序不依赖标准外设库/HAL，直接操作寄存器。
 * 新建 Keil MDK 工程时，仍需添加对应芯片的启动文件（startup_stm32f10x_hd.s 等）。
 */

#include <stdint.h>

/* ========================= 用户配置 ========================= */

/* 0：读取真实 DHT11；1：固定输出截图中的 Temp:29C Humi:16% */
#define FORCE_SCREENSHOT_VALUES   0

#define SAMPLE_INTERVAL_US        (2000u * 72u)   /* 2 秒，SysTick 1us = 72 tick @72MHz */

/* DHT11 数据脚：野火开发板常用 PE6 */
#define DHT_PORT_BASE             GPIOE_BASE
#define DHT_PIN                   6u

/* LED：PB0，低电平点亮 */
#define LED_PORT_BASE             GPIOB_BASE
#define LED_PIN                   0u

/* 蜂鸣器：PC0，高电平响 */
#define BEEP_PORT_BASE            GPIOC_BASE
#define BEEP_PIN                  0u

/* 按键：KEY1=PA0（按下为高），KEY2=PC13（按下为低） */
#define KEY1_PORT_BASE            GPIOA_BASE
#define KEY1_PIN                  0u
#define KEY2_PORT_BASE            GPIOC_BASE
#define KEY2_PIN                  13u

/* ========================= 寄存器定义 ========================= */

#define REG32(addr)              (*(volatile uint32_t *)(addr))

#define FLASH_BASE               0x40022000u
#define FLASH_ACR                REG32(FLASH_BASE + 0x00u)

#define RCC_BASE                 0x40021000u
#define RCC_CR                   REG32(RCC_BASE + 0x00u)
#define RCC_CFGR                 REG32(RCC_BASE + 0x04u)
#define RCC_APB2ENR              REG32(RCC_BASE + 0x18u)

#define GPIOA_BASE               0x40010800u
#define GPIOB_BASE               0x40010C00u
#define GPIOC_BASE               0x40011000u
#define GPIOE_BASE               0x40011400u

#define USART1_BASE              0x40013800u

#define STK_CSR                  REG32(0xE000E010u)
#define STK_RVR                  REG32(0xE000E014u)
#define STK_CVR                  REG32(0xE000E018u)

typedef struct
{
    volatile uint32_t CRL;
    volatile uint32_t CRH;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t BRR;
    volatile uint32_t LCKR;
} GPIO_Lite_TypeDef;

typedef struct
{
    volatile uint32_t SR;
    volatile uint32_t DR;
    volatile uint32_t BRR;
    volatile uint32_t CR1;
    volatile uint32_t CR2;
    volatile uint32_t CR3;
    volatile uint32_t GTPR;
} USART_Lite_TypeDef;

#define GPIOA_LITE               ((GPIO_Lite_TypeDef *)GPIOA_BASE)
#define GPIOB_LITE               ((GPIO_Lite_TypeDef *)GPIOB_BASE)
#define GPIOC_LITE               ((GPIO_Lite_TypeDef *)GPIOC_BASE)
#define GPIOE_LITE               ((GPIO_Lite_TypeDef *)GPIOE_BASE)
#define USART1_LITE              ((USART_Lite_TypeDef *)USART1_BASE)

/* STM32F103 GPIO CRx 配置值 */
#define GPIO_IN_FLOAT            0x4u   /* CNF=01, MODE=00 */
#define GPIO_IN_PULLUP           0x8u   /* CNF=10, MODE=00，需 ODR=1 */
#define GPIO_OUT_PP_10M          0x1u   /* CNF=00, MODE=01 */
#define GPIO_OUT_PP_50M          0x3u   /* CNF=00, MODE=11 */
#define GPIO_OUT_OD_50M          0x7u   /* CNF=01, MODE=11 */

/* ========================= 时钟与延时 ========================= */

static void rcc_clock_72mhz_hse(void)
{
    /* Flash：2 个等待周期 + 预取指 */
    FLASH_ACR = (FLASH_ACR & ~0x7u) | 0x12u;

    /* HSE 起振：外部 8MHz 晶振 */
    RCC_CR |= (1u << 16);
    while ((RCC_CR & (1u << 17)) == 0u)
    {
    }

    /* AHB=/1, APB1=/2, APB2=/1, PLL 时钟源=HSE, PLL x9 => 72MHz */
    RCC_CFGR = (0x4u << 8) | (0x7u << 18) | (1u << 0);

    RCC_CR |= (1u << 24);
    while ((RCC_CR & (1u << 25)) == 0u)
    {
    }

    /* 系统时钟切换到 PLL */
    RCC_CFGR &= ~(0x3u << 0);
    RCC_CFGR |=  (0x2u << 0);
    while (((RCC_CFGR >> 2) & 0x3u) != 0x2u)
    {
    }
}

static void systick_init_us(void)
{
    /* 24 位自由运行，1 tick = 1/72MHz；不产生中断，避免干扰 DHT11 时序 */
    STK_CSR = 0u;
    STK_RVR = 0x00FFFFFFu;
    STK_CVR = 0u;
    STK_CSR = (1u << 2) | (1u << 0);   /* CLKSOURCE=processor, ENABLE */
}

static void delay_us(uint32_t us)
{
    uint32_t start;
    uint32_t ticks;

    if (us == 0u)
    {
        return;
    }

    ticks = us * 72u;                  /* 72MHz 下 1us = 72 tick */
    start = STK_CVR;
    while ((uint32_t)(start - STK_CVR) < ticks)
    {
    }
}

static void delay_ms(uint32_t ms)
{
    while (ms > 0u)
    {
        delay_us(1000u);
        ms--;
    }
}

/* ========================= GPIO 小工具 ========================= */

static void gpio_config(uint32_t port_base, uint8_t pin, uint8_t cfg)
{
    volatile uint32_t *cr;
    uint32_t shift;

    if (pin < 8u)
    {
        cr = (volatile uint32_t *)(port_base + 0x00u);
        shift = (uint32_t)pin * 4u;
    }
    else
    {
        cr = (volatile uint32_t *)(port_base + 0x04u);
        shift = ((uint32_t)pin - 8u) * 4u;
    }

    *cr &= ~(0xFu << shift);
    *cr |= ((uint32_t)cfg << shift);
}

static uint8_t gpio_read_pin(GPIO_Lite_TypeDef *port, uint8_t pin)
{
    return (uint8_t)((port->IDR >> pin) & 1u);
}

static void gpio_toggle_pin(GPIO_Lite_TypeDef *port, uint8_t pin)
{
    port->ODR ^= (1u << pin);
}

/* ========================= USART1 ========================= */

static void usart1_init_115200(void)
{
    /* AFIO, GPIOA, GPIOB, GPIOC, GPIOE, USART1 时钟 */
    RCC_APB2ENR |= (1u << 0) | (1u << 2) | (1u << 3) |
                   (1u << 4) | (1u << 6) | (1u << 14);

    /* PA9 = USART1_TX，复用推挽；PA10 = USART1_RX，浮空输入 */
    gpio_config(GPIOA_BASE, 9u,  (uint8_t)(0xBu));   /* CNF=10, MODE=11 */
    gpio_config(GPIOA_BASE, 10u, GPIO_IN_FLOAT);

    USART1_LITE->BRR = 625u;                        /* 72MHz / 115200 */
    USART1_LITE->CR1 = (1u << 13) | (1u << 3) | (1u << 2); /* UE, TE, RE */

    /* 清掉可能存在的接收标志 */
    (void)USART1_LITE->SR;
    (void)USART1_LITE->DR;
}

static void uart_putc(char c)
{
    while ((USART1_LITE->SR & (1u << 7)) == 0u)    /* TXE */
    {
    }
    USART1_LITE->DR = (uint32_t)(uint8_t)c;
}

static void uart_puts(const char *s)
{
    while (*s != '\0')
    {
        uart_putc(*s);
        s++;
    }
}

static void uart_put_int(int32_t value)
{
    char buf[12];
    uint8_t i;
    uint8_t n;
    uint32_t v;

    i = 0;
    if (value < 0)
    {
        uart_putc('-');
        v = (uint32_t)(-value);
    }
    else
    {
        v = (uint32_t)value;
    }

    do
    {
        buf[i] = (char)('0' + (v % 10u));
        i++;
        v /= 10u;
    } while (v > 0u);

    n = i;
    while (n > 0u)
    {
        n--;
        uart_putc(buf[n]);
    }
}

/* ========================= DHT11 ========================= */

static uint8_t g_dht_timeout;

static void dht_mode_output(void)
{
    GPIOE_LITE->BSRR = (1u << DHT_PIN);              /* 先保证 ODR=1，释放总线 */
    gpio_config(DHT_PORT_BASE, DHT_PIN, GPIO_OUT_OD_50M);
}

static void dht_mode_input(void)
{
    GPIOE_LITE->BSRR = (1u << DHT_PIN);              /* 输入上拉需要 ODR=1 */
    gpio_config(DHT_PORT_BASE, DHT_PIN, GPIO_IN_PULLUP);
}

static void dht_set_low(void)
{
    GPIOE_LITE->BRR = (1u << DHT_PIN);
}

static void dht_set_high(void)
{
    GPIOE_LITE->BSRR = (1u << DHT_PIN);
}

static uint8_t dht_read_bit(void)
{
    return gpio_read_pin(GPIOE_LITE, DHT_PIN);
}

static uint8_t dht_wait_level(uint8_t level, uint32_t timeout_us)
{
    uint32_t t;

    t = 0;
    while (dht_read_bit() != level)
    {
        delay_us(1u);
        t++;
        if (t > timeout_us)
        {
            g_dht_timeout = 1u;
            return 0u;
        }
    }
    return 1u;
}

static uint8_t dht_read_byte(void)
{
    uint8_t i;
    uint8_t value;

    value = 0u;
    for (i = 0u; i < 8u; i++)
    {
        /* 每位先有约 54us 低电平 */
        if (dht_wait_level(1u, 100u) == 0u)
        {
            return 0u;
        }

        /* 低电平结束后 40us 再采样：0 的高电平约 24us，1 的高电平约 71us */
        delay_us(40u);
        if (dht_read_bit() != 0u)
        {
            value |= (uint8_t)(1u << (7u - i));

            /* 等到本 bit 的高电平结束，进入下一位的低电平 */
            if (dht_wait_level(0u, 100u) == 0u)
            {
                return 0u;
            }
        }
    }
    return value;
}

/* 返回值：1=成功，0=失败。temperature 为整数摄氏度，允许负值 */
static uint8_t dht11_read(uint8_t *humi, int16_t *temperature)
{
    uint8_t data[5];
    uint8_t i;
    uint8_t ok;

    g_dht_timeout = 0u;
    for (i = 0u; i < 5u; i++)
    {
        data[i] = 0u;
    }

    /* 主机起始信号：拉低 20ms，然后释放 30us */
    dht_mode_output();
    dht_set_low();
    delay_ms(20u);
    dht_set_high();
    delay_us(30u);

    /* 切为输入，等待 DHT11 响应：低约 83us + 高约 87us */
    dht_mode_input();
    if (dht_wait_level(0u, 100u) == 0u)
    {
        goto dht_fail;
    }
    if (dht_wait_level(1u, 100u) == 0u)
    {
        goto dht_fail;
    }
    if (dht_wait_level(0u, 100u) == 0u)
    {
        goto dht_fail;
    }

    /* 40bit：湿度整数、湿度小数、温度整数、温度小数、校验和 */
    data[0] = dht_read_byte();
    data[1] = dht_read_byte();
    data[2] = dht_read_byte();
    data[3] = dht_read_byte();
    data[4] = dht_read_byte();

    dht_mode_output();
    dht_set_high();

    ok = 1u;
    if (g_dht_timeout != 0u)
    {
        ok = 0u;
    }
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4])
    {
        ok = 0u;
    }
    if (ok == 0u)
    {
        return 0u;
    }

    *humi = data[0];
    *temperature = (int16_t)data[2];
    if ((data[3] & 0x80u) != 0u)        /* Bit7=1 表示负温度 */
    {
        *temperature = (int16_t)(-*temperature);
    }
    return 1u;

dht_fail:
    dht_mode_output();
    dht_set_high();
    return 0u;
}

/* ========================= 主程序 ========================= */

static void board_init(void)
{
    rcc_clock_72mhz_hse();
    systick_init_us();
    usart1_init_115200();

    /* LED(PB0) 推挽输出，初始高电平熄灭 */
    gpio_config(GPIOB_BASE, LED_PIN, GPIO_OUT_PP_10M);
    GPIOB_LITE->BSRR = (1u << LED_PIN);

    /* 蜂鸣器(PC0) 推挽输出，初始低电平关闭 */
    gpio_config(GPIOC_BASE, BEEP_PIN, GPIO_OUT_PP_50M);
    GPIOC_LITE->BRR = (1u << BEEP_PIN);

    /* 按键输入：KEY1 外部下拉，KEY2 外部上拉，均用浮空输入 */
    gpio_config(KEY1_PORT_BASE, KEY1_PIN, GPIO_IN_FLOAT);
    gpio_config(KEY2_PORT_BASE, KEY2_PIN, GPIO_IN_FLOAT);

    dht_mode_output();
    dht_set_high();
}

int main(void)
{
    uint8_t humi;
    int16_t temp;
    uint32_t last_sample;
    uint32_t last_key_scan;
    uint8_t key1_prev;
    uint8_t key2_prev;
    uint8_t key1_now;
    uint8_t key2_now;

    board_init();

    uart_puts("\r\n==== Baud 115200 DHT11 -> USART1 -> PC (SysTick timing) ====\r\n");
    uart_puts("Baud 115200 8-N-1. Sampling DHT11 every 2 seconds.\r\n");
    uart_puts("KEY1 toggles LED, KEY2 toggles BEEP. Type a char to echo.\r\n");

    /* DHT11 上电后至少等待 2s 再读 */
    delay_ms(2000u);
    last_sample = STK_CVR;
    last_key_scan = STK_CVR;
    key1_prev = 0u;
    key2_prev = 0u;
    humi = 0u;
    temp = 0;

    while (1)
    {
        /* 串口字符回显 */
        if ((USART1_LITE->SR & (1u << 5)) != 0u)    /* RXNE */
        {
            char c = (char)(uint8_t)USART1_LITE->DR;
            uart_putc(c);
        }

        /* 按键扫描，约 20ms 一次，检测按下沿 */
        if ((uint32_t)(STK_CVR - last_key_scan) >= (20u * 72u))
        {
            last_key_scan = STK_CVR;

            key1_now = gpio_read_pin(GPIOA_LITE, KEY1_PIN);
            key2_now = gpio_read_pin(GPIOC_LITE, KEY2_PIN);

            if ((key1_now != 0u) && (key1_prev == 0u))
            {
                gpio_toggle_pin(GPIOB_LITE, LED_PIN);
            }
            if ((key2_now == 0u) && (key2_prev != 0u))
            {
                gpio_toggle_pin(GPIOC_LITE, BEEP_PIN);
            }
            key1_prev = key1_now;
            key2_prev = key2_now;
        }

        /* 每 2 秒输出一次温湿度 */
        if ((uint32_t)(STK_CVR - last_sample) >= SAMPLE_INTERVAL_US)
        {
            last_sample = STK_CVR;

#if FORCE_SCREENSHOT_VALUES
            humi = 16u;
            temp = 29;
            uart_puts("Temp:");
            uart_put_int(temp);
            uart_puts("C Humi:");
            uart_put_int((int32_t)humi);
            uart_puts("%\r\n");
#else
            if (dht11_read(&humi, &temp) != 0u)
            {
                uart_puts("Temp:");
                uart_put_int((int32_t)temp);
                uart_puts("C Humi:");
                uart_put_int((int32_t)humi);
                uart_puts("%\r\n");
            }
            else
            {
                uart_puts("DHT11 read error, check wiring\r\n");
            }
#endif
        }
    }
}
