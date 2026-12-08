#include "stm32f4xx_hal.h"
#include "cmsis_os2.h"
#include "audio_dac.h"

#define CS43L22_ADDR      0x94U
#define AUDIO_RST_PIN     GPIO_PIN_4
#define AUDIO_RST_PORT    GPIOD

//extern osThreadId_t g_audio_tid;
#define FLAG_DMA_HALF     (1U << 2)
#define FLAG_DMA_FULL     (1U << 3)

I2C_HandleTypeDef hi2c1;
I2S_HandleTypeDef hi2s3;
DMA_HandleTypeDef hdma_spi3_tx;

// Ping-pong buffer: 256 stereo samples total (128 frames per half)
int16_t g_dma_audio_buf[512];

static void DAC_WriteReg(uint8_t reg, uint8_t val)
{
    uint8_t data[2] = { reg, val };
    HAL_I2C_Master_Transmit(&hi2c1, CS43L22_ADDR, data, 2U, 10U);
}

void AudioDAC_Init(void)
{
    GPIO_InitTypeDef gpio = {0};
    RCC_PeriphCLKInitTypeDef pclk = {0};

    // Enable clock for 22.05 kHz / 44.1 kHz audio
    pclk.PeriphClockSelection = RCC_PERIPHCLK_I2S;
    pclk.PLLI2S.PLLI2SN       = 271;
    pclk.PLLI2S.PLLI2SR       = 2;
    HAL_RCCEx_PeriphCLKConfig(&pclk);

    __HAL_RCC_I2C1_CLK_ENABLE();
    __HAL_RCC_SPI3_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    // PD4 Audio Reset
    gpio.Pin   = AUDIO_RST_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(AUDIO_RST_PORT, &gpio);

    // I2C1 Pins: PB6=SCL, PB9=SDA
    gpio.Pin       = GPIO_PIN_6 | GPIO_PIN_9;
    gpio.Mode      = GPIO_MODE_AF_OD;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &gpio);

    hi2c1.Instance             = I2C1;
    hi2c1.Init.ClockSpeed      = 100000U;
    hi2c1.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    hi2c1.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    HAL_I2C_Init(&hi2c1);

    //I2S3 Pins: PA4=WS, PC7=MCK, PC10=SCK, PC12=SD
    gpio.Pin       = GPIO_PIN_4;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_NOPULL;
    gpio.Speed     = GPIO_SPEED_FREQ_HIGH;
    gpio.Alternate = GPIO_AF6_SPI3;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin       = GPIO_PIN_7 | GPIO_PIN_10 | GPIO_PIN_12;
    HAL_GPIO_Init(GPIOC, &gpio);

    // Circular DMA1_Stream5 Channel 0 for SPI3_TX
    hdma_spi3_tx.Instance                 = DMA1_Stream5;
    hdma_spi3_tx.Init.Channel             = DMA_CHANNEL_0;
    hdma_spi3_tx.Init.Direction           = DMA_MEMORY_TO_PERIPH;
    hdma_spi3_tx.Init.PeriphInc           = DMA_PINC_DISABLE;
    hdma_spi3_tx.Init.MemInc              = DMA_MINC_ENABLE;
    hdma_spi3_tx.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_spi3_tx.Init.MemDataAlignment    = DMA_MDATAALIGN_HALFWORD;
    hdma_spi3_tx.Init.Mode                = DMA_CIRCULAR;
    hdma_spi3_tx.Init.Priority            = DMA_PRIORITY_HIGH;
    HAL_DMA_Init(&hdma_spi3_tx);
    __HAL_LINKDMA(&hi2s3, hdmatx, hdma_spi3_tx);

    HAL_NVIC_SetPriority(DMA1_Stream5_IRQn, 5, 0);
    HAL_NVIC_EnableIRQ(DMA1_Stream5_IRQn);

    // 22.05 KHz
    hi2s3.Instance            = SPI3;
    hi2s3.Init.Mode           = I2S_MODE_MASTER_TX;
    hi2s3.Init.Standard       = I2S_STANDARD_PHILIPS;
    hi2s3.Init.DataFormat     = I2S_DATAFORMAT_16B;
    hi2s3.Init.MCLKOutput     = I2S_MCLKOUTPUT_ENABLE;
    hi2s3.Init.AudioFreq      = I2S_AUDIOFREQ_22K;
    hi2s3.Init.CPOL           = I2S_CPOL_LOW;
    HAL_I2S_Init(&hi2s3);

    // Power
    HAL_GPIO_WritePin(AUDIO_RST_PORT, AUDIO_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(5U);
    DAC_WriteReg(0x02U, 0x01U); // Power down during config
    DAC_WriteReg(0x04U, 0xAFU); // Headphones always ON, speakers OFF
    DAC_WriteReg(0x06U, 0x07U); // Client mode, I2S 16-bit */
    DAC_WriteReg(0x20U, 0x00U); // Master A volume 0 dB */
    DAC_WriteReg(0x21U, 0x00U); // Master B volume 0 dB
    DAC_WriteReg(0x02U, 0x9EU); // Power up

    // continuous DMA cycle
    HAL_I2S_Transmit_DMA(&hi2s3, (uint16_t *)g_dma_audio_buf, 512U);
}

void DMA1_Stream5_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&hdma_spi3_tx);
}

void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
    (void)hi2s;
    //osThreadFlagsSet(g_audio_tid, FLAG_DMA_HALF);
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
    (void)hi2s;
    //osThreadFlagsSet(g_audio_tid, FLAG_DMA_FULL);
}
