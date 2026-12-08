#include "drums.h"
#include "stm32f4xx_hal.h"
#include "accel.h"
#include "micros.h"

#define STRIKE_THRESHOLD (-12000) // accel threshold for hit, subject to change
#define REFRACTORY_US 80000U // debounce for the hit

osThreadId_t tid_sensor;
osThreadId_t tid_ui;
osTimerId_t g_led_timer;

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

void LedOff_TimerCallback(void *arg) {
		(void)arg;
		HAL_GPIO_WritePin(GPIOD, LED_GREEN | LED_ORANGE | LED_RED, GPIO_PIN_RESET);
}

void Audio_Thread(void *arg){
	(void)arg; 
	for (;;){
		osDelay(100);
	} 
}
void Sensor_Thread(void *arg) { 
  (void)arg;
	uint32_t last_hit_us = 0U;
		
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
			LED_HitOn(drum_id);
			osTimerStart(g_led_timer, 80U); // light the LED for 80ms on hit detect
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
