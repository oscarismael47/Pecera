// Mezclador por el amplificador MAX98357A (I2S): efectos, agua y musica.
#pragma once
#include <Arduino.h>

enum Sonido : uint8_t { BURBUJA, COMIDA, DIA, NOCHE, COMER, NUEVO, ADIOS, HAMBRE, BOTON, N_SONIDOS };
enum Modo : uint8_t { SILENCIO, TODO, EFECTOS };

struct Clip { int16_t *datos; size_t n; uint32_t hz; };  // PCM mono 16 bits

void audioIniciar();
void audioTocar(Sonido s);
void audioAmbiente(Modo modo, bool noche);
int audioCarga();  // % de un nucleo que usa la sintesis
int audioPico();  // pico de salida (0..32767) desde la ultima consulta

extern Clip clips[N_SONIDOS];  // si hay datos, sustituyen al sonido generado
extern Clip musica;            // si hay datos, sustituye a la musica generada
