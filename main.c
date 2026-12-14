#include "stm32f4xx_hal.h"
#include "cmsis_os2.h"
#include "micros.h"
#include "accel.h"
#include "drums.h"
#include "audio_dac.h"

// Thread flags
#define FLAG_ACCEL_DRDY   (1U << 1)
#define FLAG_DMA_HALF     (1U << 2)
#define FLAG_DMA_FULL     (1U << 3)

SPI_HandleTypeDef hspi1;
I2C_HandleTypeDef hi2c1;
I2S_HandleTypeDef hi2s3;
DMA_HandleTypeDef hdma_spi3_tx;

static void SystemClock_Config(void);
static void GPIO_EXTI_Init(void);
void Error_Handler(void);
static void MX_SPI1_Init(void);
static void MX_DMA_Init(void);
static void MX_I2C1_Init(void);
static void MX_I2S3_Init(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    SystemCoreClockUpdate();
    Micros_Init();
    GPIO_EXTI_Init();
		MX_SPI1_Init();
	
		MX_DMA_Init();
		MX_I2C1_Init();
		MX_I2S3_Init();
		AudioDAC_Init();
	
		HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 5, 0);
		HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);
	
		if (!Accel_Init()) {
				Error_Handler(); // red led if accel doesnt init properly
		}

    osKernelInitialize();
		
		g_hit_queue = osMessageQueueNew(8U, sizeof(uint8_t), NULL);
		
    const osThreadAttr_t sensor_attr = {
        .name       = "Sensor_Thread",
        .stack_size = 1024U,
        .priority   = osPriorityHigh,
    };
    const osThreadAttr_t ui_attr = {
        .name       = "UI_Thread",
        .stack_size = 512U,
        .priority   = osPriorityNormal,
    };
		const osThreadAttr_t audio_attr = {
				.name = "Audio_Thread",
				.stack_size = 1024U,
				.priority = osPriorityRealtime,
		};
		const osMutexAttr_t kit_mutex_attr = {
				.name = "KitMutex",
				.attr_bits = osMutexPrioInherit
		};
		
		g_kit_mutex = osMutexNew(&kit_mutex_attr);
		g_hit_queue = osMessageQueueNew(8U, sizeof(uint8_t), NULL);
		
    tid_sensor = osThreadNew(Sensor_Thread, NULL, &sensor_attr);
    tid_ui = osThreadNew(UI_Thread, NULL, &ui_attr);
		tid_audio = osThreadNew(Audio_Thread, NULL, &audio_attr);
		
		if (osKernelGetState() == osKernelReady) {
				osKernelStart();
		}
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

    // Blue LED BTN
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

void DMA1_Stream5_IRQHandler(void) {
		HAL_DMA_IRQHandler(&hdma_spi3_tx);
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
        osThreadFlagsSet(tid_ui, FLAG_BTN_PRESS);
    } else if (GPIO_Pin == GPIO_PIN_1) {
        osThreadFlagsSet(tid_sensor, FLAG_ACCEL_DRDY);
    }
}

static void MX_SPI1_Init(void) {
	GPIO_InitTypeDef gpio = {0};
	
	__HAL_RCC_SPI1_CLK_ENABLE();
	__HAL_RCC_GPIOA_CLK_ENABLE();
	__HAL_RCC_GPIOE_CLK_ENABLE();
	
	gpio.Pin = GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
	gpio.Mode = GPIO_MODE_AF_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
	gpio.Alternate = GPIO_AF5_SPI1;
	HAL_GPIO_Init(GPIOA, &gpio);
	
	HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_SET);
	gpio.Pin = GPIO_PIN_3;
	gpio.Mode = GPIO_MODE_OUTPUT_PP;
	gpio.Pull = GPIO_NOPULL;
	gpio.Speed = GPIO_SPEED_FREQ_LOW;
	HAL_GPIO_Init(GPIOE, &gpio);
	
	hspi1.Instance = SPI1;
	hspi1.Init.Mode = SPI_MODE_MASTER;
	hspi1.Init.Direction = SPI_DIRECTION_2LINES;
	hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
	hspi1.Init.CLKPolarity = SPI_POLARITY_HIGH;
	hspi1.Init.CLKPhase = SPI_PHASE_2EDGE;
	hspi1.Init.NSS = SPI_NSS_SOFT;
	hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
	hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
	hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
	hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
	
	if (HAL_SPI_Init(&hspi1) != HAL_OK) {
			Error_Handler();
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

static void MX_DMA_Init(void) {
		__HAL_RCC_DMA1_CLK_ENABLE();
}

static void MX_I2C1_Init(void) {
		GPIO_InitTypeDef gpio = {0};
		
		__HAL_RCC_I2C1_CLK_ENABLE();
		__HAL_RCC_GPIOB_CLK_ENABLE();
		__HAL_RCC_GPIOD_CLK_ENABLE();
		
		// PD4 -> CS43l22 rst
		HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
		gpio.Pin = GPIO_PIN_4;
		gpio.Mode = GPIO_MODE_OUTPUT_PP;
		gpio.Pull = GPIO_NOPULL;
		gpio.Speed = GPIO_SPEED_FREQ_LOW;
		HAL_GPIO_Init(GPIOD, &gpio);
		
		// PB6/9 i2c1sl, i2c1sda
		gpio.Pin = GPIO_PIN_6 | GPIO_PIN_9;
		gpio.Mode = GPIO_MODE_AF_OD;
		gpio.Pull = GPIO_PULLUP;
		gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
		gpio.Alternate = GPIO_AF4_I2C1;
		HAL_GPIO_Init(GPIOB, &gpio);
		
		hi2c1.Instance = I2C1;
		hi2c1.Init.ClockSpeed = 100000U;
		hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
		hi2c1.Init.OwnAddress1 = 0U;
		hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
		hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
		hi2c1.Init.OwnAddress2 = 0U;
		hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
		hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
		
		if (HAL_I2C_Init(&hi2c1) != HAL_OK){
				Error_Handler();
		}
}

static void MX_I2S3_Init(void) {
		GPIO_InitTypeDef gpio = {0};
		RCC_PeriphCLKInitTypeDef periph_clk = {0};
		
		// PLLI2S 22.05 kHz (HSE 8 MHz / PLLM 8 = 1 MHz in)
		periph_clk.PeriphClockSelection = RCC_PERIPHCLK_I2S;
		periph_clk.PLLI2S.PLLI2SN = 429U;
		periph_clk.PLLI2S.PLLI2SR = 4U;
		if (HAL_RCCEx_PeriphCLKConfig(&periph_clk) != HAL_OK) {
				Error_Handler();
		}
		
		__HAL_RCC_SPI3_CLK_ENABLE();
		__HAL_RCC_GPIOA_CLK_ENABLE();
		__HAL_RCC_GPIOC_CLK_ENABLE();
		
		// PA4 I2S3_WS
		gpio.Pin = GPIO_PIN_4;
		gpio.Mode = GPIO_MODE_AF_PP;
		gpio.Pull = GPIO_NOPULL;
		gpio.Speed = GPIO_SPEED_FREQ_LOW;
		gpio.Alternate = GPIO_AF6_SPI3;
		HAL_GPIO_Init(GPIOA, &gpio);
		
		// PC7 I2S3_MCK, PC10 I2S3_SCK, PC12 I2S3_SD
		gpio.Pin = GPIO_PIN_7 | GPIO_PIN_10 | GPIO_PIN_12;
		gpio.Mode = GPIO_MODE_AF_PP;
		gpio.Pull = GPIO_NOPULL;
		gpio.Speed = GPIO_SPEED_FREQ_LOW;
		gpio.Alternate = GPIO_AF6_SPI3;
		HAL_GPIO_Init(GPIOC, &gpio);
		
		// I2S3 at 22.05kHz 16b stereo, mstr TX, mclk enable
		hi2s3.Instance = SPI3;
		hi2s3.Init.Mode = I2S_MODE_MASTER_TX;
		hi2s3.Init.Standard = I2S_STANDARD_PHILIPS; // one or 2 L's?
		hi2s3.Init.DataFormat = I2S_DATAFORMAT_16B;
		hi2s3.Init.MCLKOutput = I2S_MCLKOUTPUT_ENABLE;
		hi2s3.Init.AudioFreq = I2S_AUDIOFREQ_22K;
		hi2s3.Init.CPOL = I2S_CPOL_LOW;
		hi2s3.Init.ClockSource = I2S_CLOCK_PLL;
		hi2s3.Init.FullDuplexMode = I2S_FULLDUPLEXMODE_DISABLE;
		
		if (HAL_I2S_Init(&hi2s3) != HAL_OK) {
				Error_Handler();
		}
		
		// DMA1 Stream 5 (c 0, spi3_tx), circ half word
		hdma_spi3_tx.Instance = DMA1_Stream5;
		hdma_spi3_tx.Init.Channel = DMA_CHANNEL_0;
		hdma_spi3_tx.Init.Direction = DMA_MEMORY_TO_PERIPH;
		hdma_spi3_tx.Init.PeriphInc = DMA_PINC_DISABLE;
		hdma_spi3_tx.Init.MemInc = DMA_MINC_ENABLE;
		hdma_spi3_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
		hdma_spi3_tx.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
		hdma_spi3_tx.Init.Mode = DMA_CIRCULAR;
		hdma_spi3_tx.Init.Priority = DMA_PRIORITY_HIGH;
		hdma_spi3_tx.Init.FIFOMode = DMA_FIFOMODE_DISABLE;
		
		if (HAL_DMA_Init(&hdma_spi3_tx) != HAL_OK) {
				Error_Handler();
		}
		
		__HAL_LINKDMA(&hi2s3, hdmatx, hdma_spi3_tx);
}