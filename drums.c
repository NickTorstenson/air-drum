#include "stm32f4xx_hal.h"
#include "cmsis_os2.h"
#include "drums.h"

volatile uint32_t g_ui_wakes = 0;

void Audio_Thread(void *arg){
	(void)arg; 
	for (;;){
		osDelay(100);
	} 
}
void Sensor_Thread(void *arg) { 
	(void)arg;
	for (;;) {
		osDelay(100); 
	}
}
void LedOff_TimerCallback(void *arg) {
	(void)arg;
	HAL_GPIO_WritePin(GPIOD, GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14, GPIO_PIN_RESET);
}

void UI_Thread(void *arg)
{
    (void)arg;
    for (;;) {
        osThreadFlagsWait(1U << 0, osFlagsWaitAny, osWaitForever);
			  g_ui_wakes++;
        osDelay(20U);
        HAL_GPIO_TogglePin(GPIOD, GPIO_PIN_15);
    }
}
