#ifndef DRUMS_H
#define DRUMS_H

#include "cmsis_os2.h"
#include "stm32f4xx_hal.h"
#include <stdint.h>

#define FLAG_BTN_PRESS 0x01U
#define FLAG_ACCEL_DDRY 0x01U

// moved readable name defs here for better legibility
#define LED_GREEN GPIO_PIN_12
#define LED_ORANGE GPIO_PIN_13
#define LED_RED GPIO_PIN_14
#define LED_BLUE GPIO_PIN_15
#define LED_PORT GPIOD

typedef struct {
		int16_t last_x;
		int16_t last_y;
		int16_t last_z;
		uint32_t sensor_stack_rem;
		uint32_t ui_stack_rem;
		uint32_t dma_frames_processed;
		uint32_t audio_stack_rem;
		uint32_t us_audio_fill_max;
} DrumStats_t;

extern osThreadId_t tid_sensor;
extern osThreadId_t tid_ui;
extern volatile DrumStats_t g_stats;
extern osThreadId_t tid_audio;
extern osMessageQueueId_t g_hit_queue;
extern osMutexId_t g_kit_mutex;

void Audio_Thread(void *arg);

// Threads implemented in drums.c
void Sensor_Thread(void *arg);
void UI_Thread(void *arg);

#endif