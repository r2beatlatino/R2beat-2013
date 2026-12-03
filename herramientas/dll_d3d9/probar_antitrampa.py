#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_antitrampa — `fuente/antitrampa.c` sin el juego, en Windows.

    python herramientas/dll_d3d9/probar_antitrampa.py

Arma `prueba/antitrampa_prueba.c` (un programa x86 que incluye el mismo antitrampa.c y se vigila a sí mismo) con
Zig 0.16.0 (`ZIG` o el PATH) o, si no está, con `i686-w64-mingw32-clang`, y lo corre dos veces: limpio (el exe en
memoria tiene que ser igual al del disco) y con las trampas de mentira (un trainer que escribe por fuera, memoria
ejecutable ajena y un módulo «toolbit_prueba.dll», que es una copia de version.dll del sistema).
⚠ Sólo Windows: las pruebas de GitHub no lo corren (corren en Linux, sin compilador de C).
"""
import os
import shutil
import subprocess
import sys
import tempfile

AQUI = os.path.dirname(os.path.abspath(__file__))
PRUEBA = os.path.join(AQUI, "prueba", "antitrampa_prueba.c")


def compilador():
    zig = os.environ.get("ZIG") or shutil.which("zig")
    if zig:
        return [zig, "cc", "-target", "x86-windows-gnu", "-Wl,--no-dynamicbase"]
    clang = shutil.which("i686-w64-mingw32-clang")
    return [clang, "-Wl,--disable-dynamicbase"] if clang else None


def reto_de_memoria(exe):
    """Corre el modo «reto2» y compara cada respuesta con `antitrampa.reto2_esperado` (lo que hace el server)."""
    import re
    sys.path.insert(0, os.path.dirname(os.path.dirname(AQUI)))
    from servidor import antitrampa
    r = subprocess.run([exe, "reto2"], capture_output=True, text=True, encoding="utf-8", errors="replace")
    print(r.stdout, end="")
    with open(exe, "rb") as f:
        archivo = f.read()
    mal = r.returncode != 0
    base = re.search(r"base=([0-9A-F]{8})\n", r.stdout)
    if not base or int(base.group(1), 16) == 0x400000:
        print("  MAL  el exe de prueba no quedó reubicado (sin ASLR no se prueba la reubicación)")
        mal = True
    resp = {int(n, 16): (int(b, 16), h) for n, b, h in re.findall(r"reto2=([0-9A-F]{8}) base=([0-9A-F]{8}) h=([0-9a-f]{32})",
                                                                    r.stdout)}
    for n, debe, que in ((0xBEEF, True, "el server acepta la respuesta del código limpio (reubicado)"),
                         (0xBEF0, False, "revés: el server NO acepta la del código parcheado")):
        b, h = resp.get(n, (0, ""))
        bien = bool(h) and (antitrampa.reto2_esperado(archivo, n, b) == h) == debe
        print(f"  {'ok  ' if bien else 'MAL '} {que}")
        mal = mal or not bien
    return 1 if mal else 0


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:                                        # noqa: BLE001
        pass
    if os.name != "nt":
        print("⛔ esta prueba es sólo de Windows")
        return 1
    cc = compilador()
    if not cc:
        print("⛔ no encuentro Zig 0.16.0 ni i686-w64-mingw32-clang")
        return 1
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, "antitrampa_prueba.exe")
        r = subprocess.run(cc + ["-O2", "-o", exe, PRUEBA, "-luser32", "-lgdi32"],  # sin ASLR: así se compara con el disco
                           capture_output=True, text=True)
        if r.returncode:
            print("⛔ no compiló:\n" + (r.stderr or r.stdout)[-3000:])
            return 1
        modulo = os.path.join(tmp, "toolbit_prueba.dll")
        shutil.copy(os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "SysWOW64", "version.dll"), modulo)
        # ★ 18-nov: un d3dref9.dll JUNTO al juego (en una subcarpeta: el de Windows también se carga, por ruta)
        os.makedirs(os.path.join(tmp, "juego"))
        d3dref = os.path.join(tmp, "juego", "d3dref9.dll")
        shutil.copy(os.path.join(os.environ.get("SystemRoot", r"C:\Windows"), "SysWOW64", "d3dref9.dll"), d3dref)
        proceso = os.path.join(tmp, "cheatengine_prueba.exe")             # el mismo programa, con otro nombre
        shutil.copy(exe, proceso)
        if "--pantalla" in sys.argv:                                        # sólo mostrarla (para mirarla)
            return subprocess.run([exe, "pantalla"]).returncode
        fallas = 0
        # ★ 03-dic · el reto de memoria: armado CON ASLR (reubicado), contra la cuenta del server (antitrampa.py)
        reto = os.path.join(tmp, "antitrampa_reto2.exe")
        cc_aslr = [a for a in cc if "dynamicbase" not in a]
        r = subprocess.run(cc_aslr + ["-O2", "-o", reto, PRUEBA, "-luser32", "-lgdi32"], capture_output=True, text=True)
        print("── el reto de memoria (con ASLR)", flush=True)
        if r.returncode:
            print("⛔ no compiló:\n" + (r.stderr or r.stdout)[-3000:])
            fallas += 1
        else:
            fallas += reto_de_memoria(reto)
        for args in (["limpio"], [modulo, proceso, d3dref]):
            print(f"── {'limpio' if args == ['limpio'] else 'con trampas de mentira'}", flush=True)
            fallas += subprocess.run([exe] + args).returncode != 0
    print("\n→ TODO BIEN" if not fallas else "\n⛔ ALGO DIO MAL")
    return 1 if fallas else 0


if __name__ == "__main__":
    sys.exit(main())
