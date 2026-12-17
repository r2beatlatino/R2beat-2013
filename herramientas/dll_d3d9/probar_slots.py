#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_slots — la tabla de los fondos animados (`fuente/d3d9_slots.ini` + `slots_tabla.c`), sin abrir el juego.

    python herramientas/dll_d3d9/probar_slots.py      # hace falta Zig 0.16.0 (en el PATH o en la variable ZIG), en Windows

  1. la dll entiende TODAS las líneas del archivo, y la copia que lleva adentro es ese mismo archivo;
  2. un archivo al lado agrega y reemplaza; los renglones rotos se saltan sin llevarse a los demás; con 0 cuadros se apaga.
Cada cosa va con su control al revés."""
import os
import shutil
import subprocess
import sys
import tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
TABLA = os.path.join(AQUI, "fuente", "d3d9_slots.ini")
CLASE, FORMA = {"asientos": 1, "tarjetas": 2}, {"bruma": 1, "flama": 2}
fallos = 0


def ok(cond, que):
    global fallos
    print(("  ok   " if cond else "  MAL  ") + que)
    fallos += not cond


def leer(texto):
    """la tabla leída acá, por otro camino que el de la dll"""
    out, clase = {}, None
    for r in texto.splitlines():
        r = r.split(";")[0].strip()
        if r.startswith("["):
            clase = r.strip("[]")
        elif r:
            item, resto = r.split("=")
            c = [x.strip() for x in resto.split(",")]
            a = clase == "asientos"
            out[(CLASE[clase], int(item))] = (int(c[0]), int(c[1]), int(c[2]) if a else 0, 0 if a else FORMA[c[2]],
                                              0 if a else int(c[3] == "blanco")) + (tuple(map(int, c[3:5])) if a and len(c) > 3 else (0, 0))
    return out


def main():
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    zig = os.environ.get("ZIG") or shutil.which("zig")
    if not zig or os.name != "nt":
        sys.exit("⛔ hace falta Windows y Zig 0.16.0 (en el PATH o en la variable ZIG)")
    esperada = leer(open(TABLA, encoding="utf-8").read())
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "slots_prueba.exe")
        r = subprocess.run([zig, "cc", "-target", "x86-windows-gnu", "-O1", "-o", exe, os.path.join(AQUI, "prueba", "slots_prueba.c"),
                            "-lkernel32", "-luser32"], capture_output=True, text=True, encoding="utf-8", errors="replace")
        if r.returncode:
            sys.exit("⛔ no compiló:\n" + r.stderr[-2000:])

        def dll(texto=None):
            ini = os.path.join(tmp, "d3d9_slots.ini")
            if os.path.exists(ini):
                os.remove(ini)
            if texto is not None:
                open(ini, "wb").write(texto if isinstance(texto, bytes) else texto.encode("utf-8"))
            s = subprocess.run([exe, tmp + os.sep], capture_output=True, text=True, encoding="utf-8", errors="replace")
            if s.returncode:
                return None, s.stderr
            n = [[int(x) for x in q.split()] for q in s.stdout.splitlines()]
            return {(q[0], q[1]): tuple(q[2:]) for q in n}, s.stderr

        print("1 · la tabla de fábrica (%d líneas)" % len(esperada))
        sola, dijo = dll()
        ok(sola == esperada, "la dll, sin archivo al lado, tiene exactamente las líneas de d3d9_slots.ini")
        ok("⚠" not in dijo, "y no le quedó ningún renglón sin entender")
        ok(sola != {**esperada, (1, 1): (1, 100, 0, 0, 0, 0, 0)}, "control: con una línea de más, la comparación da distinto")

        print("2 · el archivo de al lado")
        uno = sorted(k for k in esperada if k[0] == 1)[0][1]
        otra = sorted(k for k in esperada if k[0] == 2)[0][1]
        t, dijo = dll("﻿; nota\n[asientos]\n9900000 = 40, 2500, 6 ; nuevo\r\n%d=0\n# nota\n[tarjetas]\n 9900001=56 , 4000,flama , normal" % uno)
        ok(t.get((1, 9900000)) == (40, 2500, 6, 0, 0, 0, 0), "agrega un fondo nuevo")
        ok(t.get((2, 9900001)) == (56, 4000, 0, 2, 0, 0, 0), "agrega una tarjeta (espacios, sin salto de línea al final, con BOM)")
        ok((1, uno) not in t and (2, otra) in t, "con 0 cuadros apaga ESE y ningún otro")
        ok(len(t) == len(esperada) + 1, "los demás siguen de la tabla de fábrica")
        malo = ("[asientos]\n= 3, 4\nhola\n-5 = 3, 400, 1\n9900002 = 99999, 3000, 5\n9900003 = 30, 0, 5\n9900004 = 30, 3000\n"
                "9900005 = 30, 3000, 900\n99999999999999 = 30, 3000, 5\n[otra]\n9900006 = 30, 3000, 5\n"
                "[tarjetas]\n9900007 = 30, 3000, humo, blanco\n[asientos]\n9900008 = 30, 3000, 5\n")
        t, dijo = dll(malo)
        ok(t is not None and set(t) - set(esperada) == {(1, 9900008)}, "9 renglones rotos: se saltan y la línea buena de abajo entra")
        ok(dijo.count("no lo entiendo") == 9, "y cada uno queda anotado con su número (%d)" % dijo.count("no lo entiendo"))
        t, dijo = dll("[asientos]\n9900010 = 40, 2500, 6, -3, 15 ; corrida\n9900011 = 40, 2500, 6 , 4 ,-5\n"
                      "9900012 = 40, 2500, 6, 4\n9900013 = 40, 2500, 6, 4, 900\n9900014 = 40, 2500, 6, a, 2\n9900015 = 40, 2500, 6, -, 2\n"
                      "9900016 = 40, 2500, 6\n")
        ok(t.get((1, 9900010), ())[-2:] == (-3, 15) and t.get((1, 9900011), ())[-2:] == (4, -5), "la licencia corrida: los dos números, con signo")
        ok(t.get((1, 9900016), ())[-2:] == (0, 0), "y sin ellos, en su lugar")
        ok(set(t) - set(esperada) == {(1, 9900010), (1, 9900011), (1, 9900016)} and dijo.count("no lo entiendo") == 4,
           "control: uno solo, uno enorme o una letra se saltan y se anotan")
        for nombre, b in (("vacío", b""), ("basura", os.urandom(30000)), ("enorme", b"1" * 70000), ("sin fin", b"[asientos]\n15")):
            ok(dll(b)[0] == esperada, "archivo %s: queda la de fábrica" % nombre)
        t, _ = dll("[asientos]\n" + "".join("%d = 10, 1000, 0\n" % (2000000 + i) for i in range(2000)))
        ok(t is not None and len(t) == 1024, "2000 líneas: llena el cupo (1024) y no se pasa")

    print("todo bien" if not fallos else "⛔ %d fallo(s)" % fallos)
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
