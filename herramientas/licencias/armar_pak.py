# -*- coding: utf-8 -*-
"""armar_pak — los íconos animados de las licencias Luna Roja y Sol Nova (06-dic-2026).

Arma `rnr_licencias_nuevas.pak` con UNA hoja `rnr_game/image/licencias_nuevas.tga` (512×256, 32 bits):
cuadros de CUADRO×CUADRO px, 8 por fila, primero los de Luna Roja y después los de Sol Nova.
La dibuja `dll_d3d9/fuente/licencias.c` en lugar del ícono de Luna (código 5) o Sol (código 7) según el nivel.

    python herramientas/licencias/armar_pak.py [--salida exe]

Los GIF (`luna_roja.gif`, `sol_nova.gif`) son del usuario. Se recorta el borde vacío común a todos los cuadros,
se centra en un cuadrado y se achica con LANCZOS. Escribe el pak en la carpeta de salida (por defecto `exe/`,
que ignora los .pak) e imprime los milisegundos de cada GIF para `[licencias]` de d3d9_proxy.ini.
"""
import argparse
import os
import struct
import sys

from PIL import Image, ImageSequence

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(os.path.dirname(AQUI))
sys.path.insert(0, os.path.join(RAIZ, "herramientas", "bonus_time"))
sys.path.insert(0, os.path.join(RAIZ, "herramientas"))
from armar_paks import escribir_pak  # noqa: E402

CUADRO = 64
ANCHO, ALTO = 512, 256
POR_FILA = ANCHO // CUADRO
RUTA = "rnr_game/image/licencias_nuevas.tga"
PAK = "rnr_licencias_nuevas.pak"
# (archivo, título, nativo): nativo = pixel art que va TAL CUAL (sin recortar ni escalar) en la esquina del cuadro.
# 06-dic: Sol Nova v2 (sin el anillo): la primera achicada a 21 px no le gustó al usuario.
GIFS = (("luna_roja.gif", "Luna Roja", False), ("sol_nova.gif", "Sol Nova", False))


def cuadros(ruta, nativo=False):
    im = Image.open(ruta)
    fr = [f.convert("RGBA") for f in ImageSequence.Iterator(im)]
    ms = [max(20, int(f.info.get("duration", im.info.get("duration", 100)) or 100))
          for f in ImageSequence.Iterator(Image.open(ruta))]
    if nativo:
        assert max(max(f.size) for f in fr) <= CUADRO
        return fr, ms
    caja = None
    for f in fr:
        b = f.getchannel("A").getbbox()
        if b:
            caja = b if caja is None else (min(caja[0], b[0]), min(caja[1], b[1]), max(caja[2], b[2]), max(caja[3], b[3]))
    lado = max(caja[2] - caja[0], caja[3] - caja[1])
    cx, cy = (caja[0] + caja[2]) // 2, (caja[1] + caja[3]) // 2
    sal = []
    for f in fr:
        lienzo = Image.new("RGBA", (lado, lado))
        lienzo.paste(f, (lado // 2 - cx, lado // 2 - cy))
        sal.append(lienzo.resize((CUADRO, CUADRO), Image.LANCZOS))
    return sal, ms


def tga(im):
    """TGA 32 bits sin comprimir, filas de abajo hacia arriba, con la cola TRUEVISION (como los del cliente)."""
    cab = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, im.width, im.height, 32, 8)
    r, g, b, a = im.transpose(Image.FLIP_TOP_BOTTOM).split()
    cola = b"\0" * 8 + b"TRUEVISION-XFILE.\0"
    return cab + Image.merge("RGBA", (b, g, r, a)).tobytes() + cola


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", default=os.path.join(RAIZ, "exe"))
    a = ap.parse_args()
    hoja = Image.new("RGBA", (ANCHO, ALTO))
    n = 0
    for nombre, titulo, nativo in GIFS:
        fr, ms = cuadros(os.path.join(AQUI, nombre), nativo)
        lado = fr[0].width if nativo else CUADRO
        print(f"{titulo}: cuadros {n}..{n + len(fr) - 1} ({len(fr)}), lado {lado}, ms por cuadro {ms}")
        for f in fr:
            hoja.paste(f, ((n % POR_FILA) * CUADRO, (n // POR_FILA) * CUADRO))
            n += 1
    assert n <= POR_FILA * (ALTO // CUADRO)
    os.makedirs(a.salida, exist_ok=True)
    hoja.save(os.path.join(a.salida, "licencias_nuevas_vista.png"))
    ruta = os.path.join(a.salida, PAK)
    escribir_pak(ruta, {RUTA: tga(hoja)})
    print(f"listo: {ruta} ({os.path.getsize(ruta):,} B)")


if __name__ == "__main__":
    main()
