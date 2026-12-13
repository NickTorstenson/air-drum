#include "drums.h"
#include "stm32f4xx_hal.h"
#include "accel.h"
#include "micros.h"
#include "audio_dac.h"
#include "drum_samples.h"

#define STRIKE_THRESHOLD (-2000) // accel threshold for hit, subject to change
#define REFRACTORY_US 80000U // debounce for the hit

osThreadId_t tid_sensor;
osThreadId_t tid_ui;
osThreadId_t tid_audio;

osMessageQueueId_t g_hit_queue;

volatile DrumStats_t g_stats = {0};

void LED_HitOn(uint8_t drum_id) {
		HAL_GPIO_WritePin(GPIOD, LED_GREEN | LED_ORANGE | LED_RED, GPIO_PIN_RESET);
		if (drum_id == 0U) {
				HAL_GPIO_WritePin(GPIOD, LED_GREEN, GPIO_PIN_SET);
		} else if (drum_id == 1U) {
				HAL_GPIO_WritePin(GPIOD, LED_ORANGE, GPIO_PIN_SET);
		} else {
			HAL_GPIO_WritePin(GPIOD, LED_RED, GPIO_PIN_SET);
		}
}

void Audio_Thread(void *arg){
		(void)arg;
		const int16_t *cur_sample = NULL;
		uint32_t cur_len = 0U;
		uint32_t cur_pos = 0U;
	
		for (;;){
			uint32_t flags = osThreadFlagsWait(FLAG_DMA_HALF | FLAG_DMA_FULL, osFlagsWaitAny, osWaitForever);
			
			uint8_t drum_id;
			if (osMessageQueueGet(g_hit_queue, &drum_id, NULL, 0U) == osOK) {
					if (drum_id < 3U) {
							cur_sample = KIT0_SAMPLES[drum_id].data;
							cur_len = KIT0_SAMPLES[drum_id].length;
							cur_pos = 0U;
					}
			}
			int16_t *dst;
			if (flags & FLAG_DMA_HALF) {
					dst = g_dma_audio_buf;
			} else {
					dst = &g_dma_audio_buf[HALF_BUF_SAMPLES];
		}
		AudioDAC_FillHalfBuffer(dst, &cur_sample, &cur_len, &cur_pos);
		
		g_stats.dma_frames_processed++;
		g_stats.audio_stack_rem = osThreadGetStackSpace(tid_audio);
	} 
}
void Sensor_Thread(void *arg) { 
		(void)arg;
		uint32_t last_hit_us = 0U;
		uint8_t led_active = 0U;
		
	for (;;) {
		osDelay(10U); // osThreadFlasgWait was causing an issue getting the accel working and delay of 10 seemed to remedy that.
		
		int16_t x, y, z;
		Accel_ReadXYZ(&x, &y, &z);
		
		g_stats.last_x = x;
		g_stats.last_y = y;
		g_stats.last_z = z;
		
		uint32_t now = Micros_Now();
		if ((z < STRIKE_THRESHOLD) && (Micros_Since(last_hit_us) > REFRACTORY_US)) {
				last_hit_us = now;
			
			// left: green, flat: orange, right: red; (HOLD WITH CABLE TOWARD YOURSELF)
			uint8_t drum_id; 
			if (x < -4000) {
					drum_id = 0U;
			} else if (x <= 4000) {
					drum_id = 1U;
			} else {
					drum_id = 2U;
			}
			
			osMessageQueuePut(g_hit_queue, &drum_id, 0U, 0U);
			
			LED_HitOn(drum_id);
			led_active = 1U;
		}
		
		if (led_active && (Micros_Since(last_hit_us) >= REFRACTORY_US)) {
				HAL_GPIO_WritePin(GPIOD, LED_GREEN | LED_ORANGE | LED_RED, GPIO_PIN_RESET);
				led_active = 0U;
		}
		
		g_stats.sensor_stack_rem = osThreadGetStackSpace(tid_sensor);
	}
}

void UI_Thread(void *arg)
{
    (void)arg;
    for (;;) {
        osThreadFlagsWait(FLAG_BTN_PRESS, osFlagsWaitAny, osWaitForever);
        osDelay(25U); // Debounce adjusted from 20 -> 25 as it wasnt working well
        HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_15);
				g_stats.ui_stack_rem = osThreadGetStackSpace(tid_ui);
    }
}
