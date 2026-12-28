#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_codigos_rearmables — los códigos de ítem que el CLIENTE puede leer (30-nov-2026).

El cliente no usa el código entero de la tienda: lo REARMA desde tres campos de la fila (0x512170):
    código = (c0 + 10 * (100 * (p2 // 1000) + c1)) * 10000 + p2 % 1000
y con el reparto canónico eso da `(código // 10000) * 10000 + código % 1000`: el dígito de los MILES siempre sale 0.
Un ítem con ese dígito distinto de 0 (el Crayón Tecno Azul era 1001000) el cliente lo busca como OTRO (1000000), no
lo encuentra y no aparece en el inventario. Además `p2` es de 16 bits: `código // 10000000` no puede pasar de 65.

    §1 los crayones del server (`catalogo.LAPICES_APODO` / `LAPICES_CIRCULO`) se pueden rearmar
    §2 los de la dll (`g_cra_nuevos` de `crayones.c`) también, y son los mismos que los del server
    §3 los fondos de `d3d9_slots.ini`, y los crayones, son de tipo 10: si no, el juego no los marca (28-dic)
    ⟲ el control al revés: 1001000..1001003 (los del Wardrobe del 29-nov) NO se pueden rearmar

    python pruebas/probar_codigos_rearmables.py
"""
import os
import re
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass

from servidor import catalogo                                    # noqa: E402

ok = []


def chequear(nombre, c):
    ok.append(bool(c))
    print("  %s %s" % ("✅" if c else "⛔", nombre))


def rearmado(codigo):
    """Lo que lee el cliente, con la cola armada como la arman las herramientas (reparto canónico)."""
    x = codigo // 10000
    c0, c1, p2 = x % 10, (x // 10) % 100, (x // 1000) * 1000 + codigo % 1000
    if p2 > 0xFFFF:
        return None
    return (c0 + 10 * (100 * (p2 // 1000) + c1)) * 10000 + p2 % 1000


def malos(codigos):
    return sorted(c for c in codigos if rearmado(c) != c)


print("§1 los crayones del server")
srv = set(catalogo.LAPICES_APODO) | set(catalogo.LAPICES_CIRCULO)
chequear("hay crayones para mirar (%d)" % len(srv), len(srv) > 20)
chequear("todos se pueden rearmar %s" % (malos(srv) or ""), not malos(srv))

print("§2 los de la dll")
fuente = open(os.path.join(RAIZ, "herramientas", "dll_d3d9", "fuente", "crayones.c"), encoding="utf-8").read()
bloque = re.search(r"g_cra_nuevos\[\]\[2\] = \{(.*?)\};", fuente, re.S)
dll = {int(c): int(e) for c, e in re.findall(r"\{\s*(\d+),\s*(\d+)\s*\}", bloque.group(1))} if bloque else {}
chequear("la tabla de la dll se lee (%d)" % len(dll), len(dll) >= 7)
chequear("todos se pueden rearmar %s" % (malos(dll) or ""), not malos(dll))
chequear("cada uno con el mismo color que en el server",
         all(catalogo.LAPICES_APODO.get(c) == e for c, e in dll.items()))

print("§3 los fondos, las tarjetas y los crayones pueden quedar MARCADOS (28-dic)")
# El cliente saca el tipo del código (0x50E0B0: código % 10.000.000 // 100.000) y sólo guarda «en uso» los de tipo 10
# (0x48E830). Un 15xxxxx se ponía, pero nunca quedaba marcado en el armario.
def sin_marca(codigos):
    return sorted(c for c in codigos if c % 10_000_000 // 100_000 != 10)


tabla = open(os.path.join(RAIZ, "herramientas", "dll_d3d9", "fuente", "d3d9_slots.ini"), encoding="utf-8").read()
fondos = {int(c) for c in re.findall(r"(?m)^(\d+)\s*=", tabla)}
chequear("la tabla de los fondos se lee (%d)" % len(fondos), len(fondos) > 80)
chequear("todos son de tipo 10 %s" % (sin_marca(fondos | srv | set(dll)) or ""), not sin_marca(fondos | srv | set(dll)))
chequear("y se pueden rearmar %s" % (malos(fondos) or ""), not malos(fondos))

print("⟲ el control al revés")
chequear("1001000..1001003 NO se pueden rearmar (el cliente lee 1000000..1000003)",
         [rearmado(c) for c in range(1001000, 1001004)] == list(range(1000000, 1000004)))
chequear("un código de 8 cifras con los miles en 0 sí (11000686, el slot animado)", rearmado(11000686) == 11000686)
chequear("un 15xxxxx SÍ se detecta (y un 10xxxxx y un 110xxxxx pasan)", sin_marca({1500000, 1000154, 11000074}) == [1500000])
chequear("uno que no entra en 16 bits tampoco (660000000)", rearmado(660000000) is None)

print("\n%s" % ("→ TODO BIEN" if all(ok) else "→ ⛔ ALGO FALLA"))
sys.exit(0 if all(ok) else 1)
