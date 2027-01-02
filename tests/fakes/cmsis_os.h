/*
 * Host stand-in for the CMSIS-RTOS v1 API (cmsis_os.h) on FreeRTOS, as far
 * as the firmware uses it. Threads are recorded when created; osKernelStart()
 * runs the one fake_rtos.run_thread names, on the caller's stack. Firmware
 * threads loop forever, so a test ends one from osDelay() or osThreadYield()
 * (see fake_rtos.step_limit).
 */
#ifndef FAKE_CMSIS_OS_H
#define FAKE_CMSIS_OS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { osPriorityIdle = -3, osPriorityNormal = 0 } osPriority;
typedef enum { osOK = 0 } osStatus;
typedef void (*os_pthread)(void const *argument);
typedef struct {
    const char *name;
    os_pthread pthread;
    osPriority tpriority;
    uint32_t instances;
    uint32_t stacksize;
} osThreadDef_t;
typedef const osThreadDef_t *osThreadId;

#define osThreadDef(name, thread, priority, instances, stacksz)                                                        \
    const osThreadDef_t os_thread_def_##name = {#name, (thread), (priority), (instances), (stacksz)}
#define osThread(name) (&os_thread_def_##name)

osThreadId osThreadCreate(const osThreadDef_t *thread_def, void *argument);
osStatus osKernelStart(void);
osStatus osThreadYield(void);
osStatus osDelay(uint32_t millisec);
void osSystickHandler(void);

#define FAKE_MAX_THREADS 4

typedef struct {
    /* Copies of the created threads' definitions (the firmware's own live
       on the stack of the function that created them). */
    osThreadDef_t threads[FAKE_MAX_THREADS];
    void *arguments[FAKE_MAX_THREADS];
    int thread_count;
    /* Index of the thread osKernelStart() runs; -1: none. */
    int run_thread;
    int kernel_started;
    int yields;
    int delays;
    uint32_t delayed_ms;
    int systicks;
    /* Called on every yield or delay, after it is counted. */
    void (*on_step)(void);
    /* After this many yields and delays, at_step_limit is called; it must
       exit(). 0: no limit. */
    int step_limit;
    void (*at_step_limit)(void);
} fake_rtos_t;

/* What the fake scheduler has recorded since fake_hal_reset(). */
fake_rtos_t *fake_rtos_state(void);

#ifdef __cplusplus
}

/** The fake scheduler's record, for C++ tests. */
inline fake_rtos_t &fake_rtos() { return *fake_rtos_state(); }
#endif

#endif
