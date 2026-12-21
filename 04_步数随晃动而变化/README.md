# STM32F103 + DHT11 + MPU6050 + LCD 计步演示

## 功能
1. 读取 DHT11 温湿度，在 LCD 上显示。
2. 读取 MPU6050 三轴加速度，基于合矢量动态基线检测实现计步——晃动开发板即可计步，不强制步态识别。
3. 温湿度、步数、三轴加速度原始数据、实时诊断值统一在 LCD 横屏界面展示。

## 硬件连接
| 模块 | 信号 | 引脚 | 说明 |
|---|---|---|---|
| DHT11 | DATA | PE6 | 单总线，需外接传感器（板上默认未焊） |
| MPU6050 | SCL | PB6 | 软件模拟 IIC 时钟（硬件 IIC 被占用，不使用） |
| MPU6050 | SDA | PB7 | 软件模拟 IIC 数据，内部上拉 |
| MPU6050 | AD0 | GND | 地址 0x68 |
| ILI9341 LCD | FSMC 16 位并口 | RS=PD11, CS=PD7, RD=PD4, WR=PD5, RST=PE1, 背光=PD12(低亮) | 横屏 320×240 |

## 文件说明
- `main.c` — 主程序：初始化、LCD 界面绘制、周期读取与显示刷新
- `bsp_delay.c/.h` — **基于 SysTick 的精确 us/ms 延时**（72MHz，不受编译优化影响，DHT11/IIC 时序关键）
- `bsp_mpu6050.c/.h` — MPU6050 驱动（PB6/PB7 软件模拟 IIC，读 WHO_AM_I、三轴加速度）
- `bsp_step_counter.c/.h` — 计步算法（合矢量动态基线 + 上升沿检测 + 300ms 不应期）
- `bsp_dht11.c/.h` — DHT11 温湿度驱动（PE6，精确时序，带错误码诊断）
- `bsp_ili9341_lcd.c/.h` — ILI9341 驱动 + 5×7 点阵字模

## 计步原理
每 20ms 采样一次加速度，计算合矢量 `A = sqrt(ax²+ay²+az²)`。用低通滤波得到动态基线 base（适应板子任意朝向），当 `dev = |A − base| > 0.12g` 且形成上升沿时计一步，两次计步间隔至少 300ms 防止重复计数。加速度量程 ±2g（16384 LSB/g）。

## 实时诊断（本次新增）
LCD 上新增两行诊断值，方便定位问题：
- `MAG:xxx` — 当前合矢量放大 100 倍，静止时约 `100`（1.00g），晃动时会明显变化
- `DEV:xxx` — 当前偏离基线的量放大 100 倍，晃动时应跳到 `12` 以上
- DHT11 读失败时显示 `DHT E:n` 错误码：1=无响应低 2=无响应高 3=无数据起始 4=数据位超时 5=校验错

## 编译
用 Keil MDK 打开 `Project\RVMDK（uv4）\LCD_MPU6050_Step_Demo.uvprojx`，直接编译下载。已验证全量编译 0 Error / 0 Warning，输出 `Output\LCD_MPU6050_Step.hex`。

## 实机注意
- MPU6050 的 AD0 应接地（地址 0x68）。LCD 界面下方显示 `ID:68 MPU OK` 表示通信正常；若显示 `MPU ERR` 请检查 PB6/PB7 接线与供电。
- DHT11 必须外接（指南者板上默认未焊），DATA 接 PE6，并接好 VCC/GND。读失败时温度/湿度显示 `---`，并显示 `DHT E:n` 错误码，每 2 秒重试。
- 晃动开发板时观察 `MAG`/`DEV` 是否跳动、`STEPS` 是否增加。若 `DEV` 会跳但步数不动，调小 `bsp_step_counter.h` 的 `STEP_DEV_THRESHOLD_G`；若 `DEV` 一直为 0，说明 MPU 数据未更新，检查 IIC 接线。
