#include "cmsis_os2.h"
#include "audio_dac.h"
#include "micros.h"
#include "stm32f4xx_hal.h"

#define CS43L22_ADDR 0x94U

extern I2C_HandleTypeDef hi2c1;
extern I2S_HandleTypeDef hi2s3;
extern osThreadId_t tid_audio;

// Ping-pong buffer: 256 stereo samples total (128 frames per half)
int16_t g_dma_audio_buf[AUDIO_BUF_SAMPLES];

static void DAC_WriteReg(uint8_t reg, uint8_t val)
{
    uint8_t data[5] = {reg, val};
    HAL_I2C_Master_Transmit(&hi2c1, CS43L22_ADDR, data, 2U, 100U);
}

static void AudioDAC_DelayUs(uint32_t us) {
		uint32_t t0 = Micros_Now();
		while (Micros_Since(t0) < us) {}
}

void AudioDAC_Init(void)
{	
    for (uint32_t i = 0U; i < AUDIO_BUF_SAMPLES; i++) {
				g_dma_audio_buf[i] = 0U;
		}
    // Power
    HAL_GPIO_WritePin(AUDIO_RST_PORT, AUDIO_RST_PIN, GPIO_PIN_RESET);
		AudioDAC_DelayUs(5000U);
		HAL_GPIO_WritePin(AUDIO_RST_PORT, AUDIO_RST_PIN, GPIO_PIN_SET);
		AudioDAC_DelayUs(5000U);
		
    DAC_WriteReg(0x02U, 0x01U); // Power down during config
    DAC_WriteReg(0x04U, 0xAFU); // Headphones always ON, speakers OFF
		DAC_WriteReg(0x05U, 0x81U); // clock detect
    DAC_WriteReg(0x06U, 0x04U); // Client mode, I2S 16-bit
    DAC_WriteReg(0x20U, 0x00U); // Master A volume 0 dB
    DAC_WriteReg(0x21U, 0x00U); // Master B volume 0 dB
    DAC_WriteReg(0x02U, 0x9EU); // Power up

    // continuous DMA cycle
    HAL_I2S_Transmit_DMA(&hi2s3, (uint16_t *)g_dma_audio_buf, AUDIO_BUF_SAMPLES);
}		

void AudioDAC_FillTestTone440Hz(int16_t *dst, uint32_t len){
		volatile uint32_t phase = 0U;
		// 22050 / 440Hz = 50 sample/cycle
		for (uint32_t i = 0; i < len; i++) {
				int16_t val;
				if (phase < 25U) {
						val = 3000;
				} else {
						val = -3000;
				}
				dst[i] = val;
				dst[i + 1U] = val;
				phase = (phase + 1U) % 50U;
		}
}

void AudioDAC_FillHalfBuffer(int16_t *dst, const int16_t **sample_ptr, uint32_t *sample_len, uint32_t *sample_pos) {
		for (uint32_t i = 0; i < HALF_BUF_SAMPLES; i += 2U) {
				int16_t mono = 0;
				if ((*sample_ptr != NULL) && (*sample_pos < *sample_len)) {
						mono = (*sample_ptr)[(*sample_pos)++];
				} else {
					*sample_ptr = NULL;
				}
				dst[i] = mono;
				dst[i + 1U] = mono;
		}
}

void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s) {
		if (hi2s -> Instance == SPI3) {
				osThreadFlagsSet(tid_audio, FLAG_DMA_HALF);
		}
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)  {
		if (hi2s -> Instance == SPI3) {
				osThreadFlagsSet(tid_audio, FLAG_DMA_FULL);
		}
	
}