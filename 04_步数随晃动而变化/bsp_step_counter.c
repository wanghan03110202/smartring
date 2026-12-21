/* ============================================================
 * bsp_step_counter.c —— 简易计步器实现（动态基线 + 峰检测）
 *
 * 每 ~20ms 调用一次 StepCounter_Update()：
 *   1) 计算合矢量幅值 A（单位 g）；
 *   2) 用低通滤波得到动态基线 base（适应板子任意朝向，不强依赖 1g）；
 *   3) dev = |A - base|，超过阈值并形成上升沿 -> 计一步；
 *   4) 不应期防止一次晃动被重复计数。
 * ============================================================ */
#include "bsp_step_counter.h"
#include <math.h>

static uint32_t s_steps         = 0;
static uint32_t s_last_step_ms  = 0;
static float    s_base          = 1.0f;   /* 动态基线 */
static uint8_t  s_base_init     = 0;
static uint8_t  s_above         = 0;      /* 上次是否处于超阈值状态 */
static float    s_mag           = 0.0f;   /* 诊断：当前合矢量 */
static float    s_dev           = 0.0f;   /* 诊断：当前偏离量 */

void StepCounter_Init(void)
{
    s_steps = 0;
    s_last_step_ms = 0;
    s_base = 1.0f;
    s_base_init = 0;
    s_above = 0;
    s_mag = 0.0f;
    s_dev = 0.0f;
}

/* 返回 1=本次产生了一步，0=无 */
uint8_t StepCounter_Update(const MPU6050_Accel *acc, uint32_t now_ms)
{
    float lsb_per_g = MPU6050_GetLSBperG();
    float ax_g, ay_g, az_g, magnitude, dev;
    uint8_t stepped = 0;

    ax_g = (float)acc->ax / lsb_per_g;
    ay_g = (float)acc->ay / lsb_per_g;
    az_g = (float)acc->az / lsb_per_g;

    magnitude = sqrtf(ax_g * ax_g + ay_g * ay_g + az_g * az_g);

    /* 动态基线：首次直接取当前值，之后缓慢跟随 */
    if (!s_base_init)
    {
        s_base = magnitude;
        s_base_init = 1;
    }
    else
    {
        s_base += (magnitude - s_base) * STEP_BASE_ALPHA;
    }

    /* 偏离量（取绝对值） */
    dev = magnitude - s_base;
    if (dev < 0.0f) dev = -dev;

    s_mag = magnitude;
    s_dev = dev;

    /* 上升沿检测：从"未超阈值"变为"超阈值"时，若已过不应期则计一步 */
    if (dev > STEP_DEV_THRESHOLD_G)
    {
        if (!s_above && ((now_ms - s_last_step_ms) >= STEP_REFRACTORY_MS))
        {
            s_steps++;
            s_last_step_ms = now_ms;
            stepped = 1;
        }
        s_above = 1;
    }
    else
    {
        s_above = 0;
    }

    return stepped;
}

uint32_t StepCounter_Get(void)
{
    return s_steps;
}

void StepCounter_Reset(void)
{
    StepCounter_Init();
}

float StepCounter_GetMag(void)
{
    return s_mag;
}

float StepCounter_GetDev(void)
{
    return s_dev;
}
