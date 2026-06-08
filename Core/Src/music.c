#include "music.h"
#include <math.h>

const Note notes[] =
{
    {'A', 0, 4,0},  // A4
    {'G', 1, 4,0},  // G#4
    {'G', 0, 4,0},  // G4
    {'F', 1, 4,0},  // F#4
    {'F', 0, 4,0},  // F4
    {'E', 0, 4,0},  // E4
    {'D', 1, 4,0},  // D#4
    {'D', 0, 4,0},  // D4
    {'C', 1, 4,0},  // C#4
    {'C', 0, 4,0},  // C4
    {'B', 0, 3,0},  // B3
    {'A', 1, 3,0},  // A#3
    {'A', 0, 3,0},  // A3
    {'G', 1, 3,0},  // G#3
    {'G', 0, 3,0},  // G3
    {'F', 1, 3,0},  // F#3
    {'F', 0, 3,0},  // F3
    {'E', 0, 3,0},  // E3
    {'D', 1, 3,0},  // D#3
    {'D', 0, 3,0},  // D3
    {'C', 1, 3,0},  // C#3
    {'C', 0, 3,0},  // C3
    {'B', 0, 2,0},  // B2
    {'A', 1, 2,0},  // A#2
    {'A', 0, 2,0},  // A2
    {'G', 1, 2,0},  // G#2
    {'G', 0, 2,0},  // G2
    {'F', 1, 2,0},  // F#2
    {'F', 0, 2,0},  // F2
    {'E', 0, 2,0},  // E2
    {'D', 1, 2,0},  // D#2
    {'D', 0, 2,0}   // D2
};

int16_t Frequency2Cent(float frequency){
    int16_t cent = (int16_t)(1200.0f * log2f(frequency / StandardA4) + 0.5f);
    return (-cent); //返回正数比较好处理
}

Note Cent2Note(int16_t Ncent){
    if(Ncent>3182) Ncent = 3182; //3182为70Hz对应的cent值
    else if(Ncent<-38) Ncent = -38; //-38为450Hz对应的cent值

    uint8_t index = Ncent/100;
    if(Ncent % 100 >= 50) index++;
    Note note = notes[index];
    note.error = index*100-Ncent;
    return note;
}

void Frequency2Note(float frequency, Note *note){
    if(fabsf(frequency) < 1e-6f) {
        note->name = '-';
        note->sharp = 0;
        note->octave = 0;
        note->error = 0;
        return;
    }
    int16_t Ncent = Frequency2Cent(frequency);
    *note = Cent2Note(Ncent);
    return;
}
