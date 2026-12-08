#ifndef DRUMS_H
#define DRUMS_H

#include "cmsis_os2.h"
#include "stm32f4xx_hal.h"
#include <stdint.h>

#define FLAG_BTN_PRESS 0x01U
#define FLAG_ACCEL_DDRY 0x01U

typedef struct {
		int16_t last_x;
		int16_t last_y;
		int16_t last_z;
		uint32_t sensor_stack_rem;
		uint32_t ui_stack_rem;
} DrumStats_t;

extern osThreadId_t tid_sensor;
extern osThreadId_t tid_ui;
extern volatile DrumStats_t g_stats;

// Threads implemented in drums.c
void Sensor_Thread(void *arg);
void UI_Thread(void *arg);

#endif