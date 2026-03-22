// encoder.h
#ifndef ENCODER_H
#define ENCODER_H

// Globalne zmienne z encoder.c
extern volatile int s_val;          // aktualna wartość enkodera
extern volatile int s_key_pressed;  // flaga nowego wciśnięcia (ustawiana w ISR)

// Inicjalizacja pinów, przerwań itd.
void encoder_init(void);

// Opcjonalny task diagnostyczny (loguje zmiany na enkoderze i wciśnięcia)
void encoder_task(void);

// Zwraca ostatnią stabilną wartość enkodera
int enc_val(void);

// Zwraca:
// 0 – brak nowego kliknięcia
// 1 – krótki klik
// 2 – długi klik (>= 3000 ms)
int sw_val(void);

#endif // ENCODER_H
