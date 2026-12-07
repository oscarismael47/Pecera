// Escena 3D: camara en perspectiva, peces con textura y sombreado suave.
#pragma once
#include <TFT_eSPI.h>

const int W = 480, H = 320;
const int BARRA = 44;
const int AGUA = H - BARRA;
const int MAX_PECES = 8, MAX_COMIDA = 16, N_BURBUJAS = 14;
// Mundo: x, y como en pantalla en el vidrio frontal (z = 0); z crece al fondo.
const float PISO = 272, FONDO_Z = 280;

// Bloques de pantalla que se redibujan.
const int BW = 16, BH = 8, COLS = W / BW, FILAS = H / BH;
extern uint8_t tocado[FILAS][COLS];  // lo dibujado en este cuadro
extern uint8_t previo[FILAS][COLS];  // lo dibujado en el anterior

struct Pez {
  float x, y, z, vx, vy, vz, hambre;
  float rumbo, cabeceo, fase;  // orientacion y aleteo
  float giro, rapidez;         // velocidad de giro y de avance
  float dx, dy, dz;            // destino del paseo
};
struct Punto { float x, y, z; bool vivo; };

float proyectarX(float x, float z);
float proyectarY(float y, float z);
void marcar(int x0, int y0, int x1, int y1);

bool escenaIniciar();
void escenaFondo(TFT_eSprite &s, bool luz);  // se hornea una vez por cambio de luz
void escenaDibujar(TFT_eSprite &s, const Pez *peces, int nPeces, const Punto *comida,
                   const Punto *burbujas, bool luz, uint32_t t);
