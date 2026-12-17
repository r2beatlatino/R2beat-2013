#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_premio_sin_id — que Revancha con King, Nuevos retos y Anillo del Amor PAGUEN, a hombre y a mujer.

    python pruebas/probar_premio_sin_id.py

POR QUÉ EXISTE (17-dic, Eñeños: «revisa la misión que da los guantes de King, si paga tanto en M y F»)
Las misiones con `id 0` terminan por el `FF3A` de FIN y no por el `FF125`, que era el único que entregaba premios:
quedaban hechas y no llegaba nada (947 premios de 629 personajes en prod).

QUÉ SE COMPRUEBA
  1. el FIN entrega el ítem DE SU SEXO y la exp (en la base y en el @8 del paquete), y marca la misión
     CONTROL: una misión sin premio (0x10, Novato Lunar) no entrega nada, y la ENTRADA (tipo 4) tampoco
  2. una sola vez: la segunda no entrega ni suma
  3. `devolver_misiones_sin_pagar`: desmarca a quien la hizo sin cobrar, con el nibble recalculado
     CONTROL: quien cobró, y las misiones que no son de éstas, quedan igual · la segunda pasada no toca a nadie
  4. la clave del cobro (la máscara) no choca con ningún id de misión
"""
import os
import struct
import sys
import tempfile
import time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
os.environ["R2_BASE"] = os.path.join(tempfile.mkdtemp(prefix="r2_sinid_"), "datos.db")   # ⛔ ANTES de importar el server
for _s in (sys.stdout, sys.stderr):
    try:
        _s.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
FALLAS = []


def revisar(cond, texto):
    print(("  OK     " if cond else "  FALLA  ") + texto)
    if not cond:
        FALLAS.append(texto)


class _St:
    def __init__(self, usn):
        self.usn, self.enviados = usn, []

    def send_ff55(self, cmd, data=b"", name=""):
        self.enviados.append((cmd, bytes(data)))


def main():
    from servidor import lobby_menu, shop_catalog
    from servidor.ajustes import MISIONES_2013, PREMIOS_MISION
    from servidor.basedatos import db_get_char, db_save_uno
    from servidor.lobby_menu import h_32_ff3a
    from servidor.misiones import MISIONES_SIN_ID_CON_PREMIO as SIN_ID
    from servidor.misiones import db_create_char, db_set_grado, devolver_misiones_sin_pagar
    try:
        shop_catalog.load()
    except OSError:                           # el repo público no trae el shop_lt.txt del juego: alcanza con los dos guantes
        shop_catalog.CATALOG.update({i: {"name": f"item {i}", "raw": {}} for i in (910003, 920003, 830009, 30009, 1010076, 1020077)})
        shop_catalog._LOADED = True
        lobby_menu.enviar_myrecord = lambda *_a, **_k: None      # sin catálogo no hay MyRecord que armar
    items = lambda u: {int(e["id"] if isinstance(e, dict) else e) for e in db_get_char(u).get("inventory") or []}
    fin = lambda u, m, t=1: (lambda s: (h_32_ff3a(s, 0x3A, struct.pack("<BHH", t, m, 0)), s)[1])(_St(u))
    exp_wire = lambda s: struct.unpack_from("<I", next(d for c, d in s.enviados if c == 0x3A), 8)[0]
    gemelo = {0x30: (910003, 920003), 0x20: (830009, 830009), 0x04: (30009, 30009)}     # (hombre, mujer)

    print("\n── 1 y 2 · paga al terminar, lo de su sexo y una sola vez")
    revisar(set(SIN_ID) == set(gemelo), f"las misiones sin id con premio son {[hex(m) for m in SIN_ID]}")
    for g, cid in ((0, 130900), (1, 130901)):
        quien = "mujer" if g else "hombre"
        u = 11800 + g
        db_create_char(u, {"char_id": cid, "nick": f"sinid{g}", "parts": []})
        for m in SIN_ID:
            it, e0, antes = gemelo[m][g], db_get_char(u)["exp"], items(u)
            revisar(fin(u, m, 4) and items(u) == antes, f"CONTROL {quien} 0x{m:02X}: ENTRAR no paga")
            s, exp = fin(u, m), PREMIOS_MISION[m]["exp"]
            revisar(items(u) - antes == {it}, f"{quien} 0x{m:02X}: recibe {items(u) - antes} (tiene que ser {{{it}}})")
            revisar(db_get_char(u)["exp"] - e0 == exp == exp_wire(s), f"{quien} 0x{m:02X}: +{exp} EXP en la base y en el paquete")
            revisar(any(c == 0x126 and struct.pack("<I", it) in d for c, d in s.enviados), f"{quien} 0x{m:02X}: el cartel lo muestra")
            e1, inv = db_get_char(u)["exp"], items(u)
            s = fin(u, m)
            revisar((db_get_char(u)["exp"], items(u), exp_wire(s)) == (e1, inv, 0), f"{quien} 0x{m:02X}: repetida no vuelve a pagar")
        antes = items(u)
        revisar(exp_wire(fin(u, 0x10)) == 0 and items(u) == antes, f"CONTROL {quien}: 0x10 (Novato Lunar) no da premio")

    print("\n── 3 · vuelve a «no hecha» sólo para quien no cobró")
    casos = {11810: ([0x10, 0x20, 0x30], [], [0x10], [0, 1, 0]), 11811: ([0x30, 0x40], [], [0x40], [0, 0, 0]),
             11812: ([0x10, 0x30], [0x30], [0x10, 0x30], [0, 3, 0]),                     # CONTROL: cobró
             11813: ([0x10, 0x40, 0x100], [], [0x10, 0x40, 0x100], [0, 1, 1]),           # CONTROL: no son de éstas
             11814: ([0x04, 0x02], [], [0x02], [2, 0, 0]),                               # el Anillo y King (id 120) sin cobrar
             11815: ([0x04, 0x02, 0x03], [0x04, 120], [0x02, 0x03, 0x04], [4, 0, 0])}    # CONTROL: King y el Anillo, cobrados
    from servidor.misiones import db_add_mision
    for u, (hechas, cobradas, _, _) in casos.items():
        db_create_char(u, {"char_id": 130900, "nick": f"dev{u}", "parts": []})
        ch = db_get_char(u)
        ch["misiones_mascaras"], ch["premios_items"] = list(hechas), list(cobradas)
        db_save_uno(u, ch)
        if u in (11814, 11815):
            db_set_grado(u, 120, "B")
        db_add_mision(u, 120 if u in (11814, 11815) else -1)
    db_create_char(11816, {"char_id": 130900, "nick": "tuto", "parts": []})
    db_set_grado(11816, 10, "B")                   # CONTROL: el tutorial sin rank S no da ítem, y eso no es una deuda
    db_add_mision(11816, 10)
    dev = devolver_misiones_sin_pagar()
    revisar(sorted(dev) == [(11810, 0x20), (11810, 0x30), (11811, 0x30), (11814, 0x03), (11814, 0x04)], f"devueltas: {dev}")
    for u, (_, _, quedan, nib) in casos.items():
        ch = db_get_char(u)
        revisar((sorted(ch.get("misiones_mascaras") or []), list(ch["mision_nibbles"])) == (sorted(quedan), nib),
                f"{u}: quedan {ch.get('misiones_mascaras')} nibbles {ch['mision_nibbles']} (tiene que ser {quedan} {nib})")
    revisar("120" not in db_get_char(11814).get("misiones_grado", {}) and db_get_char(11815)["misiones_grado"] == {"120": "B"},
            "a King sin cobrar se le saca también el grado (si no, el login la repinta); CONTROL: al que cobró, no")
    revisar(db_get_char(11816)["misiones_grado"] == {"10": "B"}, "CONTROL: el tutorial sin rank S queda como estaba")
    revisar(devolver_misiones_sin_pagar() == [], "la segunda pasada no toca a nadie (ni a los que cobraron en §1)")
    s = fin(11810, 0x30)
    revisar(910003 in items(11810) and exp_wire(s) == 4000, "y al rehacerla, cobra")

    print("\n── 5 · Batalla con King (id 120): los Ojos Ahumados, 7 días")
    from servidor import lobby_tienda
    if lobby_menu.enviar_myrecord is not lobby_tienda.enviar_myrecord:
        lobby_tienda.enviar_myrecord = lobby_menu.enviar_myrecord
    for u, cid, it in ((11820, 130900, 1010076), (11821, 130901, 1020077)):
        db_create_char(u, {"char_id": cid, "nick": f"king{u}", "parts": []})
        s = _St(u)
        lobby_tienda.h_12_ff125(s, 0x125, b"\x78S\x00\x00")
        e = [x for x in db_get_char(u)["inventory"] if int(x["id"]) == it]
        dias = (e[0]["exp"] - time.time()) / 86400 if e else 0
        revisar(items(u) == {it} and 6.9 < dias < 7.1 and any(c == 0x126 and struct.pack("<I", it) in d for c, d in s.enviados),
                f"{'mujer' if cid & 1 else 'hombre'}: recibe {items(u)} por {dias:.0f} días, y sale en el cartel")
        antes = db_get_char(u)["inventory"]
        lobby_tienda.h_12_ff125(_St(u), 0x125, b"\x78S\x00\x00")
        revisar(db_get_char(u)["inventory"] == antes, "repetida no vuelve a pagar")
    revisar(devolver_misiones_sin_pagar() == [], "y el que cobró no vuelve a «no hecha» en el próximo arranque")

    print("\n── 4 · la clave del cobro")
    revisar(not set(SIN_ID) & {m[0] for m in MISIONES_2013 if m[0]}, "ninguna máscara de éstas coincide con un id de misión")
    print(f"\n{'⛔ ' + str(len(FALLAS)) + ' fallas' if FALLAS else '✅ todo bien'}")
    return 1 if FALLAS else 0


if __name__ == "__main__":
    sys.exit(main())
