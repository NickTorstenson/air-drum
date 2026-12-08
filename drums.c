#include "drums.h"
#include "stm32f4xx_hal.h"
#include "cmsis_os2.h"
#include "accel.h"

osThreadId_t tid_sensor;
osThreadId_t tid_ui;

volatile DrumStats_t g_stats = {0};

void Audio_Thread(void *arg){
	(void)arg; 
	for (;;){
		osDelay(100);
	} 
}
void Sensor_Thread(void *arg) { 
  (void)arg;
		
	for (;;) {
		osDelay(10U); // osThreadFlasgWait was causing an issue getting the accel working and delay of 10 seemed to remedy that.
		
		int16_t x, y, z;
		Accel_ReadXYZ(&x, &y, &z);
		
		g_stats.last_x = x;
		g_stats.last_y = y;
		g_stats.last_z = z;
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
