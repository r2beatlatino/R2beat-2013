#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""probar_crayones — el color del nombre y del círculo que manda el server es el que pinta la dll (17-dic-2026).

La marca del círculo recortaba el color a 15: del 16 en adelante (los Arcoíris, Galaxia, Fuego, Hielo, Oro) salía OTRO color."""
import os
import re
import sys

try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                            # noqa: BLE001
    pass
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
from servidor import catalogo, paquetes                      # noqa: E402

FUENTE = os.path.join(RAIZ, "herramientas", "dll_d3d9", "fuente")
MAL = []


def ok(bien, que):
    print(("  ok   " if bien else "  MAL  ") + que)
    if not bien:
        MAL.append(que)


def numero(archivo, nombre):
    return int(re.search(r"#define %s\s+(\d+)" % nombre, open(os.path.join(FUENTE, archivo), encoding="utf-8").read()).group(1))


def recortados(marca):
    """los colores de círculo que no viajan con SU letra"""
    original, mal = catalogo.color_circulo_de, []
    try:
        for c in sorted(set(catalogo.LAPICES_CIRCULO.values())):
            catalogo.color_circulo_de = lambda usn, ch=None, c=c: c
            if marca(c) != bytes([0x5E, 0x41 + c]):
                mal.append(c)
    finally:
        catalogo.color_circulo_de = original
    return mal


ok(not recortados(lambda c: paquetes._marca_circulo({"usn": 7})), "cada color de círculo viaja con su letra")
ok(recortados(lambda c: bytes([0x5E, 0x41 + (c & 0x0F)])), "control: con el recorte a 15 de antes, no")
ok(max(catalogo.LAPICES_CIRCULO.values()) < catalogo.COLORES_CIRCULO == numero("circulo_color.c", "CC_TOTAL"),
   "los colores de círculo del server son los de la dll (CC_TOTAL)")
ok(max(catalogo.LAPICES_APODO.values()) < catalogo.COLORES_APODO == numero("crayones.c", "CRA_COLORES") + 1,
   "los colores del nombre del server son los de la dll (CRA_COLORES)")
print("todo bien" if not MAL else "⛔ %d mal" % len(MAL))
sys.exit(1 if MAL else 0)
