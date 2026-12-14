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
osMutexId_t g_kit_mutex;

osMessageQueueId_t g_hit_queue;

typedef struct {
		uint8_t active_kit;
		uint32_t total_hits;
} DrumState_t;

volatile DrumStats_t g_stats = {0};

static DrumState_t g_state = {
		.active_kit = 0U,
		.total_hits = 0U,
};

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
			
			uint32_t t0 = Micros_Now();
			
			uint8_t drum_id;
			if (osMessageQueueGet(g_hit_queue, &drum_id, NULL, 0U) == osOK) {
					osMutexAcquire(g_kit_mutex, osWaitForever);
					uint8_t kit = g_state.active_kit;
					osMutexRelease(g_kit_mutex);
				
					if (drum_id < 3U) {
							cur_sample = KIT_SAMPLES[kit][drum_id].data;
							cur_len = KIT_SAMPLES[kit][drum_id].length;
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
		
		uint32_t elapsed_us = Micros_Since(t0);
		if (elapsed_us > g_stats.us_audio_fill_max) {
				g_stats.us_audio_fill_max = elapsed_us;
		}
		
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
			
			// same order
			osMutexAcquire(g_kit_mutex, osWaitForever);
			g_state.total_hits++;
			osMutexRelease(g_kit_mutex);
			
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
        
				osMutexAcquire(g_kit_mutex, osWaitForever);
				g_state.active_kit ^= 1U;
				uint8_t kit = g_state.active_kit;
				osMutexRelease(g_kit_mutex);
				
			HAL_GPIO_WritePin(GPIOD, LED_BLUE, kit ? GPIO_PIN_SET : GPIO_PIN_RESET); // kit0 BLUE LED OFF, kit1 BLUE LED ON
				g_stats.ui_stack_rem = osThreadGetStackSpace(tid_ui);
    }
}
