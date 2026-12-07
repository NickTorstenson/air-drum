#ifndef AUDIO_DAC_H
#define AUDIO_DAC_H

#include <stdint.h>

extern int16_t g_dma_audio_buf[512];

void AudioDAC_Init(void);

#endif