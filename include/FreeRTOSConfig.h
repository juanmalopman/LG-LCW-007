#pragma once

// FreeRTOS is only here because Realtek's Wi-Fi library can't run without it.
// The values are the ones of Realtek's SDK, except for the tickless idle, which is off.
// The C99 files in vendor/realtek also include this header: only plain C and #define in here.

//
// DEPENDENCIES
//

#include <stdint.h>

//
// GLOBAL VARIABLES
//

extern uint32_t SystemCoreClock; /* CPU clock in Hz, measured by Realtek's start-up code. */

//
// CONFIGURATION CONSTANTS
//

// Scheduler
#define configUSE_PREEMPTION                         1
#define configIDLE_SHOULD_YIELD                      0
#define configUSE_TICKLESS_IDLE                      0       /* Never sleep: the client has to answer the A/C within 0.3 s. */
#define configCPU_CLOCK_HZ                           ( SystemCoreClock )
#define configTICK_RATE_HZ                           ( ( uint32_t ) 1000 ) /* 1 tick = 1 ms, tick.c relies on it. */
#define configUSE_16_BIT_TICKS                       0
#define configMAX_PRIORITIES                         ( 11 )
#define PRIORITIE_OFFSET                             ( 4 )   /* Realtek's own setting: raises the priority of the Wi-Fi library's tasks. */

// Memory
#define configTOTAL_HEAP_SIZE                        ( ( size_t ) ( 45 * 1024 ) )
#define configMINIMAL_STACK_SIZE                     ( ( unsigned short ) 70 ) /* In words of 4 bytes, like every stack size in FreeRTOS. */
#define configCHECK_FOR_STACK_OVERFLOW               2
#define configMAX_TASK_NAME_LEN                      ( 10 )

// What the Wi-Fi library uses
#define configUSE_MUTEXES                            1
#define configUSE_RECURSIVE_MUTEXES                  1
#define configUSE_COUNTING_SEMAPHORES                1
#define configUSE_TIMERS                             1
#define configTIMER_TASK_PRIORITY                    ( 1 )
#define configTIMER_QUEUE_LENGTH                     ( 42 )
#define configTIMER_TASK_STACK_DEPTH                 ( 512 )
#define configUSE_WAKELOCK_PMU                       1       /* Realtek's own setting: the library may ask to stay awake. */

// What nobody uses
#define configUSE_IDLE_HOOK                          1       /* Empty function in Realtek's port.c. */
#define configUSE_TICK_HOOK                          0
#define configUSE_CO_ROUTINES                        1
#define configMAX_CO_ROUTINE_PRIORITIES              ( 2 )
#define configUSE_ALTERNATIVE_API                    0
#define configUSE_TRACE_FACILITY                     0
#define configGENERATE_RUN_TIME_STATS                0
#define configQUEUE_REGISTRY_SIZE                    0

// Functions of FreeRTOS to include
#define INCLUDE_vTaskPrioritySet                     1
#define INCLUDE_uxTaskPriorityGet                    1
#define INCLUDE_vTaskDelete                          1
#define INCLUDE_vTaskSuspend                         1
#define INCLUDE_vTaskDelayUntil                      1
#define INCLUDE_vTaskDelay                           1
#define INCLUDE_pcTaskGetTaskName                    1
#define INCLUDE_xTimerPendFunctionCall               1
#define INCLUDE_uxTaskGetStackHighWaterMark          1       /* The only one that isn't in Realtek's SDK. main.c logs what it returns. */

// Interrupt priorities. The chip uses the upper 4 bits: 0 is the most urgent, 15 the least.
#define configPRIO_BITS                              4
#define configLIBRARY_LOWEST_INTERRUPT_PRIORITY      15      /* For FreeRTOS itself. */
#define configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY 5       /* Interrupts from 0 to 4 must never call FreeRTOS. */
#define configKERNEL_INTERRUPT_PRIORITY              ( configLIBRARY_LOWEST_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
#define configMAX_SYSCALL_INTERRUPT_PRIORITY         ( configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY << ( 8 - configPRIO_BITS ) )
