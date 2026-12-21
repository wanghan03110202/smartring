/* ============================================================
 * bsp_mpu6050.h —— MPU6050 三轴加速度计（软件模拟 IIC）
 *
 * 引脚（按用户要求，硬件 IIC 被占用，改用普通 GPIO 模拟）：
 *   SCL = PB6
 *   SDA = PB7
 *
 * 不加外部上拉时利用 GPIO 内部上拉；MPU6050 器件地址 0x68（AD0=0）。
 * ============================================================ */
#ifndef __BSP_MPU6050_H
#define __BSP_MPU6050_H

#include "stm32f10x.h"

/* 加速度量程配置：ACCEL_CONFIG 寄存器 FS_SEL 位 */
#define MPU6050_ACCEL_FS_2G      0U   /* ±2g  -> 16384 LSB/g */
#define MPU6050_ACCEL_FS_4G      1U   /* ±4g  -> 8192  LSB/g */
#define MPU6050_ACCEL_FS_8G      2U   /* ±8g  -> 4096  LSB/g */
#define MPU6050_ACCEL_FS_16G     3U   /* ±16g -> 2048  LSB/g */

/* 每 g 对应的 LSB 数（用于计步阈值换算） */
#define MPU6050_LSB_PER_G_2G     16384.0f
#define MPU6050_LSB_PER_G_4G      8192.0f
#define MPU6050_LSB_PER_G_8G      4096.0f
#define MPU6050_LSB_PER_G_16G     2048.0f

typedef struct
{
    int16_t ax;      /* X 轴加速度原始值 */
    int16_t ay;      /* Y 轴加速度原始值 */
    int16_t az;      /* Z 轴加速度原始值 */
} MPU6050_Accel;

void    MPU6050_Init(void);
uint8_t MPU6050_ReadID(void);                    /* 读 WHO_AM_I，正常应返回 0x68 */
void    MPU6050_ReadAccel(MPU6050_Accel *acc);   /* 读取三轴加速度原始值 */
float   MPU6050_GetLSBperG(void);                /* 返回当前量程的 LSB/g */

#endif /* __BSP_MPU6050_H */
