#include "tuner_hps.h"

#include <math.h>

#define TUNER_HPS_LOG_OFFSET (1.0f)

static const float hps_weights[TUNER_HPS_HARMONICS] = {
  1.3f,
  0.8f,
  0.2f,
};

static uint16_t FrequencyToBin(float frequency_hz, uint32_t sample_rate_hz, uint16_t fft_size)
{
  const float bin = (frequency_hz * (float)fft_size) / (float)sample_rate_hz;

  if (bin <= 0.0f)
  {
    return 0U;
  }

  return (uint16_t)(bin + 0.5f);
}

static float Log10Magnitude(uint16_t magnitude)
{
  return log10f((float)magnitude + TUNER_HPS_LOG_OFFSET);
}

void Tuner_HpsWeightedSpectrum(const int16_t *magnitude,
                               float *hps_spectrum,
                               uint16_t length,
                               uint32_t sample_rate_hz,
                               uint16_t fft_size,
                               float min_frequency_hz,
                               float max_frequency_hz,
                               Tuner_HpsPeak *peak)
{
  uint16_t min_bin = FrequencyToBin(min_frequency_hz, sample_rate_hz, fft_size);
  uint16_t max_bin = FrequencyToBin(max_frequency_hz, sample_rate_hz, fft_size);
  float best_score = 0.0f;

  peak->bin = 0U;
  peak->value = 0.0f;
  peak->frequency_hz = 0.0f;

  for (uint16_t i = 0U; i < length; ++i)
  {
    hps_spectrum[i] = 0.0f;
  }

  if (length == 0U)
  {
    return;
  }

  if (min_bin == 0U)
  {
    min_bin = 1U; //忽略直流分量
  }

  if (max_bin >= length)
  {
    max_bin = length - 1U;
  }

  if (min_bin > max_bin)
  {
    return;
  }

  for (uint16_t i = min_bin; i <= max_bin; ++i)
  {
    float score = hps_weights[0] * Log10Magnitude((uint16_t)magnitude[i]);

    for (uint16_t harmonic = 2U; harmonic <= TUNER_HPS_HARMONICS; ++harmonic)
    {
      const uint32_t harmonic_bin = (uint32_t)i * harmonic;

      if (harmonic_bin > 3*max_bin) // 3倍频以上不考虑，避免过高频率的干扰
      {
        break;
      }

      score += hps_weights[harmonic - 1U] * Log10Magnitude((uint16_t)magnitude[harmonic_bin]);
    }

    hps_spectrum[i] = score;

    if ((peak->bin == 0U) || (score > best_score))
    {
      best_score = score;
      peak->bin = i;
    }
  }

  peak->value = best_score;
  peak->frequency_hz = ((float)peak->bin * (float)sample_rate_hz) / (float)fft_size;
}
