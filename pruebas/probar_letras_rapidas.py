#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""probar_letras_rapidas — la cuenta rápida de los nombres con crayón pinta LO MISMO que la larga (28-dic-2026).

Compila pruebas/letras_banco.c con el estilos_texto.c de verdad y compara los 28 estilos píxel por píxel. Al revés: torcida a propósito
tiene que dar MAL. Con `vel`, además, cuánto se lleva cada parte (12 corredores con crayón):
    python pruebas/probar_letras_rapidas.py [vel]
Hace falta Windows y Zig 0.16.0 (en el PATH o en la variable ZIG), como para compilar la dll."""
import os
import shutil
import subprocess
import sys
import tempfile

try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                            # noqa: BLE001
    pass
AQUI = os.path.dirname(os.path.abspath(__file__))
FUENTE = os.path.join(os.path.dirname(AQUI), "herramientas", "dll_d3d9", "fuente")


def main():
    zig = os.environ.get("ZIG") or shutil.which("zig")
    if os.name != "nt" or not zig:
        print("SE SALTA: hace falta Windows y Zig 0.16.0 (variable ZIG)")
        return 0
    mal = 0
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as tmp:
        exe = os.path.join(tmp, "banco.exe")
        subprocess.run([zig, "cc", "-target", "x86-windows-gnu", "-O2", "-w", "-I", FUENTE, "-o", exe, os.path.join(AQUI, "letras_banco.c"),
                        "-ld3d9", "-luser32", "-lgdi32", "-lkernel32"], check=True)

        def correr(*a):
            r = subprocess.run([exe, *a], cwd=tmp, capture_output=True, text=True, encoding="utf-8", errors="replace")
            return r.returncode, r.stdout

        for args, espero, que in ((("igual",), 0, "la rápida pinta lo mismo que la larga"), (("igual", "torcido"), 2, "al revés: torcida, se nota")):
            sale, texto = correr(*args)
            bien = sale == espero
            mal += not bien
            print("  %s %s — %s" % ("ok  " if bien else "MAL ", que, texto.strip().splitlines()[-1] if texto.strip() else "sin salida"))
        if "vel" in sys.argv:
            print("\n".join(x for x in correr("vel", "11")[1].splitlines() if "medir" in x))
    print("TODO BIEN" if not mal else "HAY %d MAL" % mal)
    return 1 if mal else 0


if __name__ == "__main__":
    sys.exit(main())
