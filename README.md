# Pecera virtual

Pecera animada en 3D para la placa **Heltec WiFi LoRa 32 V4** (ESP32-S3) con pantalla táctil, sonido y microSD. Incluye un visor opcional para PC.

## Características

- Escena en perspectiva con 4 especies (payaso, dorado, cirujano azul y ángel), algas, rocas, burbujas y sombras.
- Hasta 8 peces, que nadan, tienen hambre y persiguen la comida.
- Modo día y noche.
- Música, sonido de agua y efectos generados por el propio firmware, reemplazables con archivos WAV.
- El estado se guarda en la microSD.
- Visor en el PC sincronizado por USB.

## Hardware

- Heltec WiFi LoRa 32 V4
- TFT ILI9488 SPI de 480x320 con táctil XPT2046
- Amplificador I2S MAX98357A y bocina
- microSD (opcional)

### Conexiones

| Señal | GPIO |
|---|---|
| TFT CS | 3 |
| TFT DC | 15 |
| TFT MOSI (también microSD y táctil) | 16 |
| TFT SCLK (también microSD y táctil) | 44 |
| TFT retroiluminación | 43 |
| TFT RESET | pin RST de la placa |
| MISO (microSD y táctil, no conectar SDO de la TFT) | 6 |
| Táctil CS | 4 |
| microSD CS | 21 |
| microSD alimentación | Ve (se activa con GPIO 36) |
| MAX98357A LRC | 33 |
| MAX98357A BCLK | 47 |
| MAX98357A DIN | 48 |

## Instalación del firmware

1. Instala en el Arduino IDE el soporte para ESP32, versión 3.x.
2. Instala la librería **TFT_eSPI**. La configuración de la pantalla está en [`pecera/tft_setup.h`](pecera/tft_setup.h).
3. Abre [`pecera/pecera.ino`](pecera/pecera.ino).
4. Selecciona la placa y activa la PSRAM. Sin ella la pantalla muestra `Sin PSRAM`.
5. Compila y sube.

Si aparecen rayas o puntos en la pantalla, baja `SPI_FREQUENCY` a `27000000`.

### Calibración del táctil

El firmware no calibra la pantalla: reutiliza la calibración que otro proyecto (PagoGotchi) guarda en la memoria de la placa. Si no existe, cualquier toque solo echa comida y los botones no responden.

## Controles

| Acción | Pantalla | Botón PRG | Orden serie |
|---|---|---|---|
| Echar comida | Tocar el agua o **Comida** | Pulsación corta | `a` |
| Día / noche | **Luz** | Pulsación larga | `l` |
| Agregar pez | **+ Pez** | | `+` |
| Quitar pez | **- Pez** | | `-` |
| Sonido: música, efectos, silencio | Quinto botón | | `s` |
| Diagnóstico | | | `i` |
| Captura del cuadro actual | | | `f` |

El puerto serie funciona a 115200 baudios.

## microSD (opcional)

El firmware crea la carpeta `/pecera`, donde guarda `estado.txt` (peces, luz, sonido y hambre).

Para usar tus propios sonidos, copia ahí archivos WAV PCM mono de 16 bits con estos nombres:

- `burbuja.wav`, `comida.wav`, `dia.wav`, `noche.wav`, `comer.wav`, `nuevo.wav`, `adios.wav`, `hambre.wav`, `boton.wav`: hasta 150 000 bytes de audio cada uno.
- `musica.wav`: música de fondo, hasta 700 000 bytes.

## Visor para PC

Requiere Python 3 y pyserial.

```bash
pip install pyserial
python pecera_pc.py COM7
```

El puerto es opcional (por defecto `COM7`). La ventana muestra los peces de la placa y permite alimentarlos, cambiar la luz y agregar o quitar peces.

## Estructura

| Archivo | Contenido |
|---|---|
| `pecera/pecera.ino` | Simulación, entradas, envío a la pantalla y microSD |
| `pecera/escena.cpp`, `escena.h` | Dibujo 3D |
| `pecera/audio.cpp`, `audio.h` | Mezclador y sonido generado |
| `pecera/tft_setup.h` | Configuración de TFT_eSPI |
| `pecera_pc.py` | Visor para PC |
