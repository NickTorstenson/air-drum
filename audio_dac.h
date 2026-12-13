#ifndef AUDIO_DAC_H
#define AUDIO_DAC_H

#include <stdint.h>
#include "stm32f4xx_hal.h"

#define AUDIO_BUF_SAMPLES 512U // How large is the audio buffer
#define HALF_BUF_SAMPLES 256U // For the ping-pong buffer
#define AUDIO_RST_PIN     GPIO_PIN_4
#define AUDIO_RST_PORT    GPIOD

// Flag Defs
#define FLAG_DMA_HALF     (1U << 2)
#define FLAG_DMA_FULL     (1U << 3)

extern int16_t g_dma_audio_buf[AUDIO_BUF_SAMPLES];

void AudioDAC_Init(void);
void AudioDAC_FillTestTone440Hz(int16_t *dst, uint32_t len);
void AudioDAC_FillHalfBuffer(int16_t *dst, const int16_t **sample_ptr, uint32_t *sample_len, uint32_t *sample_pos);


#endif