# -*- coding: utf-8 -*-
"""armar_misiones — las misiones de licencia LUNA ROJA (0x0F05) y SOL NOVA (0x0F06) (06-dic-2026).

Arma dos paks (uno por carpeta raíz, como pide el exe):
    rnr_script_licencias.pak   rnr_script/mission/3845.txt, 3846.txt   (el guion: carrera contra un NPC)
    rnr_ui_lt_licencias.pak    rnr_ui_lt/rnr_mission/3845.bmp, 3845_done.bmp, 3846.bmp, 3846_done.bmp (las tarjetas)

    python herramientas/licencias/armar_misiones.py [--cliente CARPETA_DEL_JUEGO] [--salida exe]

Lee del cliente (sólo lee) el guion de la licencia Sol (3844.txt, de rnr_script.pak) como molde —los nombres de las
animaciones van en EUC-KR y se copian tal cual— y las tarjetas de fábrica Luna (3842) y Sol (3844) de rnr_ui_LT001.pak.
La dll (`dll_d3d9/fuente/licencias.c`) monta el guion y agrega las tarjetas; el server paga (MISIONES_PROPIAS).
"""
import argparse
import os
import re
import sys
from io import BytesIO

from PIL import Image, ImageDraw, ImageEnhance, ImageFont, ImageSequence

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(os.path.dirname(AQUI))
sys.path.insert(0, os.path.join(RAIZ, "herramientas", "bonus_time"))
sys.path.insert(0, os.path.join(RAIZ, "herramientas"))
import pak  # noqa: E402
from armar_paks import escribir_pak  # noqa: E402
from armar_pak import tga  # noqa: E402

CLIENTE = r"D:\eñe2bit\N2launcher\R2beat2013"
MAGENTA = (255, 0, 255)

# Cada misión (decidido con el usuario, 06-dic): rival, canción, precisión y si además hay que GANAR.
#   Luna Roja: Sue (10120906, sin animaciones propias de NPC: usa las genéricas «_girl»), Shooting Star de Kimjunseo
#              (7407, nivel 12), precisión ≥ 95 % y basta con LLEGAR.
#   Sol Nova:  Lindsey (130903, con sus animaciones), JUMP OVER (826, nivel 17), precisión ≥ 95 % y GANAR (Rank="1").
#   ⚠ El texto pasa por un printf del juego: NUNCA un «%» (salió «95 275e»); se escribe «por ciento».
#   Luna Roja es PRUEBA DE PRECISIÓN (Count=36000, como la 256 de Silver): Sue no corta la carrera, cuenta llegar.
#   Las dos en el MAPA TODO OSCURO (stage 99 = MAPA_OSCURO del server, el de «.oscuro»).
#   Las Ani van en EUC-KR (los nombres del juego); las charlas, en cp1252. «Face» = la cara del personaje.
MISIONES = (
    {"mascara": 0x0F05, "archivo": "3845", "molde": "3842", "gif": "luna_roja.gif", "nombre": "LUNA ROJA",
     "char": 10120906, "npc": "Sue", "musica": 7407, "stage": 99, "precision": 95, "rank": 0, "boost": 40, "count": 36000,
     "charlas": (
         (0, "인사_girl", "¡Hola! Soy Sue.\nEsta noche la luna se tiñó de rojo."),
         (2, "웃음_girl", "Dicen que sólo los mejores\npueden alcanzarla."),
         (0, "의문_girl", "¿Crees que puedes?"),
         (2, "좋아_girl", "Llega a la meta con una precisión\nde 95 por ciento o más y la licencia\nLuna Roja será tuya."),
         (2, "고_girl", "¡Empecemos!"),
     )},
    {"mascara": 0x0F06, "archivo": "3846", "molde": "3844", "gif": "sol_nova.gif", "nombre": "SOL NOVA",
     "char": 130903, "npc": "Lindsey", "musica": 826, "stage": 99, "precision": 95, "rank": 1, "boost": 45, "count": 1,
     "charlas": (
         (2, "린제이_인사", "Llegaste lejos...\nya eres un Sol."),
         (2, "린제이_웃음", "Pero una Sol Nova\nbrilla aún más fuerte."),
         (0, "의문_girl", "Esta vez no te dejaré ganar\ntan fácil."),
         (2, "린제이_웃음", "Gáname con una precisión\nde 95 por ciento o más y la licencia\nSol Nova será tuya."),
         (2, "린제이_고", "¡A correr!"),
     )},
)
PREMIO = {0x0F05: "Premio:\n50 000 RCoin", 0x0F06: "Premio:\n150 000 RCoin"}


def leer(cliente, nombre_pak, archivo):
    ruta = os.path.join(cliente, nombre_pak)
    for nombre, tipo, off, guardado, original in pak.tabla(ruta):
        if tipo == 1 and nombre.lower() == archivo.lower():
            with open(ruta, "rb") as f:
                f.seek(off)
                c = f.read(guardado)
            return c if guardado == original else pak.descomprimir(c, original)
    raise FileNotFoundError(f"{archivo} no está en {ruta}")


def guion(molde, m):
    """El guion: la cabecera <Mission> de la licencia Sol (3844, por sus SkateVel/SkateTime/Stage) con otro rival,
    otra canción, la precisión y —si hay que ganar— Rank="1"; las charlas se arman de cero (Ani EUC-KR, texto cp1252)."""
    cab = re.search(rb"<Mission.*?</Mission>", molde, re.S).group(0)
    cab = re.sub(rb'Char="\d+"', b'Char="%d"' % m["char"], cab)
    cab = re.sub(rb'Name="[^"]*"', b'Name="' + m["npc"].encode("cp1252") + b'"', cab, count=1)
    cab = re.sub(rb'Count="\d+"', b'Count="%d"' % m["count"], cab)   # 1 = carrera · 36000 = prueba de precisión (como la 256)
    cab = re.sub(rb'Stage="\d+"', b'Stage="%d"' % m["stage"], cab)
    cab = re.sub(rb'Music="\d+"', b'Music="%d"' % m["musica"], cab)
    cab = re.sub(rb'Accuracy="\d+"', b'Accuracy="%d"' % m["precision"], cab)
    if m["rank"]:
        cab = cab.replace(b'Accuracy=', b'Rank="%d" Accuracy=' % m["rank"], 1)
    nombre = m["nombre"].title()
    succ = f"¡Misión cumplida!~Has obtenido la licencia {nombre}.".replace("~", "\\n").encode("cp1252")
    if m["rank"]:
        fail = f"¡Misión fallida!~Hay que ganar con 95 por ciento~de precisión.~Ok : Reintentarlo   Salir : Terminar"
    else:
        fail = f"¡Misión fallida!~Hay que llegar con 95 por ciento~de precisión.~Ok : Reintentarlo   Salir : Terminar"
    fail = fail.replace("~", "\\n").encode("cp1252")
    cab = re.sub(rb'Succ="[^"]*"', lambda x: b'Succ="' + succ + b'"', cab)
    cab = re.sub(rb'Fail="[^"]*"', lambda x: b'Fail="' + fail + b'"', cab)
    r = [b'<?xml version="1.0" encoding="euc-kr" ?>', b"", cab, b"", b'<AI Boost="%d"></AI>' % m["boost"], b""]
    for cara, ani, texto in m["charlas"]:
        r += [b'<Data Frame="0" Slot="3" Face="%d" Ani="' % cara + ani.encode("euc-kr") + b'" Talk="'
              + texto.replace("\n", "\\n").encode("cp1252") + b'">', b"</Data>"]   # el juego lee «\n» literal
    r += [b'<Data Frame="0" Slot="3" Action="8">', b"</Data>", b'<Data Frame="0" Slot="3" Focus="1">', b"</Data>",
          b'<Data Frame="0" Slot="2" Race="1">', b"</Data>", b""]
    return b"\r\n".join(r)


def fuente(tam):
    for f in ("ariblk.ttf", "arialbd.ttf"):
        try:
            return ImageFont.truetype(f, tam)
        except OSError:
            pass
    return ImageFont.load_default()


def texto_con_borde(d, xy, txt, f, relleno, borde, ancho=2):
    x, y = xy
    for dx in range(-ancho, ancho + 1):
        for dy in range(-ancho, ancho + 1):
            if dx or dy:
                d.text((x + dx, y + dy), txt, font=f, fill=borde, anchor="mm")
    d.text((x, y), txt, font=f, fill=relleno, anchor="mm")


def tarjeta(molde_bmp, gif, nombre, premio, matiz):
    """La tarjeta de fábrica recoloreada (matiz), con el ícono animado (1er cuadro) y el nombre nuevo.
    Medidas (de 3842/3844, 256×128): tarjeta 28..228 × 14..114 · cuadro del ícono 34..116 × 21..106 ·
    nombre 128..212 × 46..74 · leyenda 126..214 × 76..106. El fondo es un degradé VERTICAL: se tapa fila por fila."""
    im = Image.open(BytesIO(molde_bmp)).convert("RGB")
    fondo = [[im.getpixel((x, y)) == MAGENTA for x in range(im.width)] for y in range(im.height)]
    h, s, v = im.convert("HSV").split()
    h = h.point(lambda p: (p + matiz) % 256)
    im = Image.merge("HSV", (h, s, v)).convert("RGB")
    d = ImageDraw.Draw(im)
    # el cuadro del ícono: degradé radial del color del borde y el GIF encima, grande
    x0, y0, x1, y1 = 38, 25, 113, 102
    borde = im.getpixel((36, 63))
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    for y in range(y0, y1):
        for x in range(x0, x1):
            r = min(1.0, (((x - cx) / (x1 - x0)) ** 2 + ((y - cy) / (y1 - y0)) ** 2) ** 0.5 * 1.6)
            im.putpixel((x, y), tuple(int(255 * (1 - r) * 0.55 + c * (0.45 + 0.55 * r)) for c in borde))
    g = Image.open(os.path.join(AQUI, gif))
    cuadro = next(ImageSequence.Iterator(g)).convert("RGBA")
    cuadro = cuadro.crop(cuadro.getchannel("A").getbbox())
    esc = (x1 - x0 + 4) / max(cuadro.size)
    cuadro = cuadro.resize((max(1, int(cuadro.width * esc)), max(1, int(cuadro.height * esc))), Image.LANCZOS)
    im.paste(cuadro, (int(cx - cuadro.width / 2), int(cy - cuadro.height / 2)), cuadro)
    # el nombre y la leyenda: cada fila con el color de su borde izquierdo del panel
    for (zx0, zy0, zx1, zy1) in ((126, 45, 215, 75), (124, 75, 217, 107)):
        for y in range(zy0, zy1):
            c = im.getpixel((zx0 - 2, y))
            d.line([(zx0, y), (zx1, y)], fill=c)
    oscuro = tuple(int(c * 0.35) for c in im.getpixel((170, 32)))
    texto_con_borde(d, (170, 60), nombre, fuente(15 if len(nombre) > 6 else 20), (255, 255, 255), oscuro, 2)
    for i, renglon in enumerate(premio.split("\n")):
        d.text((170, 84 + 14 * i), renglon, font=fuente(11), fill=oscuro, anchor="mm")
    for y in range(im.height):                                     # el magenta de fábrica queda magenta
        for x in range(im.width):
            if fondo[y][x]:
                im.putpixel((x, y), MAGENTA)
    gris = ImageEnhance.Brightness(ImageEnhance.Color(im).enhance(0.0)).enhance(0.85)
    for y in range(im.height):
        for x in range(im.width):
            if fondo[y][x]:
                gris.putpixel((x, y), MAGENTA)
    return im, gris


def retrato_sue(corte=945, alto_arriba=165):
    """rnr_mission/img_sue.tga: el retrato del cartel de la misión (256×256 como img_king.tga: ocupa 13..242 × 3..253).
    El exe elige el retrato por el personaje (0x557D49: Marie/Lindsey/Silver/Naree; el resto, King); la dll
    (licencias.c, lic_retrato_iniciar) agrega Sue (10120906) -> este archivo. La imagen es del usuario (06-dic).
    ⚠ El juego escribe «Licencia Luna Roja» SIEMPRE en y≈183 (en King cae en la caja verde, bajo el círculo). En la de
    Sue el círculo baja más: se parte en `corte` (el borde de abajo del círculo, en px del original) y el círculo va
    más chico (`alto_arriba` px) y la caja roja se estira hasta abajo, para que el texto caiga adentro de la caja."""
    im = Image.open(os.path.join(AQUI, "sue_retrato.webp")).convert("RGBA")
    im = im.crop(im.getchannel("A").getbbox())
    esc = alto_arriba / corte
    ancho = round(im.width * esc)
    arriba = im.crop((0, 0, im.width, corte)).resize((ancho, alto_arriba), Image.LANCZOS)
    abajo = im.crop((0, corte, im.width, im.height)).resize((ancho, 253 - 3 - alto_arriba), Image.LANCZOS)
    hoja = Image.new("RGBA", (256, 256))
    x = 128 - ancho // 2
    hoja.alpha_composite(abajo, (x, 3 + alto_arriba))
    hoja.alpha_composite(arriba, (x, 3))
    return hoja


def bmp(im):
    b = BytesIO()
    im.save(b, "BMP")
    return b.getvalue()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cliente", default=CLIENTE)
    ap.add_argument("--salida", default=os.path.join(RAIZ, "exe"))
    ap.add_argument("--facil", action="store_true",
                    help="SÓLO PARA PROBAR: precisión 1 por ciento, rival sin turbo y mapa 101 sin obstáculos. ⛔ No subir.")
    a = ap.parse_args()
    molde = leer(a.cliente, "rnr_script.pak", "rnr_script/mission/3844.txt")
    guiones, tarjetas, vistas = {}, {}, []
    matices = {0x0F05: 108, 0x0F06: 170}          # azul -> rojo · naranja -> violeta (el sol dorado resalta)
    for m in MISIONES:
        n = m["archivo"]
        assert int(n) == m["mascara"]
        guiones[f"rnr_script/mission/{n}.txt"] = guion(molde, dict(m, precision=1, boost=0, stage=101) if a.facil else m)
        im, gris = tarjeta(leer(a.cliente, "rnr_ui_LT001.pak", f"rnr_ui_lt/rnr_mission/{m['molde']}.bmp"),
                           m["gif"], m["nombre"], PREMIO[m["mascara"]], matices[m["mascara"]])
        tarjetas[f"rnr_ui_lt/rnr_mission/{n}.bmp"] = bmp(im)
        tarjetas[f"rnr_ui_lt/rnr_mission/{n}_done.bmp"] = bmp(gris)
        vistas += [im, gris]
    sue = retrato_sue()
    tarjetas["rnr_ui_lt/rnr_mission/img_sue.tga"] = tga(sue)
    os.makedirs(a.salida, exist_ok=True)
    fondo = Image.new("RGBA", sue.size, (40, 40, 40, 255))
    fondo.alpha_composite(sue)
    fondo.save(os.path.join(a.salida, "licencias_retrato_sue_vista.png"))
    escribir_pak(os.path.join(a.salida, "rnr_script_licencias.pak"), guiones)
    escribir_pak(os.path.join(a.salida, "rnr_ui_lt_licencias.pak"), tarjetas)
    v = Image.new("RGB", (sum(i.width + 6 for i in vistas), vistas[0].height), "white")
    x = 0
    for i in vistas:
        v.paste(i, (x, 0))
        x += i.width + 6
    v.save(os.path.join(a.salida, "licencias_tarjetas_vista.png"))
    for k, t in guiones.items():
        print(k, len(t), "B")
    print("listo:", os.path.join(a.salida, "rnr_script_licencias.pak"), "y rnr_ui_lt_licencias.pak")


if __name__ == "__main__":
    main()
