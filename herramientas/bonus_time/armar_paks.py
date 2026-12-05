# -*- coding: utf-8 -*-
"""armar_paks — el cartel «BONUS TIME» del resultado (05-dic, anonimo03: «podemos hacer otro cartel que diga bonus time»).

Arma UN pak nuevo para la LISTA del launcher (la de prueba). ⛔ No va al repo (`*.pak` está en .gitignore):

    rnr_ui_lt_bonus_time.pak     rnr_ui_lt/rnr_game/image/04.tga = la de fábrica, con el «Bono Duplicar» (recorte 81 de
                                 `04.spr`, 138×86 en 134,5) cambiado por el cartel «BONUS TIME». Lo demás, igual.

★ El server manda los bonos 7 (columna EXP) y 8 (columna RCoin); `bonus.xml` de fábrica ya los dibuja con ESE recorte
  (Image 0 frame 81). ⇒ no hace falta tocar `bonus.xml`: con el pak dicen «BONUS TIME», sin él «Bono Duplicar».
⛔ POR QUÉ NO SE TOCA `bonus.xml` (lo vio anonimo03 el 05-dic: salía «Bono Duplicar»): los archivos de `rnr_script/` se
  leen SÓLO de los paks montados como guion (`0x67AE70(ruta, 1)`, ver `dll_d3d9/fuente/mision_nueva.c`); un
  `rnr_script_….pak` suelto en la carpeta no pisa al de fábrica. Las IMÁGENES sí: los `*.pak` se montan ordenados por
  nombre y gana el último (medido, `dll_d3d9/fuente/isla_hora.c`) ⇒ `rnr_ui_lt_bonus_time.pak` pisa a `rnr_ui_LT001.pak`.
⚠ Todo lo que el cliente dibuje con ese recorte dice «BONUS TIME» (los bonos 4, 7 y 8; el server no manda el 4).
★ El cartel NO está pintado a mano: son las letras B·O·N·U·S·T·I·M·E de la hoja de mayo del propio cliente, con un
  resplandor y las estrellas doradas del «grand prix».
⛔ Sólo LEE la carpeta del juego. Escribe en la carpeta de salida (por defecto `exe/`, que ignora los .pak).

    python herramientas/bonus_time/armar_paks.py --cliente "D:/eñe2bit/R2beat2013_PRUEBA"
"""
import argparse
import io
import os
import re
import sys

from PIL import Image, ImageFilter

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(AQUI))
import pak  # noqa: E402  (el lector del repo)

HOJA = "rnr_ui_lt/rnr_ui/multi/bonus_2013_01"          # de donde salen las letras
IMAGEN = "rnr_ui_lt/rnr_game/image/04"                  # la de «Bono Duplicar» (Image 0 de bonus.xml)
RECORTE = (134, 5, 138, 86)                             # su recorte 81: x, y, ancho, alto
PAK = "rnr_ui_lt_bonus_time.pak"
# las letras en la hoja de mayo: (x, y, ancho, alto) — sus recortes en `bonus_2013_01.spr`
LETRAS = {"S": (1, 3, 73, 73), "E": (79, 3, 73, 73), "U": (233, 3, 73, 73), "N": (310, 3, 73, 73),
          "O": (386, 4, 76, 72), "I": (156, 79, 73, 73), "B": (3, 156, 71, 71), "T": (80, 157, 73, 70),
          "M": (155, 156, 76, 71)}
ALTO = 76                      # las letras, como los otros carteles del resultado (Bono Duplicar 86, Bono Pareja 78)
ALTO_FINAL = 92                # ya con el brillo y las estrellas alrededor
ESTRELLAS = "rnr_ui_lt/rnr_ui/multi/04_3_kr.tga"   # las estrellas doradas del «grand prix» (Puntos de círculo)
FRAME = 81                     # el recorte de «Bono Duplicar» en 04.spr (bonos 4, 7 y 8)


def _letra(hoja, c):
    x, y, w, h = LETRAS[c]
    im = hoja.crop((x, y, x + w, y + h))
    bb = im.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    return im.crop((bb[0], 0, bb[2], h))


def _palabra(hoja, txt, solape=9):
    ls = [_letra(hoja, c) for c in txt]
    im = Image.new("RGBA", (sum(l.width for l in ls) - solape * (len(ls) - 1), max(l.height for l in ls)))
    x = 0
    for l in ls:
        im.alpha_composite(l, (x, (im.height - l.height) // 2))
        x += l.width - solape
    return im


def cartel(hoja):
    """«BONUS» arriba y «TIME» abajo, con las letras de la hoja, a `ALTO` px."""
    a, b = _palabra(hoja, "BONUS"), _palabra(hoja, "TIME")
    w, h = max(a.width, b.width), a.height + b.height - 14
    im = Image.new("RGBA", (w, h))
    im.alpha_composite(a, ((w - a.width) // 2, 0))
    im.alpha_composite(b, ((w - b.width) // 2, a.height - 14))
    return im.resize((round(im.width * ALTO / im.height), ALTO), Image.LANCZOS)


def _solo_estrella(im):
    """Fuera los rayos grises semitransparentes que quedan cortados en el borde del recorte."""
    px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = px[x, y]
            if abs(r - g) < 25 and abs(g - b) < 25 and a < 250:
                px[x, y] = (0, 0, 0, 0)
    return im


def con_brillo(c, hoja_estrellas):
    """★ 05-dic, anonimo03: «que brille o algo parecido». Un resplandor blanco-dorado alrededor de las letras y las
    estrellas doradas del propio cliente (las del «grand prix»): dos arriba a la derecha y una abajo a la izquierda."""
    oro = _solo_estrella(hoja_estrellas.crop((468, 170, 502, 188)))
    oro = oro.resize((int(oro.width * 1.5), int(oro.height * 1.5)), Image.LANCZOS)
    una = _solo_estrella(hoja_estrellas.crop((471, 173, 485, 187))).resize((22, 22), Image.LANCZOS)
    m = 14
    w, h = c.width + 2 * m, c.height + 2 * m
    im = Image.new("RGBA", (w, h))
    a = Image.new("L", (w, h))
    a.paste(c.getchannel("A"), (m, m))
    halo = Image.new("RGBA", (w, h), (255, 248, 200, 0))
    halo.putalpha(a.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(5)).point(lambda v: min(255, int(v * 1.1))))
    im.alpha_composite(halo)
    im.alpha_composite(c, (m, m))
    im.alpha_composite(oro, (w - oro.width, 0))
    im.alpha_composite(una, (6, h - una.height - 6))
    return im.resize((round(w * ALTO_FINAL / h), ALTO_FINAL), Image.LANCZOS)


def _tga(im, original):
    """TGA de 32 bits como los del cliente: la MISMA cabecera y cola que el original, filas de abajo hacia arriba."""
    cab, cola = original[:18], original[-26:]
    assert cab[2] == 2 and cab[16] == 32 and cola.startswith(b"\0" * 8) and b"TRUEVISION-XFILE" in cola
    assert (cab[12] | cab[13] << 8, cab[14] | cab[15] << 8) == im.size
    filas = im.transpose(Image.FLIP_TOP_BOTTOM) if not cab[17] & 0x20 else im
    r, g, b_, a = filas.split()
    return cab + Image.merge("RGBA", (b_, g, r, a)).tobytes() + cola


def armar(cliente, salida, escritor):
    """-> (el pak, el cartel como quedó en la imagen)."""
    P = pak.Paks(cliente)
    hoja = Image.open(io.BytesIO(P.sacar(HOJA + ".tga"))).convert("RGBA")
    c = con_brillo(cartel(hoja), Image.open(io.BytesIO(P.sacar(ESTRELLAS))).convert("RGBA"))

    spr = P.sacar(IMAGEN + ".spr").decode("cp949")
    cuts = re.findall(r'<Cut Width="(\d+)" Height="(\d+)"(?: X="(\d+)" Y="(\d+)")?', spr)
    w, h, x, y = (int(v) for v in cuts[FRAME])
    assert (x, y, w, h) == RECORTE, f"el recorte {FRAME} de 04.spr cambió: {(x, y, w, h)}"
    tga0 = P.sacar(IMAGEN + ".tga")
    hoja04 = Image.open(io.BytesIO(tga0)).convert("RGBA")
    k = min(w / c.width, h / c.height)
    c = c.resize((round(c.width * k), round(c.height * k)), Image.LANCZOS)
    hoja04.paste((0, 0, 0, 0), (x, y, x + w, y + h))                     # fuera «Bono Duplicar»
    hoja04.alpha_composite(c, (x + (w - c.width) // 2, y + (h - c.height) // 2))

    sys.path.insert(0, os.path.dirname(os.path.dirname(escritor)))
    from r2studio.formats.pak import write_pak  # el escritor del Avatar Studio (LZ verificado)
    os.makedirs(salida, exist_ok=True)
    ui = os.path.join(salida, PAK)
    write_pak(ui, {IMAGEN + ".tga": _tga(hoja04, tga0)}, overwrite=True)
    return ui, c


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cliente", default="D:/eñe2bit/R2beat2013_PRUEBA")
    ap.add_argument("--salida", default=os.path.join(os.path.dirname(os.path.dirname(AQUI)), "exe"))
    ap.add_argument("--escritor", default=None, help="carpeta r2studio/formats del Avatar Studio")
    ap.add_argument("--muestra", default=None, help="guardar el cartel en este PNG (fuera del repo: el repo no lleva PNG)")
    a = ap.parse_args()
    esc = a.escritor or os.path.join(a.cliente, "R2BeatAvatarStudio/python_ref/r2studio/formats")
    ui, c = armar(a.cliente, a.salida, esc)
    if a.muestra:
        c.save(a.muestra)
    print(f"cartel {c.width}x{c.height} · {ui}")


if __name__ == "__main__":
    main()
