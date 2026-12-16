#ifndef __TASK_CONFIG_H
#define __TASK_CONFIG_H

#include "FreeRTOS.h"
#include "task.h"

/*
 * ============================================================
 *  任务公共配置
 * ------------------------------------------------------------
 *  调度模型：主任务(Master) + 5 个子任务(Child)
 *  主任务通过 vTaskResume / vTaskSuspend 逐个调度子任务，
 *  每个子任务获得 10ms 的时间片（time slice）。
 *
 *  configTICK_RATE_HZ = 1000，即 1 tick = 1ms，
 *  所以 10ms = 10 ticks（TASK_SLICE_TICKS）。
 * ============================================================
 */

/* ---------- 时间片参数 ---------- */
#define TASK_TIME_SLICE_MS      10                       /* 每个子任务的时间片：10ms */
#define TASK_SLICE_TICKS        (TASK_TIME_SLICE_MS)     /* 系统节拍 1ms -> 10 ticks */

/* ---------- 任务优先级 ----------
 * 说明：子任务优先级高于主任务，采用“协作式”调度：
 *   主任务 vTaskResume 某子任务 -> 该子任务立即运行，用满自己的
 *   10ms 时间片后主动 vTaskSuspend(NULL) 挂起自己 ->
 *   CPU 交还主任务，主任务再调度下一个。
 * 这样既实现了“主任务按时间分配控制子任务”，又不会因为
 * 主任务在 10ms 到点时强制挂起而打断 DHT11 的严格单总线时序。
 */
#define PRIO_MASTER             3
#define PRIO_CHILD              4

/* ---------- 任务栈深度（字，不是字节） ---------- */
#define STACK_MASTER            256
#define STACK_DHT11             256
#define STACK_TRAFFIC           128
#define STACK_BEEP              128
#define STACK_KEY               128
#define STACK_USART             256

/* ---------- 任务句柄（全局，供主任务调度使用） ---------- */
extern TaskHandle_t g_hMaster;
extern TaskHandle_t g_hDHT11;
extern TaskHandle_t g_hTraffic;
extern TaskHandle_t g_hBeep;
extern TaskHandle_t g_hKey;
extern TaskHandle_t g_hUsart;

/* ---------- 任务入口函数声明 ---------- */
void vMasterTask   (void *pvParameters);
void vDHT11Task    (void *pvParameters);
void vTrafficTask  (void *pvParameters);
void vBeepTask     (void *pvParameters);
void vKeyTask      (void *pvParameters);
void vUsartTask    (void *pvParameters);

#endif /* __TASK_CONFIG_H */
