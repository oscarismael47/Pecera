// Pecera virtual - Heltec WiFi LoRa 32 V4 + TFT ILI9488 480x320 tactil,
// bocina (MAX98357A) y microSD. El PC (pecera_pc.py) es opcional.
// Tocar el agua o PRG corto = comida; PRG largo = luz.
// Ordenes serie: a comida, l luz, + / - peces, s sonido (musica / efectos / silencio), i diagnostico.
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include "audio.h"
#include "escena.h"

const int PIN_SD_CS = 21, PIN_VEXT_ = 36, PIN_BTN = 0, PIN_BL = 43;
TFT_eSPI tft;
TFT_eSprite lienzo(&tft);
uint16_t *anterior;  // lo que ya esta en la pantalla

Pez peces[MAX_PECES];
Punto comida[MAX_COMIDA], burbujas[N_BURBUJAS];
int nPeces = 4;
bool luz = true, haySD = false, hayTactil = false;
bool cambios = false;
Modo modo = TODO;  // sonido: todo, solo efectos o silencio
uint32_t msCuadro = 0, msEscena = 0, msEnvio = 0, msGuardar = 0;

float azar(float a, float b) { return a + (b - a) * random(10000) / 10000.0f; }
void sonar(Sonido s) { audioTocar(s); }
void ambiente() { audioAmbiente(modo, !luz); }
void brillo() { ledcWrite(PIN_BL, luz ? 255 : 70); }

// ---------- Simulacion ----------
void nuevoDestino(Pez &p) {
  p.dx = azar(60, W - 60);
  p.dy = azar(45, 220);
  p.dz = azar(10, 210);
}

void nuevoPez(Pez &p) {
  p.x = azar(60, W - 60);
  p.y = azar(40, 200);
  p.z = azar(10, 220);
  p.vz = azar(-1, 1);
  p.rumbo = random(2) ? 0 : PI;
  p.giro = 0;
  p.rapidez = 1.5;
  nuevoDestino(p);
  p.cabeceo = 0;
  p.fase = azar(0, 6.28);
  p.vx = azar(1.5, 3.5) * (random(2) ? 1 : -1);
  p.vy = azar(-0.8, 0.8);
  p.hambre = azar(20, 50);
}

void alimentar(float cx) {
  int echados = 0;
  for (int i = 0; i < MAX_COMIDA && echados < 4; i++) {
    if (comida[i].vivo) continue;
    float z = azar(30, 150);
    // cx es la columna de pantalla: se pasa a coordenadas del mundo
    float x = 240 + (cx - 240) / (proyectarX(241, z) - 240);
    comida[i] = {constrain(x + azar(-30, 30), 50.0f, W - 50.0f), azar(8, 24), z + azar(-15, 15), true};
    echados++;
  }
  if (echados) sonar(COMIDA);
}

void orden(char c) {
  if (c == 'a') alimentar(azar(60, W - 60));
  else if (c == 'l') { luz = !luz; brillo(); ambiente(); sonar(luz ? DIA : NOCHE); cambios = true; }
  else if (c == '+' && nPeces < MAX_PECES) { nuevoPez(peces[nPeces++]); sonar(NUEVO); cambios = true; }
  else if (c == '-' && nPeces > 0) { nPeces--; sonar(ADIOS); cambios = true; }
  else if (c == 's') {  // todo -> solo efectos -> silencio
    modo = modo == TODO ? EFECTOS : modo == EFECTOS ? SILENCIO : TODO;
    ambiente();
    sonar(BOTON);
    cambios = true;
  }
  else if (c == 'f') capturar();
  else if (c == 'i')
    Serial.printf("I;sd=%d tactil=%d psram=%u cuadro_ms=%lu escena=%lu envio=%lu audio=%d carga=%d%% guardar=%lu\n", haySD, hayTactil,
                  ESP.getPsramSize(), msCuadro, msEscena, msEnvio, audioPico(), audioCarga(), msGuardar);
}

void simular(float dt) {  // dt en cuadros de 50 ms
  for (auto &c : comida) {
    if (!c.vivo) continue;
    c.y += 1.4 * dt;
    if (c.y > PISO - 6) c.vivo = false;
  }
  for (int i = 0; i < nPeces; i++) {
    Pez &p = peces[i];
    float antes = p.hambre;
    p.hambre = min(100.0f, p.hambre + 0.03f * dt);
    if (antes <= 70 && p.hambre > 70) sonar(HAMBRE);
    Punto *meta = nullptr;
    float mejor = 1e9;
    if (p.hambre > 15) {
      for (auto &c : comida) {
        float d = hypotf(hypotf(c.x - p.x, c.y - p.y), c.z - p.z);
        if (c.vivo && d < mejor) { mejor = d; meta = &c; }
      }
    }
    if (meta && mejor < 36) {
      meta->vivo = false;
      p.hambre = max(0.0f, p.hambre - 25);
      sonar(COMER);
      cambios = true;
      meta = nullptr;
    }
    float ox = meta ? meta->x : p.dx, oy = meta ? meta->y : p.dy, oz = meta ? meta->z : p.dz;
    float plano = hypotf(ox - p.x, oz - p.z);
    if (!meta && (hypotf(plano, oy - p.y) < 45 || random(500) == 0)) nuevoDestino(p);

    // gira con inercia hacia el destino y siempre avanza de frente
    float error = atan2f(oz - p.z, ox - p.x) - p.rumbo;
    error = atan2f(sinf(error), cosf(error));
    float tope = meta ? 0.17f : 0.09f;
    p.giro += (constrain(error * 0.18f, -tope, tope) - p.giro) * min(1.0f, 0.18f * dt);
    p.rumbo += p.giro * dt;

    // impulso y planeo
    float ciclo = sinf(millis() / 1300.0f + i * 1.9f);
    float crucero = meta ? 4.6f : 1.9f + 1.1f * ciclo;
    if (meta && plano < 70 && fabsf(error) > 0.7f) crucero = 1.2f;  // frena para girar
    if (!luz) crucero *= 0.45f;
    p.rapidez += (crucero - p.rapidez) * min(1.0f, 0.07f * dt);

    float vy = constrain((oy - p.y) * 0.03f, -1.8f, 1.8f);
    p.vy += (vy - p.vy) * min(1.0f, 0.10f * dt);
    p.vx = cosf(p.rumbo) * p.rapidez;
    p.vz = sinf(p.rumbo) * p.rapidez;
    p.x = constrain(p.x + p.vx * dt, 40.0f, W - 40.0f);
    p.y = constrain(p.y + p.vy * dt, 35.0f, 232.0f);
    p.z = constrain(p.z + p.vz * dt, 0.0f, 230.0f);
    p.cabeceo += (atan2f(p.vy, p.rapidez + 1.0f) * 0.7f - p.cabeceo) * min(1.0f, 0.15f * dt);
    p.fase += (0.22f + 0.13f * p.rapidez + 1.2f * fabsf(p.giro)) * dt;
  }
  for (auto &b : burbujas) {
    b.y -= 2 * dt;
    b.x += azar(-1, 1);
    if (b.y < 6) {
      b.y = PISO - 10;
      b.x = 395 + azar(-8, 8);
    }
  }
}

// ---------- Dibujo ----------
void boton(int i, const char *texto) {
  lienzo.fillRoundRect(i * 96 + 3, AGUA + 4, 90, BARRA - 8, 8, 0x2A6D);
  lienzo.setTextDatum(MC_DATUM);
  lienzo.drawString(texto, i * 96 + 48, AGUA + BARRA / 2, 2);
  lienzo.setTextDatum(TL_DATUM);
}

// Solo se envian los bloques que cambiaron. El envio corre en el otro nucleo
// mientras se dibuja el cuadro siguiente, leyendo de `anterior`.
static uint8_t sucio[FILAS][COLS];
SemaphoreHandle_t hayEnvio, busLibre;

// El panel pide 3 bytes por pixel: cada linea se convierte y va entera.
void tareaEnvio(void *) {
  static uint8_t linea[W * 3];
  SPIClass &spi = TFT_eSPI::getSPIinstance();
  for (;;) {
    xSemaphoreTake(hayEnvio, portMAX_DELAY);
    uint32_t t0 = millis();
    tft.startWrite();
    for (int j = 0; j < H / BH; j++) {
      for (int i = 0; i < W / BW; i++) {
        if (!sucio[j][i]) continue;
        int desde = i;
        while (i < W / BW && sucio[j][i]) i++;
        int x = desde * BW, ancho = (i - desde) * BW;
        tft.setAddrWindow(x, j * BH, ancho, BH);
        for (int f = 0; f < BH; f++) {
          const uint16_t *px = anterior + (j * BH + f) * W + x;
          uint8_t *out = linea;
          for (int k = 0; k < ancho; k++) {
            uint16_t c = __builtin_bswap16(px[k]);
            *out++ = (c >> 8) & 0xF8;
            *out++ = (c >> 3) & 0xFC;
            *out++ = (c << 3) & 0xF8;
          }
          spi.writeBytes(linea, ancho * 3);
        }
      }
    }
    tft.endWrite();
    msEnvio = millis() - t0;
    xSemaphoreGive(busLibre);
  }
}

// Llamar con el bus libre. Solo compara los bloques dibujados ahora o antes.
void mostrar() {
  const uint16_t *px = (uint16_t *)lienzo.getPointer();
  for (int j = 0; j < FILAS; j++) {
    for (int i = 0; i < COLS; i++) {
      bool distinto = false;
      if (tocado[j][i] || previo[j][i]) {
        int o = j * BH * W + i * BW;
        for (int f = 0; f < BH && !distinto; f++)
          distinto = memcmp(px + o + f * W, anterior + o + f * W, BW * 2) != 0;
        if (distinto)
          for (int f = 0; f < BH; f++) memcpy(anterior + o + f * W, px + o + f * W, BW * 2);
      }
      sucio[j][i] = distinto;
    }
  }
  xSemaphoreGive(hayEnvio);
}

void dibujar(uint32_t t) {
  static int fondoLuz = -1, barra = -1;
  memcpy(previo, tocado, sizeof(tocado));
  memset(tocado, 0, sizeof(tocado));
  if (fondoLuz != luz) {
    escenaFondo(lienzo, luz);
    fondoLuz = luz;
    memset(previo, 1, sizeof(previo));
  }
  uint32_t t0 = millis();
  escenaDibujar(lienzo, peces, nPeces, comida, burbujas, luz, t);
  msEscena = millis() - t0;
  if (barra != luz * 4 + modo) {  // los botones solo cambian a veces
    barra = luz * 4 + modo;
    lienzo.setTextColor(TFT_WHITE);
    lienzo.fillRect(0, AGUA, W, BARRA, 0x0861);
    boton(0, "Comida");
    boton(1, luz ? "Luz: dia" : "Luz: noche");
    boton(2, "+ Pez");
    boton(3, "- Pez");
    boton(4, modo == TODO ? "Musica" : modo == EFECTOS ? "Efectos" : "Silencio");
    marcar(0, AGUA, W - 1, H - 1);
  }
}

// Copia del cuadro actual por USB (para revisar la imagen desde el PC).
void capturar() {
  const uint8_t *p = (uint8_t *)lienzo.getPointer();
  Serial.setTxTimeoutMs(500);
  Serial.print("\nCAPTURA\n");
  for (size_t i = 0, total = W * H * 2; i < total;) {
    size_t n = Serial.write(p + i, min((size_t)1024, total - i));
    if (!n) break;
    i += n;
  }
  Serial.flush();
  Serial.setTxTimeoutMs(0);
}

// ---------- microSD ----------
// WAV PCM mono de 16 bits.
void cargarWav(const char *ruta, Clip &clip, uint32_t maximo = 150000) {
  File f = SD.open(ruta);
  if (!f) return;
  uint8_t h[12], cab[8], fmt[16];
  uint32_t hz = 0;
  if (f.read(h, 12) == 12 && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVE", 4)) {
    while (f.read(cab, 8) == 8) {
      uint32_t n;
      memcpy(&n, cab + 4, 4);
      size_t siguiente = f.position() + n + (n & 1);
      if (!memcmp(cab, "fmt ", 4) && n >= 16 && f.read(fmt, 16) == 16) {
        if (fmt[0] == 1 && fmt[2] == 1 && fmt[14] == 16) memcpy(&hz, fmt + 4, 4);
      } else if (!memcmp(cab, "data", 4) && hz && n >= 2 && n <= maximo) {
        int16_t *d = (int16_t *)ps_malloc(n);
        if (d && f.read((uint8_t *)d, n) == n) clip = {d, n / 2, hz};
        else free(d);
        break;
      }
      if (!f.seek(siguiente)) break;
    }
  }
  f.close();
}

void cargarEstado() {
  File f = SD.open("/pecera/estado.txt");
  if (!f) return;
  int n = f.parseInt(), l = f.parseInt(), s = f.parseInt();
  if (n >= 0 && n <= MAX_PECES) {
    nPeces = n;
    luz = l;
    modo = s >= 0 && s <= EFECTOS ? (Modo)s : TODO;
    for (int i = 0; i < nPeces; i++) peces[i].hambre = constrain((int)f.parseInt(), 0, 100);
  }
  f.close();
}

void guardarEstado() {
  if (!haySD) return;
  File f = SD.open("/pecera/estado.txt", FILE_WRITE);
  if (!f) return;
  f.printf("%d %d %d", nPeces, luz, modo);
  for (int i = 0; i < nPeces; i++) f.printf(" %d", (int)peces[i].hambre);
  f.close();
}

// ---------- Entradas ----------
// Reutiliza (solo lectura) la calibracion tactil guardada por PagoGotchi.
void cargarTactil() {
  Preferences pref;
  uint16_t d[5] = {};
  if (!pref.begin("tamacodi", true)) return;
  hayTactil = pref.getBytes("tcal", d, sizeof(d)) == sizeof(d) && d[1] >= 400 && d[3] >= 400;
  if ((pref.getUChar("trot", 1) ^ tft.getRotation()) == 2) d[4] ^= 2 | 4;
  pref.end();
  if (hayTactil) tft.setTouch(d);
}

void leerTactil() {
  static bool antes = false;
  uint16_t x, y;
  bool ahora = tft.getTouchRawZ() > 250;
  if (ahora && !antes) {
    if (hayTactil && tft.getTouch(&x, &y, 200)) {
      if (y >= AGUA) {
        if (x < 96 * 1) sonar(BOTON);
        orden("al+-s"[min(x / 96, 4)]);
      }
      else alimentar(x);
    } else if (!hayTactil) {
      orden('a');
    }
  }
  antes = ahora;
}

void leerBoton() {
  static bool antes = false;
  static uint32_t desde = 0;
  bool ahora = digitalRead(PIN_BTN) == LOW;
  if (ahora && !antes) desde = millis();
  if (!ahora && antes && millis() - desde > 30) orden(millis() - desde > 600 ? 'l' : 'a');
  antes = ahora;
}

// Linea para el PC, en su rejilla de 128x64: P;luz;x,y,dir,hambre|...;x,y|...
void enviarEstado() {
  String s = "P;" + String(luz ? 1 : 0) + ";";
  auto punto = [](float x, float y, float z) {
    return String((int)(proyectarX(x, z) * 128 / W)) + "," + String((int)(proyectarY(y, z) * 64 / AGUA));
  };
  for (int i = 0; i < nPeces; i++) {
    Pez &p = peces[i];
    s += punto(p.x, p.y, p.z) + "," + String(p.vx >= 0 ? 1 : -1) + "," + String((int)p.hambre) + "|";
  }
  s += ";";
  for (auto &c : comida)
    if (c.vivo) s += punto(c.x, c.y, c.z) + "|";
  Serial.println(s);
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  pinMode(PIN_BTN, INPUT_PULLUP);
  pinMode(PIN_VEXT_, OUTPUT);
  digitalWrite(PIN_VEXT_, LOW);  // alimenta la microSD (pin Ve)
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  randomSeed(esp_random());
  delay(100);

  tft.init();
  tft.setRotation(3);
  tft.fillScreen(TFT_BLACK);
  ledcAttach(PIN_BL, 5000, 8);
  cargarTactil();

  lienzo.setColorDepth(16);
  anterior = (uint16_t *)ps_malloc(W * H * 2);
  if (!lienzo.createSprite(W, H) || !anterior || !escenaIniciar()) {
    brillo();
    tft.drawString("Sin PSRAM", 10, 10, 4);
    while (true) delay(1000);
  }
  memset(anterior, 0, W * H * 2);

  for (auto &p : peces) nuevoPez(p);
  for (auto &b : burbujas) b = {395, azar(10, PISO - 10), 120 + azar(-10, 10), true};

  haySD = SD.begin(PIN_SD_CS, tft.getSPIinstance(), 4000000);
  if (haySD) {
    SD.mkdir("/pecera");
    cargarEstado();
    const char *nombres[N_SONIDOS] = {"burbuja", "comida", "dia", "noche", "comer",
                                      "nuevo", "adios", "hambre", "boton"};
    for (int i = 0; i < N_SONIDOS; i++)
      cargarWav(("/pecera/" + String(nombres[i]) + ".wav").c_str(), clips[i]);
    cargarWav("/pecera/musica.wav", musica, 700000);
  }
  hayEnvio = xSemaphoreCreateBinary();
  busLibre = xSemaphoreCreateBinary();
  xSemaphoreGive(busLibre);
  xTaskCreatePinnedToCore(tareaEnvio, "tft", 4096, nullptr, 1, nullptr, 0);
  brillo();
  ambiente();
  audioIniciar();
  sonar(NUEVO);
}

void loop() {
  static uint32_t ultimo = 0, enviado = 0, guardado = 0;
  while (Serial.available()) orden(Serial.read());
  leerBoton();
  uint32_t t = millis();
  if (t - ultimo >= 33) {
    float dt = min((t - ultimo) / 50.0f, 3.0f);
    ultimo = t;
    simular(dt);
    dibujar(t);
    // el tactil y la microSD comparten el bus con la TFT: solo con el envio terminado
    xSemaphoreTake(busLibre, portMAX_DELAY);
    leerTactil();
    if (cambios && t - guardado >= 10000) {
      guardado = t;
      cambios = false;
      uint32_t g = millis();
      guardarEstado();
      msGuardar = millis() - g;
    }
    mostrar();
    msCuadro = millis() - t;
  }
  if (t - enviado >= 100) {
    enviado = t;
    enviarEstado();
  }
}
