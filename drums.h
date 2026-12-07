#ifndef DRUMS_H
#define DRUMS_H

#include "cmsis_os2.h"
#include <stdint.h>

/* Shared RTOS handles defined in main.c */
extern osThreadId_t       g_ui_tid;
extern osThreadId_t       g_sensor_tid;
extern osThreadId_t       g_audio_tid;
extern osMessageQueueId_t g_hit_queue;
extern osMutexId_t        g_kit_mutex;
extern osTimerId_t        g_led_timer;

/* Thread & timer prototypes implemented in drums.c */
void Audio_Thread(void *arg);
void Sensor_Thread(void *arg);
void UI_Thread(void *arg);
void LedOff_TimerCallback(void *arg);

#endif