#include "main.h"
#include "led_drv.h"

#include "FreeRTOS.h"
#include "task.h"

void vApplicationGetIdleTaskMemory(StaticTask_t **tcb, StackType_t **stack, uint32_t *stack_size)
{
    static StaticTask_t idle_tcb;
    static StackType_t  idle_stack[configMINIMAL_STACK_SIZE];

    *tcb        = &idle_tcb;
    *stack      = idle_stack;
    *stack_size = configMINIMAL_STACK_SIZE;
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;

    taskDISABLE_INTERRUPTS();
    led_all_off();
    led_set(LED_RED, true);

    for (;;)
    {
    }
}

void HAL_Delay(uint32_t delay_ms)
{
    uint32_t start;

    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        vTaskDelay(pdMS_TO_TICKS(delay_ms) + 1u);
        return;
    }

    start = HAL_GetTick();

    while ((HAL_GetTick() - start) < (delay_ms + 1u))
    {
    }
}
