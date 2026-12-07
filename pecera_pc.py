"""Pecera virtual en el PC, sincronizada con la Heltec por USB.

Uso: python pecera_pc.py [PUERTO]     (por defecto COM7)
"""
import math
import sys
import time
import tkinter as tk

import serial

PUERTO = sys.argv[1] if len(sys.argv) > 1 else "COM7"
ESCALA = 7
ANCHO, ALTO = 128 * ESCALA, 64 * ESCALA
COLORES = ["#ff7f11", "#ffd23f", "#ee4266", "#3bceac",
           "#b388ff", "#ff9ecd", "#7bd88f", "#f4f4f4"]


class Pecera:
    def __init__(self, raiz):
        self.raiz = raiz
        self.serie = None
        self.buffer = b""
        self.estado = None
        self.recibido = 0.0
        raiz.title("Pecera virtual - Heltec ESP32")
        raiz.resizable(False, False)
        self.lienzo = tk.Canvas(raiz, width=ANCHO, height=ALTO, highlightthickness=0)
        self.lienzo.pack()
        barra = tk.Frame(raiz)
        barra.pack(fill="x")
        for texto, c in [("Alimentar (A)", "a"), ("Luz (L)", "l"),
                         ("+ Pez", "+"), ("- Pez", "-")]:
            tk.Button(barra, text=texto, command=lambda c=c: self.enviar(c)).pack(
                side="left", padx=4, pady=4)
        self.info = tk.Label(barra, text="")
        self.info.pack(side="right", padx=8)
        for tecla in "al+-":
            raiz.bind(tecla, lambda e, c=tecla: self.enviar(c))
        self.ciclo()

    def desconectar(self):
        if self.serie:
            self.serie.close()
        self.serie = None

    def enviar(self, c):
        if self.serie:
            try:
                self.serie.write(c.encode())
            except serial.SerialException:
                self.desconectar()

    def leer(self):
        try:
            if self.serie is None:
                self.serie = serial.Serial(PUERTO, 115200, timeout=0, write_timeout=0.5)
            self.buffer += self.serie.read(4096)
        except serial.SerialException:
            self.desconectar()
            return
        *lineas, self.buffer = self.buffer.split(b"\n")
        for linea in reversed(lineas):  # solo interesa la mas reciente
            estado = self.interpretar(linea.decode(errors="ignore").strip())
            if estado:
                self.estado = estado
                self.recibido = time.monotonic()
                break

    @staticmethod
    def interpretar(linea):
        partes = linea.split(";")
        if len(partes) != 4 or partes[0] != "P":
            return None
        try:
            peces = [tuple(map(int, p.split(","))) for p in partes[2].split("|") if p]
            comida = [tuple(map(int, c.split(","))) for c in partes[3].split("|") if c]
        except ValueError:
            return None
        if any(len(p) != 4 for p in peces) or any(len(c) != 2 for c in comida):
            return None
        return partes[1] == "1", peces, comida

    def dibujar(self):
        l, e, t = self.lienzo, ESCALA, time.monotonic()
        luz, peces, comida = self.estado or (True, [], [])
        l.delete("all")
        l.config(bg="#1479b8" if luz else "#06182e")
        l.create_rectangle(0, ALTO - 4 * e, ANCHO, ALTO, fill="#d9b66f" if luz else "#5c4d33",
                           width=0)
        for a in (8, 14, 70, 118):
            puntos = []
            for i in range(0, 20, 2):
                puntos += [(a + 2 * math.sin(i * 0.4 + t * 1.6 + a)) * e, (61 - i) * e]
            l.create_line(puntos, fill="#2fa84f" if luz else "#16532a", width=7, smooth=True)
        for i in range(8):  # burbujas (decorativas)
            y = 60 - (t * 10 + i * 8) % 58
            x = 108 + 2 * math.sin(t * 2 + i)
            r = 3 + i % 3
            l.create_oval(x * e - r, y * e - r, x * e + r, y * e + r, outline="#cdefff")
        for x, y in comida:
            l.create_oval(x * e - 3, y * e - 3, x * e + 3, y * e + 3, fill="#8b4513", width=0)
        for i, (x, y, d, hambre) in enumerate(peces):
            self.pez(x * e, y * e, d, COLORES[i % len(COLORES)], t + i)
        if time.monotonic() - self.recibido > 1:
            l.create_text(ANCHO / 2, ALTO / 2, text=f"Esperando a la placa en {PUERTO}...",
                          fill="white", font=("Segoe UI", 16))
            self.info.config(text="Sin conexión")
        else:
            media = sum(p[3] for p in peces) / len(peces) if peces else 0
            self.info.config(text=f"Peces: {len(peces)}   Hambre media: {media:.0f}%")

    def pez(self, x, y, d, color, fase):
        l = self.lienzo
        cola = 5 * math.sin(fase * 9)
        l.create_polygon(x - d * 22, y, x - d * 42, y - 15 + cola, x - d * 42, y + 15 + cola,
                         fill=color, outline="")
        l.create_oval(x - 28, y - 18, x + 28, y + 18, fill=color, outline="")
        l.create_oval(x + d * 12 - 5, y - 10, x + d * 12 + 5, y, fill="white", outline="")
        l.create_oval(x + d * 14 - 2, y - 7, x + d * 14 + 2, y - 3, fill="black")

    def ciclo(self):
        self.leer()
        self.dibujar()
        self.raiz.after(50, self.ciclo)


if __name__ == "__main__":
    raiz = tk.Tk()
    Pecera(raiz)
    raiz.mainloop()
