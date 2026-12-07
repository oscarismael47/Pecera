#pragma GCC optimize("O3")
#include "audio.h"
#include <ESP_I2S.h>

Clip clips[N_SONIDOS];
Clip musica;

namespace {
const int PIN_LRC = 33, PIN_BCLK = 47, PIN_DIN = 48;
const int HZ = 22050, BLOQUE = 256, N_VOCES = 14, N_CLIPS = 3;
const float VOLUMEN = 0.20f;  // volumen general (0..1)

I2SClass i2s;
QueueHandle_t cola;
volatile Modo modo = TODO;
volatile bool noche = false;
volatile int pico = 0, carga = 0;

float seno[1024];
uint32_t semilla = 2463534242u;
inline float ruido() {  // xorshift: -1..1, mucho mas rapido que esp_random()
  semilla ^= semilla << 13;
  semilla ^= semilla >> 17;
  semilla ^= semilla << 5;
  return (int32_t)semilla * (1.0f / 2147483648.0f);
}

// Una nota: barrido de tono con ataque y caida.
struct Voz {
  float fase, paso, delta, nivel, tope, ataque, caida, brillo;
  int espera, resta;
  bool efecto;
};
Voz voces[N_VOCES];
struct Pista { const Clip *c; float pos; } pistas[N_CLIPS];

void nota(float desde, float hasta, float seg, float nivel, float retardo = 0,
          float ataque = 0.005f, float brillo = 0, bool efecto = true) {
  Voz *v = &voces[0];
  for (auto &x : voces) {  // la libre, o la que menos le falta
    if (x.resta + x.espera < v->resta + v->espera) v = &x;
  }
  int n = seg * HZ;
  float s = 1024.0f / HZ;
  // las notas largas de ataque lento se sostienen mas
  *v = {0, desde * s, (hasta - desde) * s / n, 0, nivel, nivel / max(1.0f, ataque * HZ),
        powf(ataque > 0.5f ? 0.1f : 0.01f, 1.0f / n), brillo, (int)(retardo * HZ), n, efecto};
}

void lanzar(Sonido s) {
  if (clips[s].datos) {
    for (auto &p : pistas)
      if (!p.c) { p = {&clips[s], 0}; break; }
    return;
  }
  switch (s) {
    case BURBUJA: {
      float f = 350 + 250 * fabsf(ruido());
      nota(f, f * 2.6f, 0.08f, 0.35f);
      break;
    }
    case COMIDA:  // gotas cayendo al agua
      for (int i = 0; i < 4; i++) {
        float f = 700 + 500 * fabsf(ruido());
        nota(f, f * 0.45f, 0.10f, 0.45f, i * 0.09f);
      }
      break;
    case DIA:
      nota(523, 523, 0.9f, 0.3f, 0, 0.01f, 0.4f);
      nota(659, 659, 0.9f, 0.3f, 0.13f, 0.01f, 0.4f);
      nota(784, 784, 0.9f, 0.3f, 0.26f, 0.01f, 0.4f);
      nota(1047, 1047, 1.3f, 0.3f, 0.39f, 0.01f, 0.4f);
      break;
    case NOCHE:
      nota(784, 784, 1.0f, 0.25f, 0, 0.03f);
      nota(587, 587, 1.1f, 0.25f, 0.28f, 0.03f);
      nota(392, 392, 1.8f, 0.3f, 0.56f, 0.03f);
      break;
    case COMER:  // mordisco
      nota(180, 90, 0.06f, 0.6f);
      nota(240, 620, 0.07f, 0.35f, 0.07f);
      break;
    case NUEVO:  // chapuzon alegre
      for (int i = 0; i < 6; i++) nota(300 + i * 130, 600 + i * 220, 0.09f, 0.35f, i * 0.05f);
      break;
    case ADIOS:
      for (int i = 0; i < 4; i++) nota(900 - i * 170, 400 - i * 70, 0.12f, 0.35f, i * 0.09f);
      break;
    case HAMBRE:
      nota(440, 415, 0.22f, 0.3f, 0, 0.02f, 0.3f);
      nota(349, 311, 0.40f, 0.3f, 0.24f, 0.02f, 0.3f);
      break;
    case BOTON:
      nota(1400, 1100, 0.04f, 0.2f);
      break;
    default:
      break;
  }
}

// Musica generada: acordes lentos y una melodia pentatonica de campanas.
float hertz(int semitonosDesdeLa4) { return 440 * powf(2, semitonosDesdeLa4 / 12.0f); }

void componer() {  // se llama una vez por pulso
  static int pulso = 0, grado = 4;
  static const int8_t acordes[4][3] = {{-21, -14, -5},    // Do (add9)
                                       {-24, -17, -8},    // La menor
                                       {-28, -21, -12},   // Fa
                                       {-26, -19, -10}};  // Sol
  static const int8_t escala[] = {-9, -7, -5, -2, 0, 3, 5, 7, 10, 12};  // Do pentatonica
  const float t = noche ? 0.62f : 0.46f;  // segundos por pulso
  const int c = (pulso / 8) % 4;
  if (pulso % 8 == 0)
    for (int i = 0; i < 3; i++)
      nota(hertz(acordes[c][i]), hertz(acordes[c][i]), t * 9.5f, noche ? 0.13f : 0.11f,
           i * 0.05f, 1.2f, 0, false);
  bool suena = noche ? (pulso % 4 == 2 && ruido() > -0.3f) : (pulso % 2 == 0 || ruido() > 0.4f) && ruido() > -0.5f;
  if (suena) {
    grado = constrain(grado + (int)(ruido() * 2.9f), 0, 9);
    float f = hertz(escala[grado] + (noche ? 0 : 12));
    nota(f, f, noche ? 2.4f : 1.5f, 0.10f, 0, 0.012f, noche ? 0.1f : 0.35f, false);
    if (!noche) nota(f, f, 1.0f, 0.035f, t * 0.75f, 0.012f, 0, false);  // eco
  }
  pulso++;
}

void tarea(void *) {
  static int16_t salida[BLOQUE * 2];
  static float mezcla[BLOQUE];
  int hastaPulso = 0, hastaBurbuja = HZ;
  float bajo = 0, bajo2 = 0, marea = 0, posMusica = 0;
  for (;;) {
    const uint32_t inicio = micros();
    uint8_t s;
    while (xQueueReceive(cola, &s, 0)) lanzar((Sonido)s);
    const Modo m = modo;
    const bool ambiente = m == TODO;
    memset(mezcla, 0, sizeof(mezcla));

    if (ambiente) {
      if (!musica.datos && (hastaPulso -= BLOQUE) <= 0) {
        hastaPulso += HZ * (noche ? 0.62f : 0.46f);
        componer();
      }
      if ((hastaBurbuja -= BLOQUE) <= 0) {  // burbujas del aireador
        hastaBurbuja = HZ * (0.15f + 1.4f * fabsf(ruido()));
        float f = 450 + 500 * fabsf(ruido());
        nota(f, f * 2.2f, 0.05f, noche ? 0.04f : 0.07f, 0, 0.004f, 0, false);
      }
      // rumor de agua: ruido filtrado que sube y baja
      marea += 2 * (float)PI * 0.13f * BLOQUE / HZ;
      const float nivel = (noche ? 0.10f : 0.16f) * (0.7f + 0.3f * sinf(marea));
      for (int i = 0; i < BLOQUE; i++) {
        bajo += 0.07f * (ruido() - bajo);
        bajo2 += 0.01f * (bajo - bajo2);
        mezcla[i] = (bajo - bajo2) * nivel;
      }
      if (musica.datos) {
        const float paso = (float)musica.hz / HZ;
        for (int i = 0; i < BLOQUE; i++) {
          if (posMusica >= musica.n) posMusica = 0;
          mezcla[i] += musica.datos[(size_t)posMusica] * (0.6f / 32768);
          posMusica += paso;
        }
      }
    }

    for (auto &v : voces) {
      if (v.resta <= 0) continue;
      if (!v.efecto && !ambiente) { v.resta = v.espera = 0; continue; }
      for (int i = 0; i < BLOQUE && v.resta > 0; i++) {
        if (v.espera > 0) { v.espera--; continue; }
        v.fase += v.paso;
        v.paso += v.delta;
        if (v.fase >= 1024) v.fase -= 1024;
        const int f = (int)v.fase;
        if (v.ataque > 0) {  // subiendo
          v.nivel += v.ataque;
          if (v.nivel >= v.tope) v.ataque = 0;
        } else {
          v.nivel *= v.caida;
        }
        float muestra = seno[f];
        if (v.brillo > 0) muestra += v.brillo * seno[(f * 3) & 1023];
        mezcla[i] += muestra * v.nivel * min(1.0f, v.resta * (1.0f / 800));  // sin chasquido al final
        v.resta--;
      }
    }

    for (auto &p : pistas) {
      if (!p.c) continue;
      const float paso = (float)p.c->hz / HZ;
      for (int i = 0; i < BLOQUE && p.pos < p.c->n; i++, p.pos += paso)
        mezcla[i] += p.c->datos[(size_t)p.pos] * (1.0f / 32768);
      if (p.pos >= p.c->n) p.c = nullptr;
    }

    int maximo = pico;
    for (int i = 0; i < BLOQUE; i++) {
      float x = m == SILENCIO ? 0 : constrain(mezcla[i], -1.4f, 1.4f);
      x -= x * x * x * 0.17f;  // recorte suave
      const int16_t q = x * VOLUMEN * 32767;
      salida[2 * i] = salida[2 * i + 1] = q;
      maximo = max(maximo, abs((int)q));
    }
    pico = maximo;
    carga = (micros() - inicio) * 100 / (BLOQUE * 1000000UL / HZ);
    i2s.write((uint8_t *)salida, sizeof(salida));  // marca el ritmo de la tarea
  }
}
}  // namespace

void audioIniciar() {
  semilla ^= esp_random();
  for (int i = 0; i < 1024; i++) seno[i] = sinf(2 * (float)PI * i / 1024);
  i2s.setPins(PIN_BCLK, PIN_LRC, PIN_DIN);
  if (!i2s.begin(I2S_MODE_STD, HZ, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) return;
  cola = xQueueCreate(8, 1);
  xTaskCreatePinnedToCore(tarea, "audio", 4096, nullptr, 2, nullptr, 0);
}

void audioTocar(Sonido s) {
  uint8_t v = s;
  if (cola) xQueueSend(cola, &v, 0);
}

void audioAmbiente(Modo m, bool esNoche) {
  modo = m;
  noche = esNoche;
}

int audioCarga() { return carga; }

int audioPico() {
  int p = pico;
  pico = 0;
  return p;
}
