#include "tuner_window.h"

#include <math.h>

#ifndef TUNER_PI
#define TUNER_PI (3.14159265358979323846f)
#endif

#define HAMMING_Q15_SCALE (32767.0f)

static uint16_t hamming_q15[1024]; //1024是汉明窗的最大长度
static size_t hamming_length = 0U;

void Tuner_HammingInit(size_t length)
{
  if (length > (sizeof(hamming_q15) / sizeof(hamming_q15[0])))
  {
    length = sizeof(hamming_q15) / sizeof(hamming_q15[0]);
  } //如果请求的长度大于最大长度，强制设置长度为最大长度1024

  if (length <= 1U)
  {
    hamming_length = length;
    if (length == 1U)
    {
      hamming_q15[0] = (uint16_t)HAMMING_Q15_SCALE;
    }
    return;
  }

  for (size_t i = 0U; i < length; ++i)
  {
    const float phase = (2.0f * TUNER_PI * (float)i) / (float)(length - 1U);
    const float window = 0.54f - 0.46f * cosf(phase);
    hamming_q15[i] = (uint16_t)(window * HAMMING_Q15_SCALE + 0.5f); //四舍五入到最近的整数
  }

  hamming_length = length;
}

void Tuner_ApplyHammingQ15(const int16_t *input, int16_t *output, size_t length)
{
  if (length > hamming_length)
  {
    length = hamming_length;
  }

  for (size_t i = 0U; i < length; ++i)
  {
    const int32_t product = (int32_t)input[i] * (int32_t)hamming_q15[i];
    output[i] = (int16_t)((product + (product >= 0 ? 16384 : -16384)) >> 15);
  }
}
