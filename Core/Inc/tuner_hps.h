#ifndef TUNER_HPS_H
#define TUNER_HPS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define TUNER_HPS_HARMONICS (3U)

typedef struct
{
  uint16_t bin;
  float value;
  float frequency_hz;
} Tuner_HpsPeak;

void Tuner_HpsWeightedSpectrum(const int16_t *magnitude,
                               float *hps_spectrum,
                               uint16_t length,
                               uint32_t sample_rate_hz,
                               uint16_t fft_size,
                               float min_frequency_hz,
                               float max_frequency_hz,
                               Tuner_HpsPeak *peak);

#ifdef __cplusplus
}
#endif

#endif
