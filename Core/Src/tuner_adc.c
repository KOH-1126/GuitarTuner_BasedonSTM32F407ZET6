#include "tuner_adc.h"

float Tuner_AdcCountToVoltage(uint16_t adc_count)
{
  return (float)adc_count * TUNER_ADC_TO_VOLT_SCALE;
}

void Tuner_AdcBufferToVoltage(const uint16_t *adc_counts, float *voltages, size_t length)
{
  for (size_t i = 0; i < length; ++i)
  {
    voltages[i] = Tuner_AdcCountToVoltage(adc_counts[i]);
  }
}
