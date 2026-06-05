#ifndef TUNER_WINDOW_H
#define TUNER_WINDOW_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

void Tuner_HammingInit(size_t length);
void Tuner_ApplyHammingQ15(const int16_t *input, int16_t *output, size_t length);

#ifdef __cplusplus
}
#endif

#endif
