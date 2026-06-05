#ifndef TUNER_ADC_H
#define TUNER_ADC_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

#define TUNER_ADC_REF_VOLTAGE      (3.3f)
#define TUNER_ADC_COUNTS_PER_RANGE (4095.0f)
#define TUNER_ADC_TO_VOLT_SCALE    (TUNER_ADC_REF_VOLTAGE / TUNER_ADC_COUNTS_PER_RANGE)

float Tuner_AdcCountToVoltage(uint16_t adc_count);
void Tuner_AdcBufferToVoltage(const uint16_t *adc_counts, float *voltages, size_t length);

#ifdef __cplusplus
}
#endif

#endif
