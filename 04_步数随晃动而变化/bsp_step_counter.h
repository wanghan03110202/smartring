/* ============================================================
 * bsp_step_counter.h —— 基于三轴加速度的简易计步器
 *
 * 原理：计算加速度合矢量 A = sqrt(ax^2+ay^2+az^2)。
 *       用低通滤波得到动态基线 base，当 |A - base| 超过阈值
 *       并形成一次"峰"时计一步；不应期防止一次晃动重复计数。
 *       不强制步态识别，晃动开发板即可计步。
 * ============================================================ */
#ifndef __BSP_STEP_COUNTER_H
#define __BSP_STEP_COUNTER_H

#include "stm32f10x.h"
#include "bsp_mpu6050.h"

/* 计步参数 */
#define STEP_DEV_THRESHOLD_G     0.12f    /* 偏离动态基线超过 0.12g 视为一次晃动 */
#define STEP_REFRACTORY_MS       300U     /* 不应期：两次计步最小间隔（毫秒） */
#define STEP_BASE_ALPHA          0.03f    /* 基线低通系数（越小跟随越慢） */

void    StepCounter_Init(void);
uint8_t StepCounter_Update(const MPU6050_Accel *acc, uint32_t now_ms);
uint32_t StepCounter_Get(void);
void    StepCounter_Reset(void);

/* 诊断接口：实时合矢量与偏离量（单位 g） */
float   StepCounter_GetMag(void);
float   StepCounter_GetDev(void);

#endif /* __BSP_STEP_COUNTER_H */
