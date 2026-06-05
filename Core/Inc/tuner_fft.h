#ifndef TUNER_FFT_H
#define TUNER_FFT_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define TUNER_FFT_SIZE      (1024U)
#define TUNER_FFT_BIN_COUNT ((TUNER_FFT_SIZE / 2U) + 1U)
#define TUNER_RFFT_OUTPUT_SIZE (2U * TUNER_FFT_SIZE)

void Tuner_FftInit(void);
void Tuner_FftMagnitudeQ15(int16_t *time_buffer, int16_t *spectrum_buffer, int16_t *magnitude);

#ifdef __cplusplus
}
#endif

#endif
