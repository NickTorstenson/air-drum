#include "stm32f4xx_hal.h"
#include "cmsis_os2.h"
#include "micros.h"
#include "accel.h"
#include "audio_dac.h"
#include "drums.h"

#define LED_GREEN GPIO_PIN_12
#define LED_ORANGE GPIO_PIN_13
#define LED_RED GPIO_PIN_14
#define LED_BLUE GPIO_PIN_15
#define LED_PORT GPIOD

// Thread flags
#define FLAG_BTN_PRESS    (1U << 0)
#define FLAG_ACCEL_DRDY   (1U << 1)
#define FLAG_DMA_HALF     (1U << 2)
#define FLAG_DMA_FULL     (1U << 3)

// RTOS Handles
osThreadId_t       g_ui_tid;
osThreadId_t       g_sensor_tid;
osThreadId_t       g_audio_tid;
osMessageQueueId_t g_hit_queue;
osMutexId_t        g_kit_mutex;
osTimerId_t        g_led_timer;

static void SystemClock_Config(void);
static void GPIO_EXTI_Init(void);
void Error_Handler(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    SystemCoreClockUpdate();
    Micros_Init();
    GPIO_EXTI_Init();

    // accel and dac placeholders
    //Accel_Init();
    //AudioDAC_Init();

    osKernelInitialize();

    // state mutex
    const osMutexAttr_t mutex_attr = {
        .name      = "kit_mutex",
        .attr_bits = osMutexPrioInherit,
    };
    g_kit_mutex = osMutexNew(&mutex_attr);

    // sound on hit events
    g_hit_queue = osMessageQueueNew(8U, sizeof(uint8_t), NULL);

    // LED flash
    g_led_timer = osTimerNew(LedOff_TimerCallback, osTimerOnce, NULL, NULL);

    //m create threads
    const osThreadAttr_t audio_attr = {
        .name       = "audio",
        .stack_size = 1024U,
        .priority   = osPriorityRealtime,
    };
    const osThreadAttr_t sensor_attr = {
        .name       = "sensor",
        .stack_size = 1024U,
        .priority   = osPriorityHigh,
    };
    const osThreadAttr_t ui_attr = {
        .name       = "ui",
        .stack_size = 512U,
        .priority   = osPriorityNormal,
    };

    g_audio_tid  = osThreadNew(Audio_Thread,  NULL, &audio_attr);
    g_sensor_tid = osThreadNew(Sensor_Thread, NULL, &sensor_attr);
    g_ui_tid     = osThreadNew(UI_Thread,     NULL, &ui_attr);

    osKernelStart();
    for (;;) { }
}

static void GPIO_EXTI_Init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();

    // Color LEDS -blue
    gpio.Pin   = LED_GREEN | LED_ORANGE | LED_RED | LED_BLUE;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &gpio);

    // Blue LED
    gpio.Pin  = GPIO_PIN_0;
    gpio.Mode = GPIO_MODE_IT_RISING;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin  = GPIO_PIN_1;
    gpio.Mode = GPIO_MODE_IT_RISING;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOE, &gpio);

    // Prio 5+
    HAL_NVIC_SetPriority(EXTI0_IRQn, 6, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);

    HAL_NVIC_SetPriority(EXTI1_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(EXTI1_IRQn);
}

void EXTI0_IRQHandler(void)
{
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_0);
}

void EXTI1_IRQHandler(void)
{
    HAL_GPIO_EXTI_IRQHandler(GPIO_PIN_1);
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == GPIO_PIN_0) {
        osThreadFlagsSet(g_ui_tid, FLAG_BTN_PRESS);
    } else if (GPIO_Pin == GPIO_PIN_1) {
        osThreadFlagsSet(g_sensor_tid, FLAG_ACCEL_DRDY);
    }
}
// From Smoother Lab
static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc.HSEState       = RCC_HSE_ON;
    osc.PLL.PLLState   = RCC_PLL_ON;
    osc.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM       = 8;
    osc.PLL.PLLN       = 336;
    osc.PLL.PLLP       = RCC_PLLP_DIV2;
    osc.PLL.PLLQ       = 7;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();

    clk.ClockType      = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                         RCC_CLOCKTYPE_PCLK1  | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV4;
    clk.APB2CLKDivider = RCC_HCLK_DIV2;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK) Error_Handler();
}
// From Smoother Lab
void Error_Handler(void)
{
    __disable_irq();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    HAL_GPIO_WritePin(LED_PORT, LED_RED, GPIO_PIN_SET);
    for (;;) { }
}
