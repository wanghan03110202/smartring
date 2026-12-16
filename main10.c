/*
 * ============================================================
 *  main.c —— FreeRTOS 主任务 + 5 个子任务（时间片调度演示）
 * ------------------------------------------------------------
 *  平台：野火“指南者” STM32F103（标准库）
 *  功能：
 *    1. 初始化各外设（串口、DHT11、红绿灯、蜂鸣器、按键）；
 *    2. 创建“主任务” vMasterTask；
 *    3. 主任务再创建并调度 5 个子任务，每个分配 10ms 时间片：
 *         DHT11 / 红绿灯 / 蜂鸣器 / 按键 / 串口
 * ============================================================
 */

#include "stm32f10x.h"
#include "FreeRTOS.h"
#include "task.h"

#include "task_config.h"   /* 任务配置与入口声明 */
#include "usart.h"
#include "dht11.h"
#include "traffic_light.h"
#include "beep.h"
#include "key.h"

/* 主任务句柄在 task_master.c 中定义，这里extern 声明（可选，仅作示例） */

int main(void)
{
    /* ---------- 1. 外设初始化 ---------- */
    USART_Init_Config(DEBUG_USART_BAUDRATE);   /* 串口 115200，printf 已重定向 */
    DHT11_Init();                               /* 温湿度传感器 */
    TL_Init();                                  /* 红绿灯 */
    BEEP_Init();                                /* 蜂鸣器 */
    KEY_Init();                                 /* 按键 */

    /* ---------- 2. 创建主任务（由它负责创建并调度 5 个子任务） ---------- */
    xTaskCreate(vMasterTask,
                "Master",
                STACK_MASTER,
                NULL,
                PRIO_MASTER,
                &g_hMaster);

    /* ---------- 3. 启动调度器 ---------- */
    vTaskStartScheduler();

    /* 调度器启动失败才会运行到这里 */
    while (1)
    {
    }
}

/* ---------------- 内存管理钩子（heap_x.c 需要） ---------------- */
void vApplicationMallocFailedHook(void)
{
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}

void vApplicationStackOverflowHook(TaskHandle_t xTask, char *pcTaskName)
{
    (void)xTask;
    (void)pcTaskName;
    taskDISABLE_INTERRUPTS();
    for (;;)
    {
    }
}
