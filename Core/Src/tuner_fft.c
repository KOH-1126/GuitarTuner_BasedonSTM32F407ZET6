#include "tuner_fft.h"

#include <math.h>

#include "arm_const_structs.h"
#include "arm_math.h"

#ifndef TUNER_PI
#define TUNER_PI (3.14159265358979323846f)
#endif

static arm_rfft_instance_q15 rfft_q15;
static q15_t rfft_twiddle_a[2U * (TUNER_FFT_SIZE / 2U)];
static q15_t rfft_twiddle_b[2U * (TUNER_FFT_SIZE / 2U)];

static q15_t FloatToQ15(float value)
{
  int32_t q15 = (int32_t)((value * 32768.0f) + (value >= 0.0f ? 0.5f : -0.5f));

  if (q15 > 32767)
  {
    q15 = 32767;
  }
  else if (q15 < -32768)
  {
    q15 = -32768;
  }

  return (q15_t)q15;
}

void Tuner_FftInit(void)
{
  for (uint16_t i = 0U; i < (TUNER_FFT_SIZE / 2U); ++i)
  {
    const float phase = (2.0f * TUNER_PI * (float)i) / (float)TUNER_FFT_SIZE;
    const float sin_value = sinf(phase);
    const float cos_value = cosf(phase);

    rfft_twiddle_a[2U * i] = FloatToQ15(0.5f * (1.0f - sin_value));
    rfft_twiddle_a[(2U * i) + 1U] = FloatToQ15(-0.5f * cos_value);
    rfft_twiddle_b[2U * i] = FloatToQ15(0.5f * (1.0f + sin_value));
    rfft_twiddle_b[(2U * i) + 1U] = FloatToQ15(0.5f * cos_value);
  }

  rfft_q15.fftLenReal = TUNER_FFT_SIZE;
  rfft_q15.ifftFlagR = 0U;
  rfft_q15.bitReverseFlagR = 1U;
  rfft_q15.twidCoefRModifier = 1U;
  rfft_q15.pTwiddleAReal = rfft_twiddle_a;
  rfft_q15.pTwiddleBReal = rfft_twiddle_b;
  rfft_q15.pCfft = &arm_cfft_sR_q15_len512;
}

void Tuner_FftMagnitudeQ15(int16_t *time_buffer, int16_t *spectrum_buffer, int16_t *magnitude)
{
  arm_rfft_q15(&rfft_q15, time_buffer, spectrum_buffer);
  arm_cmplx_mag_q15(spectrum_buffer, magnitude, TUNER_FFT_BIN_COUNT);
}
