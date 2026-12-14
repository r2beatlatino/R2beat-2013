# -*- coding: utf-8 -*-
"""armar_paks — el cartel «BONUS TIME» del resultado (05-dic, anonimo03: «podemos hacer otro cartel que diga bonus time»).

Arma UN pak nuevo para la LISTA del launcher (la de prueba). ⛔ No va al repo (`*.pak` está en .gitignore):

    rnr_ui_lt_bonus_time.pak     rnr_ui_lt/rnr_game/image/04.tga = la de fábrica, con el «Bono Duplicar» (recorte 81 de
                                 `04.spr`, 138×86 en 134,5) cambiado por el cartel «BONUS TIME». Lo demás, igual.
                                 rnr_ui_lt/rnr_ui/multi/04_3_kr.tga = la de fábrica, con «Bonus de pascua» (recorte 36)
                                 cambiado por el GIF «EXP x2» y «Evento Bono» (recorte 1) por el GIF «RCOIN».
                                 rnr_ui_lt/rnr_ui/gacha/gacha_bonus.tga = con «Bonificación de Carácter Nv.2 / Nv.3»
                                 (recortes 2 y 3) cambiados por los GIF «Bono Soplón» y «Bono Sapo».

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

    python herramientas/bonus_time/armar_paks.py --cliente "D:/eñe2bit/R2beat2013_PRUEBA"  (los GIF: --gif-exp / --gif-rcoin)
"""
import argparse
import io
import os
import re
import struct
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
# ★ 05-dic, anonimo03 (pasó dos GIF): «bonus Time: cuando se habilitan los 2 exp y rcoin. expx2: cuando solo se habilita
#   el x2 de exp  rcoin: cuando solo esta habilitada el x2 de rcoin». Van en la hoja 04_3_kr (Image 5 de bonus.xml), en
#   dos recortes que el server no usa: el 36 «Bonus de pascua» (bono 126, columna EXP) y el 1 «Evento Bono» (bono 51,
#   columna RCoin). Los GIF son del usuario y NO van al repo: se pasan con --gif-exp / --gif-rcoin.
HOJA_EVENTO = "rnr_ui_lt/rnr_ui/multi/04_3_kr"
HOJA_GACHA = "rnr_ui_lt/rnr_ui/gacha/gacha_bonus"
# ★ 05-dic, anonimo03 (otros dos GIF): «bono soplon y bono sapo que te dan 1000 de exp cada uno», al azar y con horario
#   desde el panel (`servidor/bonos_azar.py`). Van en la hoja del gacha (Image 7 de bonus.xml): los recortes 2 y 3
#   («Bonificación de Carácter Nv.2 / Nv.3», bonos 101 y 103, columna EXP), que el server no manda.
# cuál: (la imagen .tga, su .spr, el recorte, su (x, y, ancho, alto), el GIF por defecto)
GIFS = {"exp":    (HOJA_EVENTO, "rnr_ui_lt/rnr_ui/multi/04_3_KR.spr", 36, (12, 389, 139, 72), "exp_x2.gif"),
        "rcoin":  (HOJA_EVENTO, "rnr_ui_lt/rnr_ui/multi/04_3_KR.spr", 1, (6, 4, 140, 78), "rcoin.gif"),
        "soplon": (HOJA_GACHA, HOJA_GACHA + ".spr", 2, (144, 6, 135, 89), "bono_soplon.gif"),
        "sapo":   (HOJA_GACHA, HOJA_GACHA + ".spr", 3, (280, 6, 135, 89), "bono_sapo.gif"),
        # ★ 05-dic, anonimo03: el «Bono Navidad» (EXP y RCoin x2.5 del 24 a las 12:00 al 25 a las 12:00). El recorte 1
        #   («Bonificación de Carácter Nv.1»): lo usan el bono 99 (columna EXP) y el 100 (columna RCoin), un par como 7/8.
        "navidad": (HOJA_GACHA, HOJA_GACHA + ".spr", 1, (9, 6, 135, 89), "bono_navidad.gif"),
        # ★ 14-dic, Hysteria: el «Bono Año Nuevo» (31-dic 16:00 al 1-ene 24:00, EXP y RCoin al azar para todos,
        #   `servidor/bonos_fecha.py`). Los tres recortes grandes del gacha ya están usados ⇒ el recorte 2 de 04_3_KR
        #   («Bono Pista», 101×56): lo usan los bonos 119 (columna EXP) y 120 (columna RCoin), que el server no manda
        #   para otra cosa (ni 52, 68, 121, 122, 130, 131, 159, 160, que comparten el recorte). Va un PNG, no un GIF.
        "anio_nuevo": (HOJA_EVENTO, "rnr_ui_lt/rnr_ui/multi/04_3_KR.spr", 2, (156, 18, 101, 56),
                       "bonus año nuevo.png")}
CUADRO = 0                     # el cuadro del GIF que se usa (la imagen del juego es fija; animarla pediría la dll)
GIFS_POR_DEFECTO = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(AQUI))), "bonus_time_gifs")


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


def comprimir(datos):
    """El LZ de los paks, COMO LO ESPERA EL JUEGO: [bandera u8: bit=1 copia] y la copia es u16 = distancia (12 bits) |
    (largo-2) << 12, largo 2..17. ⛔ 05-dic (anonimo03: «se bugea»): con copias que SE SOLAPAN (distancia < largo, lo que
    hace el LZ del Avatar Studio) el juego descomprime basura y toda la textura sale como ruido. Los paks de fábrica y los
    de la misión de Navidad tienen 0 copias solapadas y distancia mínima 2 (medido) ⇒ acá: largo <= distancia."""
    n, out, i = len(datos), bytearray(), 0
    tabla = {}
    while i < n:
        flags_at = len(out)
        out.append(0)
        for b in range(8):
            if i >= n:
                break
            mejor_l = mejor_d = 0
            if i + 3 <= n:
                k = datos[i:i + 3]
                for pos in reversed(tabla.get(k, ())):
                    d = i - pos
                    if d > 0xFFF:
                        break
                    tope = min(17, d, n - i)
                    if tope <= mejor_l:
                        continue
                    l = 0
                    while l < tope and datos[pos + l] == datos[i + l]:
                        l += 1
                    if l > mejor_l:
                        mejor_l, mejor_d = l, d
                        if l == 17:
                            break
            if mejor_l >= 3:
                out[flags_at] |= 1 << b
                v = mejor_d | ((mejor_l - 2) << 12)
                out += bytes((v & 0xFF, v >> 8))
                paso = mejor_l
            else:
                out.append(datos[i])
                paso = 1
            for j in range(i, min(i + paso, n - 2)):
                lst = tabla.setdefault(datos[j:j + 3], [])
                lst.append(j)
                if len(lst) > 48:
                    del lst[:16]
            i += paso
    return bytes(out)


def _descomprimir_sin_solape(c, n):
    """Como lo hace el juego: una copia con distancia < largo no vale (se rechaza en vez de dar basura)."""
    out, i = bytearray(), 0
    while len(out) < n:
        fl = c[i]
        i += 1
        for b in range(8):
            if len(out) >= n:
                break
            if not (fl >> b) & 1:
                out.append(c[i])
                i += 1
            else:
                v = c[i] | c[i + 1] << 8
                i += 2
                d, l = v & 0xFFF, (v >> 12) + 2
                assert 2 <= l <= d <= len(out), f"copia inválida para el juego (d={d}, l={l})"
                out += out[len(out) - d:len(out) - d + l]
    return bytes(out)


def escribir_pak(ruta, archivos):
    """Un .pak como los del cliente: [datos][tabla][u32 inicio de la tabla][u32 entradas][u8 0x12]. Las carpetas van
    antes que sus archivos (tipo 2), los archivos con tipo 1 y LZ (`comprimir`, verificado sin solapes)."""
    cuerpo, tabla, n, vistas = bytearray(), bytearray(), 0, set()

    def entrada(nombre, tipo, off, guardado, original):
        nonlocal n
        raw = nombre.encode("cp949")
        tabla.extend(struct.pack("<BBIII", len(raw), tipo, off, guardado, original) + raw + b"\0")
        n += 1

    for nombre in sorted(archivos):
        partes = nombre.split("/")
        for k in range(1, len(partes)):
            carpeta = "/".join(partes[:k])
            if carpeta not in vistas:
                vistas.add(carpeta)
                entrada(carpeta, 2, len(cuerpo), 0, 0)
        crudo = archivos[nombre]
        c = comprimir(crudo)
        assert _descomprimir_sin_solape(c, len(crudo)) == crudo and pak.descomprimir(c, len(crudo)) == crudo
        entrada(nombre, 1, len(cuerpo), len(c), len(crudo))
        cuerpo += c
    with open(ruta + ".tmp", "wb") as f:
        f.write(cuerpo + tabla + struct.pack("<IIB", len(cuerpo), n, 0x12))
    os.replace(ruta + ".tmp", ruta)


def _recortes(spr):
    return [(int(x or 0), int(y or 0), int(w), int(h))
            for w, h, x, y in re.findall(r'<Cut Width="(\d+)" Height="(\d+)"(?: X="(\d+)" Y="(\d+)")?', spr)]


def cuadro_gif(ruta, cuadro=CUADRO):
    """Un cuadro del GIF, recortado a lo que tiene dibujo."""
    from PIL import ImageSequence
    im = [f.convert("RGBA") for f in ImageSequence.Iterator(Image.open(ruta))][cuadro]
    return im.crop(im.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox())


def _pegar(hoja, im, rect):
    """Borra el recorte y pega `im` achicada para que entre, centrada."""
    x, y, w, h = rect
    k = min(w / im.width, h / im.height)
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    hoja.paste((0, 0, 0, 0), (x, y, x + w, y + h))
    hoja.alpha_composite(im, (x + (w - im.width) // 2, y + (h - im.height) // 2))
    return im


def armar(cliente, salida, gifs=None):
    """-> (el pak, el cartel como quedó en la imagen). `gifs` = {"exp": ruta, "rcoin": ruta, "soplon": …, "sapo": …}; sin ellos, sólo BONUS TIME."""
    P = pak.Paks(cliente)
    hoja = Image.open(io.BytesIO(P.sacar(HOJA + ".tga"))).convert("RGBA")
    c = con_brillo(cartel(hoja), Image.open(io.BytesIO(P.sacar(ESTRELLAS))).convert("RGBA"))

    r = _recortes(P.sacar(IMAGEN + ".spr").decode("cp949"))[FRAME]
    assert r == RECORTE, f"el recorte {FRAME} de 04.spr cambió: {r}"
    tga0 = P.sacar(IMAGEN + ".tga")
    hoja04 = Image.open(io.BytesIO(tga0)).convert("RGBA")
    c = _pegar(hoja04, c, RECORTE)                                       # fuera «Bono Duplicar»
    archivos = {IMAGEN + ".tga": _tga(hoja04, tga0)}

    hojas = {}                                                           # .tga -> (original, imagen)
    for cual, ruta in (gifs or {}).items():
        tga, spr, frame, rect, _ = GIFS[cual]
        cuts = _recortes(P.sacar(spr).decode("cp949"))
        assert cuts[frame] == rect, f"el recorte {frame} de {spr} cambió: {cuts[frame]}"
        pisa = [i for i, r in enumerate(cuts) if i not in (0, frame) and r[0] < rect[0] + rect[2]
                and rect[0] < r[0] + r[2] and r[1] < rect[1] + rect[3] and rect[1] < r[1] + r[3]]
        assert not pisa, f"el recorte {frame} de {spr} se cruza con {pisa}: se rompería otro dibujo"
        if tga not in hojas:
            crudo = P.sacar(tga + ".tga")
            hojas[tga] = (crudo, Image.open(io.BytesIO(crudo)).convert("RGBA"))
        _pegar(hojas[tga][1], cuadro_gif(ruta), rect)
    for tga, (crudo, im) in hojas.items():
        archivos[tga + ".tga"] = _tga(im, crudo)

    os.makedirs(salida, exist_ok=True)
    ui = os.path.join(salida, PAK)
    escribir_pak(ui, archivos)
    return ui, c


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cliente", default="D:/eñe2bit/R2beat2013_PRUEBA")
    ap.add_argument("--salida", default=os.path.join(os.path.dirname(os.path.dirname(AQUI)), "exe"))
    ap.add_argument("--muestra", default=None, help="guardar el cartel en este PNG (fuera del repo: el repo no lleva PNG)")
    for cual, (*_, por_defecto) in GIFS.items():
        ap.add_argument(f"--gif-{cual}", default=os.path.join(GIFS_POR_DEFECTO, por_defecto), help=f"el GIF de «{cual}»")
    a = ap.parse_args()
    gifs = {cual: getattr(a, f"gif_{cual}") for cual in GIFS}
    for g in gifs.values():
        if not os.path.isfile(g):
            sys.exit(f"⛔ falta el GIF {g} (los GIF no van al repo: pásalos con --gif-…)")
    ui, c = armar(a.cliente, a.salida, gifs)
    if a.muestra:
        c.save(a.muestra)
    print(f"cartel {c.width}x{c.height} · {ui}")


if __name__ == "__main__":
    main()
