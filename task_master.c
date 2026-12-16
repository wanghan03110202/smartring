#include "task_config.h"
#include "usart.h"

/* 任务句柄定义 */
TaskHandle_t g_hMaster;
TaskHandle_t g_hDHT11;
TaskHandle_t g_hTraffic;
TaskHandle_t g_hBeep;
TaskHandle_t g_hKey;
TaskHandle_t g_hUsart;

/* 子任务句柄数组，便于轮询调度 */
static TaskHandle_t ChildTasks[5];

/*
 * ============================================================
 *  主任务（调度器）
 * ------------------------------------------------------------
 *  职责：
 *   1. 创建 5 个子任务，并让它们一开始处于挂起态；
 *   2. 按“时间片轮询”方式逐个恢复子任务运行，每个分配 10ms；
 *   3. 10ms 到点后挂起当前子任务，切换到下一个，循环往复。
 *
 *  时间分配关系（一个调度周期 = 5 × 10ms = 50ms）：
 *     DHT11(10ms) -> 红绿灯(10ms) -> 蜂鸣器(10ms)
 *     -> 按键(10ms) -> 串口(10ms) -> 回到 DHT11 ...
 * ============================================================
 */
void vMasterTask(void *pvParameters)
{
    uint8_t i;

    /* ---------- 1. 创建 5 个子任务（优先级高于本任务） ----------
     * 子任务入口第一件事就是 vTaskSuspend(NULL) 自我挂起，
     * 因此创建后 CPU 立即回到主任务，由主任务统一调度。
     */
    xTaskCreate(vDHT11Task,   "DHT11",   STACK_DHT11,   NULL, PRIO_CHILD, &g_hDHT11);
    xTaskCreate(vTrafficTask, "Traffic", STACK_TRAFFIC, NULL, PRIO_CHILD, &g_hTraffic);
    xTaskCreate(vBeepTask,    "Beep",    STACK_BEEP,    NULL, PRIO_CHILD, &g_hBeep);
    xTaskCreate(vKeyTask,     "Key",     STACK_KEY,     NULL, PRIO_CHILD, &g_hKey);
    xTaskCreate(vUsartTask,   "Usart",   STACK_USART,   NULL, PRIO_CHILD, &g_hUsart);

    ChildTasks[0] = g_hDHT11;
    ChildTasks[1] = g_hTraffic;
    ChildTasks[2] = g_hBeep;
    ChildTasks[3] = g_hKey;
    ChildTasks[4] = g_hUsart;

    /* 上电提示 */
    USART_SendString(DEBUG_USART, "\r\n[Master] FreeRTOS scheduler start.\r\n");
    USART_SendString(DEBUG_USART, "[Master] Time slice = 10ms per child task.\r\n");

    /* ---------- 2. 时间片轮询调度 ---------- */
    while (1)
    {
        for (i = 0; i < 5; i++)
        {
            /* 恢复子任务 i：由于子任务优先级更高，会立即抢占本任务运行 */
            vTaskResume(ChildTasks[i]);

            /*
             * 给该子任务分配 10ms 时间片。
             * 期间子任务运行自己的逻辑；子任务用满时间片后会主动
             * vTaskSuspend(NULL) 自我挂起，把 CPU 交还本任务。
             */
            vTaskDelay(pdMS_TO_TICKS(TASK_TIME_SLICE_MS));

            /*
             * 时间片到点，确保子任务被挂起。
             * 若子任务已自我挂起，此调用无副作用。
             */
            vTaskSuspend(ChildTasks[i]);
        }
    }
}
