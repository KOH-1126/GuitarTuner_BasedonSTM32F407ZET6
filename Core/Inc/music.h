#ifndef MUSIC_H
#define MUSIC_H

#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define StandardA4 (440.0f)

typedef struct{
    char name;
    uint8_t sharp;
    uint8_t octave;
    int8_t error;
} Note;

int16_t Frequency2Cent(float frequency);
void Frequency2Note(float frequency, Note *note);


#ifdef __cplusplus
}
#endif

#endif /* MUSIC_H */
