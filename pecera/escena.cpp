#pragma GCC optimize("O3")
#include "escena.h"
#include <algorithm>
#include <utility>

uint8_t tocado[FILAS][COLS], previo[FILAS][COLS];

namespace {
const float FOCAL = 520, CX = 240, CY = 105;
uint16_t *fondo;  // fondo horneado (solo el area de agua)

struct V { float x, y, z; };
struct Color { float r, g, b; };

float escala(float z) { return FOCAL / (FOCAL + z); }
uint16_t rgb(float r, float g, float b) {
  int R = constrain((int)r, 0, 255), G = constrain((int)g, 0, 255), B = constrain((int)b, 0, 255);
  return ((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3);
}
Color mezcla(Color a, Color b, float k) {
  return {a.r + (b.r - a.r) * k, a.g + (b.g - a.g) * k, a.b + (b.b - a.b) * k};
}
Color agua(float y, bool luz) {
  float k = constrain(y / AGUA, 0.0f, 1.0f);
  return luz ? mezcla({70, 185, 225}, {5, 55, 105}, k) : mezcla({8, 30, 62}, {2, 8, 22}, k);
}
// Luz y niebla segun la distancia.
uint16_t tinte(Color c, float brillo, float z, float yPantalla, bool luz) {
  if (!luz) brillo *= 0.42f;
  Color r = {c.r * brillo, c.g * brillo, c.b * brillo * (luz ? 1.0f : 1.35f)};
  r = mezcla(r, agua(yPantalla, luz), constrain(z / FONDO_Z, 0.0f, 1.0f) * 0.55f);
  return rgb(r.r, r.g, r.b);
}

// ---------- Peces ----------
const int AROS = 11, LADOS = 10, TU = 128, TV = 64, N_ESPECIES = 4;
const int MAX_CARAS = 520;

struct Especie {
  float largo, ancho, cola, abre;  // abre = alto de la cola
  float arriba[9], abajo[9];       // silueta de cola a morro
  Color aleta, colaColor;
  float dorsal, ventral;
};
const Especie especies[N_ESPECIES] = {
    // payaso
    {66, 8.5, 18, 13, {5, 6, 10, 13, 15, 15, 13, 10, 2}, {5, 6, 9, 13, 14, 13, 11, 7, 2},
     {245, 110, 15}, {245, 110, 15}, 9, 8},
    // dorado
    {64, 11, 34, 22, {6, 8, 13, 18, 20, 19, 15, 10, 3}, {6, 8, 14, 18, 18, 15, 12, 8, 2},
     {255, 150, 40}, {255, 165, 60}, 14, 11},
    // cirujano azul
    {64, 6.5, 17, 15, {3, 5, 12, 18, 20, 20, 17, 11, 2}, {3, 5, 11, 17, 19, 17, 13, 8, 2},
     {25, 60, 190}, {255, 210, 10}, 8, 8},
    // angel
    {52, 5.5, 22, 18, {5, 8, 17, 23, 26, 23, 17, 9, 1}, {5, 8, 17, 23, 25, 21, 14, 8, 1},
     {205, 210, 200}, {200, 205, 200}, 30, 34},
};
uint16_t piel[N_ESPECIES][TV][TU];  // vista lateral: u cola->morro, v lomo->vientre

float franja(float u, float centro, float medio) { return fabsf(u - centro) - medio; }

void hornearPiel() {
  uint32_t azar = 7;
  for (int e = 0; e < N_ESPECIES; e++) {
    for (int j = 0; j < TV; j++) {
      for (int i = 0; i < TU; i++) {
        float u = (i + 0.5f) / TU, v = (j + 0.5f) / TV;
        Color c;
        if (e == 0) {  // payaso: naranja con tres bandas blancas ribeteadas
          c = mezcla({215, 70, 5}, {255, 140, 25}, v);
          float d = min(franja(u, 0.70f + 0.05f * sinf(v * PI), 0.045f),
                        min(franja(u, 0.42f + 0.07f * sinf(v * PI), 0.050f), franja(u, 0.09f, 0.035f)));
          if (d < 0) c = mezcla({255, 255, 250}, {215, 225, 235}, v);
          else if (d < 0.018f) c = {25, 12, 5};
        } else if (e == 1) {  // dorado: lomo cobrizo y vientre claro
          c = v < 0.5f ? mezcla({200, 80, 5}, {255, 155, 15}, v * 2)
                       : mezcla({255, 155, 15}, {255, 230, 160}, v * 2 - 1);
        } else if (e == 2) {  // cirujano: azul con el dibujo negro
          c = mezcla({15, 45, 160}, {45, 130, 240}, v);
          float lazo = hypotf((u - 0.42f) / 0.28f, (v - 0.45f) / 0.24f);
          bool raya = v < 0.34f && v > 0.14f && u > 0.2f && u < 0.84f;
          if ((lazo < 1 && lazo > 0.45f) || raya) c = {8, 10, 35};
          if (u < 0.16f && fabsf(v - 0.5f) < (0.16f - u) * 2.6f) c = {255, 210, 10};
        } else {  // angel: plata con barras verticales
          c = v < 0.4f ? mezcla({150, 155, 140}, {230, 232, 225}, v * 2.5f)
                       : mezcla({230, 232, 225}, {250, 250, 245}, (v - 0.4f) / 0.6f);
          if (v < 0.2f) c = mezcla({205, 165, 60}, c, v * 5);
          float d = min(franja(u, 0.80f, 0.030f), min(franja(u, 0.53f, 0.055f), franja(u, 0.22f, 0.040f)));
          if (d < 0) c = {30, 32, 40};
          else if (d < 0.02f) c = mezcla({30, 32, 40}, c, d / 0.02f);
        }
        float k = 1;
        if (u < 0.74f) {  // escamas en forma de arco
          float fu = u * 30, fv = v * 15 + ((int)fu & 1) * 0.5f;
          float a = fu - floorf(fu), b = fv - floorf(fv) - 0.5f;
          float r = a * a + b * b * 2.2f;
          k = r > 0.55f ? 0.86f : 1.10f - r * 0.25f;
        }
        if (fabsf(v - (0.46f - 0.08f * sinf(u * PI))) < 0.012f && u < 0.72f) k *= 0.85f;  // linea lateral
        float opercula = u - (0.72f - 0.07f * sinf(v * PI));
        if (v > 0.18f && v < 0.88f) {
          if (fabsf(opercula) < 0.011f) k *= 0.62f;
          else if (opercula > 0 && opercula < 0.025f) k *= 1.18f;
        }
        if (u > 0.92f && fabsf(v - (0.60f + (1 - u) * 0.5f)) < 0.022f) k *= 0.45f;  // boca
        azar = azar * 1103515245 + 12345;
        k *= 0.96f + ((azar >> 16) & 15) / 200.0f;
        piel[e][j][i] = rgb(c.r * k, c.g * k, c.b * k);
      }
    }
  }
}

// Vertice en pantalla: posicion, textura (u, v) y luz (32 = color puro).
struct Vp { float x, y, u, v, l; };
struct Cara { Vp p[3]; float z; uint8_t aleta; };

// Triangulo con textura e iluminacion suave, escrito directo en el sprite.
// Sin textura es una aleta translucida: u a lo largo del radio, v entre radios.
void triangulo(uint16_t *px, const Cara &f, const uint16_t *tex, uint16_t base,
               int niebla, int fr, int fg, int fb) {
  const Vp *a = &f.p[0], *b = &f.p[1], *c = &f.p[2];
  if (b->y < a->y) std::swap(a, b);
  if (c->y < a->y) std::swap(a, c);
  if (c->y < b->y) std::swap(b, c);
  float area = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y);
  if (fabsf(area) < 0.5f) return;
  float inv = 1 / area;
  auto pendiente = [&](float va, float vb, float vc, float &dx, float &dy) {
    dx = ((vb - va) * (c->y - a->y) - (vc - va) * (b->y - a->y)) * inv;
    dy = ((vc - va) * (b->x - a->x) - (vb - va) * (c->x - a->x)) * inv;
  };
  float dux, duy, dvx, dvy, dlx, dly;
  pendiente(a->u, b->u, c->u, dux, duy);
  pendiente(a->v, b->v, c->v, dvx, dvy);
  pendiente(a->l, b->l, c->l, dlx, dly);
  const int du = dux * 65536, dv = dvx * 65536, dl = dlx * 65536;

  int y0 = max(0, (int)ceilf(a->y - 0.5f)), y1 = min(AGUA - 1, (int)floorf(c->y - 0.5f));
  for (int y = y0; y <= y1; y++) {
    float yc = y + 0.5f;
    float xl = a->x + (c->x - a->x) * (yc - a->y) / (c->y - a->y);
    float xc = yc < b->y ? a->x + (b->x - a->x) * (yc - a->y) / max(0.001f, b->y - a->y)
                         : b->x + (c->x - b->x) * (yc - b->y) / max(0.001f, c->y - b->y);
    if (xl > xc) std::swap(xl, xc);
    int x0 = max(0, (int)ceilf(xl - 0.5f)), x1 = min(W - 1, (int)floorf(xc - 0.5f));
    if (x0 > x1) continue;
    float ox = x0 + 0.5f - a->x, oy = yc - a->y;
    int u = (a->u + dux * ox + duy * oy) * 65536;
    int v = (a->v + dvx * ox + dvy * oy) * 65536;
    int l = (a->l + dlx * ox + dly * oy) * 65536;
    uint16_t *out = px + y * W + x0;
    for (int x = x0; x <= x1; x++, out++, u += du, v += dv, l += dl) {
      int luzPx = constrain(l >> 16, 0, 60);
      uint16_t t;
      if (tex) t = tex[constrain(v >> 16, 0, TV - 1) * TU + constrain(u >> 16, 0, TU - 1)];
      else t = base;
      int r = ((t >> 11) * luzPx) >> 5, g = (((t >> 5) & 63) * luzPx) >> 5, bl = ((t & 31) * luzPx) >> 5;
      if (r > 31) r = 31;
      if (g > 63) g = 63;
      if (bl > 31) bl = 31;
      r += ((fr - r) * niebla) >> 5;
      g += ((fg - g) * niebla) >> 5;
      bl += ((fb - bl) * niebla) >> 5;
      if (!tex) {  // mezcla con lo que hay detras
        uint16_t d = __builtin_bswap16(*out);
        int alfa = ((v >> 14) & 1) ? 27 : 20;  // radios mas opacos
        alfa -= constrain(u >> 17, 0, 10);     // el borde se desvanece
        r = (d >> 11) + (((r - (d >> 11)) * alfa) >> 5);
        g = ((d >> 5) & 63) + (((g - ((d >> 5) & 63)) * alfa) >> 5);
        bl = (d & 31) + (((bl - (d & 31)) * alfa) >> 5);
      }
      *out = __builtin_bswap16((uint16_t)((r << 11) | (g << 5) | bl));
    }
  }
}

Cara *caras;
int nCaras;

struct Marco { const Pez *p; float cy, sy, cp, sp; };
const float TALLA = 1.3f;

V girar(const Marco &m, V v) {
  float x = v.x * m.cp - v.y * m.sp, y = v.x * m.sp + v.y * m.cp;
  return {x * m.cy - v.z * m.sy, y, x * m.sy + v.z * m.cy};
}
V aMundo(const Marco &m, V v) {
  V r = girar(m, {v.x * TALLA, v.y * TALLA, v.z * TALLA});
  return {m.p->x + r.x, m.p->y + r.y, m.p->z + r.z};
}
float iluminar(V n) {  // luz desde arriba y al frente, n unitaria
  float d = max(0.0f, n.x * -0.30f + n.y * -0.74f + n.z * -0.60f);
  float d4 = d * d * d * d;
  return 15 + 22 * d + 16 * d4 * d4;
}

float curva(const float (&c)[9], float u) {  // Catmull-Rom sobre la silueta
  float t = u * 8;
  int i = min(7, (int)t);
  float k = t - i, p0 = c[max(0, i - 1)], p1 = c[i], p2 = c[i + 1], p3 = c[min(8, i + 2)];
  return 0.5f * (2 * p1 + (p2 - p0) * k + (2 * p0 - 5 * p1 + 4 * p2 - p3) * k * k +
                 (3 * p1 - p0 - 3 * p2 + p3) * k * k * k);
}

// La forma de cada especie no cambia: se calcula una sola vez.
struct Aro { float x, u, medio, alto, ancho, nx[LADOS], ny[LADOS], nz[LADOS]; };
Aro formas[N_ESPECIES][AROS];
float cosL[LADOS], sinL[LADOS];

void calcularFormas() {
  for (int j = 0; j < LADOS; j++) {
    cosL[j] = cosf(2 * (float)PI * j / LADOS);
    sinL[j] = sinf(2 * (float)PI * j / LADOS);
  }
  for (int ne = 0; ne < N_ESPECIES; ne++) {
    const Especie &e = especies[ne];
    for (int i = 0; i < AROS; i++) {
      Aro &r = formas[ne][i];
      float u = (float)i / (AROS - 1);
      float sup = curva(e.arriba, u), inf = curva(e.abajo, u);
      r.u = u;
      r.x = (u - 0.5f) * e.largo;
      r.medio = (inf - sup) / 2;
      r.alto = (sup + inf) / 2;
      r.ancho = e.ancho * sqrtf(max(0.0f, r.alto / 22.0f));
      // pendiente de la silueta, para inclinar las normales
      float u1 = max(0.0f, u - 0.05f), u2 = min(1.0f, u + 0.05f);
      float pend = ((curva(e.arriba, u2) + curva(e.abajo, u2)) - (curva(e.arriba, u1) + curva(e.abajo, u1))) /
                   (2 * (u2 - u1) * e.largo);
      float inv = 1 / sqrtf(1 + pend * pend);
      for (int j = 0; j < LADOS; j++) {
        float ny = cosL[j] / max(1.0f, r.alto), nz = sinL[j] / max(1.0f, r.ancho);
        float k = inv / sqrtf(ny * ny + nz * nz);
        r.nx[j] = -pend * inv;
        r.ny[j] = ny * k;
        r.nz[j] = nz * k;
      }
    }
  }
}

void dibujarPez(TFT_eSprite &s, const Pez &p, int indice, bool luz) {
  const int ne = indice % N_ESPECIES;
  const Especie &e = especies[ne];
  Marco m = {&p, cosf(p.rumbo), sinf(p.rumbo), cosf(p.cabeceo), sinf(p.cabeceo)};
  static Vp malla[AROS][LADOS];
  static V mundo[AROS][LADOS];
  static bool frente[AROS][LADOS];
  nCaras = 0;
  float minX = W, minY = H, maxX = 0, maxY = 0;

  // onda de nado (u: 0 cola, 1 morro) mas la curvatura al virar
  const float amp = 3.0f + min(4.0f, p.rapidez);
  auto lateral = [&](float u) {
    float a = 1 - u;
    return sinf(p.fase + u * 4.2f) * amp * (a * a + 0.04f) - p.giro * 75 * (u - 0.55f) * (u - 0.55f);
  };
  auto proyectar = [&](V w) {
    Vp r = {proyectarX(w.x, w.z), proyectarY(w.y, w.z), 0, 0, 0};
    minX = min(minX, r.x); maxX = max(maxX, r.x);
    minY = min(minY, r.y); maxY = max(maxY, r.y);
    return r;
  };

  const float tono = luz ? 1.0f : 0.45f;
  for (int i = 0; i < AROS; i++) {
    const Aro &r = formas[ne][i];
    float off = lateral(r.u);
    for (int j = 0; j < LADOS; j++) {
      V w = aMundo(m, {r.x, r.medio + cosL[j] * r.alto, off + sinL[j] * r.ancho});
      V n = girar(m, {r.nx[j], r.ny[j], r.nz[j]});
      float k = escala(w.z);
      Vp q = {CX + (w.x - CX) * k, CY + (w.y - CY) * k, r.u * (TU - 1),
              (1 + cosL[j]) * 0.5f * (TV - 1), iluminar(n) * tono};
      minX = min(minX, q.x); maxX = max(maxX, q.x);
      minY = min(minY, q.y); maxY = max(maxY, q.y);
      malla[i][j] = q;
      mundo[i][j] = w;
      frente[i][j] = n.x * (w.x - CX) + n.y * (w.y - CY) + n.z * (w.z + FOCAL) < 0;
    }
  }
  auto cuerpo = [&](int i1, int j1, int i2, int j2, int i3, int j3) {
    if (!frente[i1][j1] && !frente[i2][j2] && !frente[i3][j3]) return;  // cara oculta
    if (nCaras >= MAX_CARAS) return;
    Cara &f = caras[nCaras++];
    f.p[0] = malla[i1][j1]; f.p[1] = malla[i2][j2]; f.p[2] = malla[i3][j3];
    f.z = (mundo[i1][j1].z + mundo[i2][j2].z + mundo[i3][j3].z) / 3;
    f.aleta = 0;
  };
  for (int i = 0; i < AROS - 1; i++)
    for (int j = 0; j < LADOS; j++) {
      int k = (j + 1) % LADOS;
      cuerpo(i, j, i + 1, j, i + 1, k);
      cuerpo(i, j, i + 1, k, i, k);
    }

  // aletas: tiras entre una linea de base y una de borde, con ondulacion
  const float L = e.largo, claro = luz ? 33 : 15;
  auto punto = [&](float x, float y, float z) {
    float u = x / L + 0.5f;
    return aMundo(m, {x, y, lateral(constrain(u, 0.0f, 1.0f)) + z});
  };
  auto tira = [&](V base0, V base1, V punta0, V punta1, float r0, float r1, uint8_t tipo) {
    V q[4] = {base0, base1, punta1, punta0};
    float uv[4][2] = {{0, r0}, {0, r1}, {20, r1}, {20, r0}};
    Vp v[4];
    for (int i = 0; i < 4; i++) {
      v[i] = proyectar(q[i]);
      v[i].u = uv[i][0]; v[i].v = uv[i][1]; v[i].l = claro;
    }
    const int tri[2][3] = {{0, 1, 2}, {0, 2, 3}};
    for (auto &t : tri) {
      if (nCaras >= MAX_CARAS) return;
      Cara &f = caras[nCaras++];
      for (int i = 0; i < 3; i++) f.p[i] = v[t[i]];
      f.z = (q[t[0]].z + q[t[1]].z + q[t[2]].z) / 3;
      f.aleta = tipo;
    }
  };

  // cola en abanico
  const int N = 6;
  V ab, ap;
  for (int i = 0; i <= N; i++) {
    float k = (float)i / N * 2 - 1;  // -1 arriba, 1 abajo
    float largo = e.cola * (0.62f + 0.38f * fabsf(k));
    float onda = sinf(p.fase - 1.3f - fabsf(k) * 0.5f) * amp * 1.2f;
    V b = punto(-L / 2 + 2, k * e.arriba[0] * 0.85f, 0);
    V c = punto(-L / 2 - largo, k * e.abre, onda - p.giro * 22);
    if (i) tira(ab, b, ap, c, i - 1, i, 2);
    ab = b; ap = c;
  }
  // dorsal y ventral siguiendo la silueta
  for (int lado = -1; lado <= 1; lado += 2) {
    float alto = lado < 0 ? e.dorsal : e.ventral;
    float desde = lado < 0 ? 0.22f : 0.18f, hasta = lado < 0 ? 0.70f : 0.50f;
    V b0, c0;
    for (int i = 0; i <= 3; i++) {
      float k = i / 3.0f, u = desde + (hasta - desde) * k;
      float borde = curva(lado < 0 ? e.arriba : e.abajo, u);
      float h = alto * (ne == 3 ? sinf(PI * (0.12f + 0.55f * k)) : sinf(PI * (0.15f + 0.8f * k)));
      float atras = ne == 3 ? alto * 0.55f : 6;
      V b = punto((u - 0.5f) * L, lado * (borde - 1.5f), 0);
      V c = punto((u - 0.5f) * L - atras, lado * (borde + h), sinf(p.fase * 0.8f + i * 0.9f) * 1.6f);
      if (i) tira(b0, b, c0, c, i - 1, i, 1);
      b0 = b; c0 = c;
    }
  }
  // pectorales que baten
  float bate = sinf(p.fase * 0.9f);
  for (int lado = -1; lado <= 1; lado += 2) {
    float z = lado * e.ancho * 0.85f;
    V b0 = punto(L * 0.15f, 2, z), b1 = punto(L * 0.14f, 8, z);
    V c0 = punto(L * 0.15f - 15, 3 + bate * 2, z + lado * (6 + 4 * bate));
    V c1 = punto(L * 0.14f - 11, 14 + bate * 2, z + lado * (5 + 3 * bate));
    tira(b0, b1, c0, c1, 0, 3, 1);
  }

  static uint16_t orden[MAX_CARAS];
  for (int i = 0; i < nCaras; i++) orden[i] = i;
  std::sort(orden, orden + nCaras, [](uint16_t a, uint16_t b) { return caras[a].z > caras[b].z; });

  int niebla = constrain(p.z / FONDO_Z, 0.0f, 1.0f) * 17;
  Color f = agua(proyectarY(p.y, p.z), luz);
  int fr = (int)f.r >> 3, fg = (int)f.g >> 2, fb = (int)f.b >> 3;
  uint16_t *px = (uint16_t *)s.getPointer();
  for (int i = 0; i < nCaras; i++) {
    const Cara &c = caras[orden[i]];
    const Color &col = c.aleta == 2 ? e.colaColor : e.aleta;
    triangulo(px, c, c.aleta ? nullptr : &piel[ne][0][0], rgb(col.r, col.g, col.b), niebla, fr, fg, fb);
  }

  // ojos: esclerotica, iris y brillo; solo el lado visible
  for (int lado = -1; lado <= 1; lado += 2) {
    float u = 0.83f, sup = curva(e.arriba, u), inf = curva(e.abajo, u);
    float y = (inf - sup) / 2 - (sup + inf) * 0.14f;
    float z = e.ancho * sqrtf((sup + inf) / 44.0f) * 0.92f;
    V o = punto((u - 0.5f) * L, y, lado * z), c = punto((u - 0.5f) * L, y, 0);
    if (o.z > c.z + 2.0f) continue;
    int x = proyectarX(o.x, o.z), yy = proyectarY(o.y, o.z);
    int r = max(2, (int)(4.6f * escala(o.z)));
    s.fillSmoothCircle(x, yy, r, tinte({235, 225, 190}, 1, o.z, yy, luz));
    s.fillSmoothCircle(x, yy, max(1, r * 2 / 3), tinte({10, 10, 15}, 1, o.z, yy, luz));
    s.drawPixel(x - 1, yy - 1, TFT_WHITE);
  }
  marcar(minX - 2, minY - 2, maxX + 2, maxY + 2);
}

// ---------- Algas ----------
struct Alga { float x, z, alto; };
const Alga algas[] = {{32, 30, 150}, {52, 70, 105}, {14, 140, 170}, {300, 250, 120},
                      {452, 50, 140}, {470, 170, 190}, {165, 265, 80}};

void dibujarAlga(TFT_eSprite &s, const Alga &a, bool luz, uint32_t t) {
  const int N = 6;
  for (int hoja = -1; hoja <= 1; hoja++) {
    float alto = a.alto * (hoja ? 0.7f : 1.0f);
    float xa = proyectarX(a.x + hoja * 5, a.z), ya = proyectarY(PISO, a.z), wa = 6 * escala(a.z);
    for (int i = 1; i <= N; i++) {
      float k = (float)i / N;
      float x = a.x + hoja * (5 + 22 * k) + 14 * k * sinf(t / 700.0f + k * 3 + a.x + hoja);
      float xb = proyectarX(x, a.z), yb = proyectarY(PISO - alto * k, a.z);
      float wb = 6 * escala(a.z) * (1 - k * 0.85f);
      uint16_t claro = tinte({55, 180, 75}, 0.65f + 0.5f * k, a.z, yb, luz);
      uint16_t oscuro = tinte({30, 120, 60}, 0.55f + 0.4f * k, a.z, yb, luz);
      s.fillTriangle(xa - wa, ya, xa, ya, xb, yb, claro);
      s.fillTriangle(xb - wb, yb, xa - wa, ya, xb, yb, claro);
      s.fillTriangle(xa, ya, xa + wa, ya, xb, yb, oscuro);
      s.fillTriangle(xb, yb, xa + wa, ya, xb + wb, yb, oscuro);
      marcar(min(xa - wa, xb - wb), min(ya, yb), max(xa + wa, xb + wb) + 1, max(ya, yb) + 1);
      xa = xb;
      ya = yb;
      wa = wb;
    }
  }
}

// Oscurece una elipse en la arena (sombra del pez).
void sombra(TFT_eSprite &s, float x, float y, float z) {
  uint16_t *px = (uint16_t *)s.getPointer();
  float alto = constrain((PISO - y) / PISO, 0.0f, 1.0f);
  int cx = proyectarX(x, z), cy = proyectarY(PISO, z);
  int rx = 36 * escala(z) * (1 - alto * 0.4f), ry = max(2, rx / 5);
  marcar(cx - rx, cy - ry, cx + rx, cy + ry);
  for (int dy = -ry; dy <= ry; dy++) {
    int yy = cy + dy;
    if (yy < 0 || yy >= AGUA) continue;
    int medio = rx * sqrtf(max(0.0f, 1 - (float)(dy * dy) / (ry * ry)));
    for (int xx = max(0, cx - medio); xx <= min(W - 1, cx + medio); xx++) {
      uint16_t c = __builtin_bswap16(px[yy * W + xx]);
      c -= (c >> 2) & 0x39E7;  // 75 %
      px[yy * W + xx] = __builtin_bswap16(c);
    }
  }
}
}  // namespace

float proyectarX(float x, float z) { return CX + (x - CX) * escala(z); }
float proyectarY(float y, float z) { return CY + (y - CY) * escala(z); }

void marcar(int x0, int y0, int x1, int y1) {
  if (x1 < 0 || y1 < 0 || x0 >= W || y0 >= H) return;
  for (int j = max(0, y0) / BH; j <= min(H - 1, y1) / BH; j++)
    for (int i = max(0, x0) / BW; i <= min(W - 1, x1) / BW; i++) tocado[j][i] = 1;
}

bool escenaIniciar() {
  fondo = (uint16_t *)ps_malloc(W * AGUA * 2);
  caras = (Cara *)malloc(sizeof(Cara) * MAX_CARAS);
  hornearPiel();
  calcularFormas();
  return fondo && caras;
}

void escenaFondo(TFT_eSprite &s, bool luz) {
  uint16_t *px = (uint16_t *)s.getPointer();
  const int orilla = proyectarY(PISO, FONDO_Z);  // donde la arena toca la pared
  const float bayer[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  uint32_t semilla = 12345;
  for (int y = 0; y < AGUA; y++) {
    for (int x = 0; x < W; x++) {
      semilla = semilla * 1103515245 + 12345;
      float grano = (((semilla >> 16) & 31) - 16) * 0.5f;
      float tramado = bayer[y & 3][x & 3] / 2 - 4;
      Color c;
      float duna = orilla + 6 * sinf(x * 0.021f) + 3 * sinf(x * 0.057f);
      if (y < duna) {
        c = agua(y, luz);
        // rayos de luz que bajan en diagonal
        float u = x - y * 0.42f;
        float rayo = max(0.0f, sinf(u * 0.045f) + sinf(u * 0.017f + 1.7f) - 0.7f);
        float k = rayo * (1 - (float)y / orilla) * (luz ? 38 : 9);
        c = {c.r + k * 0.8f + tramado, c.g + k + tramado, c.b + k + tramado};
      } else {
        float cerca = constrain((y - duna) / (AGUA - orilla), 0.0f, 1.0f);
        float onda = sinf((y - duna) * (0.55f - 0.3f * cerca) + 3 * sinf(x * 0.018f)) * 14;
        c = mezcla(agua(y, luz), luz ? Color{225, 190, 125} : Color{60, 55, 55}, 0.45f + 0.55f * cerca);
        c = {c.r + (onda + grano) * (luz ? 1 : 0.3f), c.g + (onda + grano) * (luz ? 1 : 0.3f),
             c.b + (onda + grano) * (luz ? 0.7f : 0.3f)};
      }
      px[y * W + x] = __builtin_bswap16(rgb(c.r, c.g, c.b));
    }
  }
  // rocas: elipses apiladas hacia la luz para dar volumen
  const float rocas[][4] = {{95, 190, 38, 25}, {135, 215, 22, 15}, {395, 90, 44, 30},
                            {350, 120, 24, 17}, {230, 240, 55, 34}, {200, 30, 15, 10}};
  for (auto &r : rocas) {
    float z = r[1], e = escala(z);
    float x = proyectarX(r[0], z), y = proyectarY(PISO, z) - r[3] * e * 0.4f;
    for (int i = 0; i < 9; i++) {
      float k = i / 8.0f;
      s.fillEllipse(x - k * r[2] * e * 0.3f, y - k * r[3] * e * 0.4f, r[2] * e * (1 - k * 0.7f),
                    r[3] * e * (1 - k * 0.7f), tinte({115, 105, 110}, 0.4f + 0.85f * k, z, y, luz));
    }
  }
  memcpy(fondo, px, W * AGUA * 2);
  marcar(0, 0, W - 1, AGUA - 1);
}

void escenaDibujar(TFT_eSprite &s, const Pez *peces, int nPeces, const Punto *comida,
                   const Punto *burbujas, bool luz, uint32_t t) {
  uint16_t *px = (uint16_t *)s.getPointer();
  for (int j = 0; j * BH < AGUA; j++)
    for (int i = 0; i < COLS; i++) {
      if (!previo[j][i]) continue;
      int desde = i;
      while (i < COLS && previo[j][i]) i++;
      for (int y = j * BH; y < min(AGUA, (j + 1) * BH); y++)
        memcpy(px + y * W + desde * BW, fondo + y * W + desde * BW, (i - desde) * BW * 2);
    }
  for (int i = 0; i < nPeces; i++) sombra(s, peces[i].x, peces[i].y, peces[i].z);

  // algas y peces de atras hacia delante
  struct Cosa { float z; int8_t pez, alga; };
  Cosa cosas[MAX_PECES + 7];
  int n = 0;
  for (int i = 0; i < nPeces; i++) cosas[n++] = {peces[i].z, (int8_t)i, -1};
  for (int i = 0; i < 7; i++) cosas[n++] = {algas[i].z, -1, (int8_t)i};
  std::sort(cosas, cosas + n, [](const Cosa &a, const Cosa &b) { return a.z > b.z; });
  for (int i = 0; i < n; i++) {
    if (cosas[i].pez >= 0) dibujarPez(s, peces[cosas[i].pez], cosas[i].pez, luz);
    else dibujarAlga(s, algas[cosas[i].alga], luz, t / 100 * 100);
  }

  for (int i = 0; i < MAX_COMIDA; i++) {
    const Punto &c = comida[i];
    if (!c.vivo) continue;
    int x = proyectarX(c.x, c.z), y = proyectarY(c.y, c.z), r = max(2, (int)(4 * escala(c.z)));
    s.fillCircle(x, y, r, tinte({140, 75, 25}, 1, c.z, y, luz));
    s.drawPixel(x - 1, y - 1, tinte({255, 200, 120}, 1, c.z, y, luz));
    marcar(x - r - 1, y - r - 1, x + r + 1, y + r + 1);
  }
  for (int i = 0; i < N_BURBUJAS; i++) {
    const Punto &b = burbujas[i];
    int x = proyectarX(b.x, b.z), y = proyectarY(b.y, b.z), r = max(1, (int)((2 + i % 4) * escala(b.z)));
    s.drawCircle(x, y, r, tinte({190, 235, 255}, 1, b.z, y, luz));
    s.fillCircle(x - r / 3, y - r / 3, r / 3, tinte({255, 255, 255}, 1, b.z, y, luz));
    marcar(x - r - 1, y - r - 1, x + r + 1, y + r + 1);
  }
}
