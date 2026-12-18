#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_freno_crear — que CREAR PERSONAJE no pise a uno que ya existe.

    python pruebas/probar_freno_crear.py

POR QUÉ EXISTE (18-dic)
El FF04 (crear personaje) reescribía la fila del personaje y BORRABA su inventario, ropa y misiones sin mirar si el
`usn` ya tenía uno. Cuando el juego caía en la pantalla de crear con un personaje guardado (el selector que no se
dibujó, o la ficha vacía por una marca `ELIGIENDO` vieja) se lo pisaba entero: 6 personajes en prod del 3 al 17-dic.

QUÉ SE COMPRUEBA
  1. FF04 sobre un usn CON personaje: no cambia nada (apodo, exp, Rcoin, inventario, ropa, misiones), contesta el
     ack + el FF136 (la recarga) y le saca la marca `ELIGIENDO`
     CONTROL: sobre un usn SIN personaje sí crea (el apodo nuevo, la plantilla) — el freno no frena de más
     CONTROL: el apodo repetido se sigue rechazando con status=0 (el freno no se comió esa regla)
  2. `juego_nuevo` (el launcher abre sesión) borra la marca vieja del selector de ESE usn y de ningún otro
     CONTROL: sin marca no hace nada y devuelve False
  3. el login con pase del launcher llama a `juego_nuevo` (si alguien lo saca, el punto 2 no protege a nadie)
"""
import os
import re
import struct
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
os.environ["R2_BASE"] = os.path.join(tempfile.mkdtemp(prefix="r2_freno_"), "datos.db")   # ⛔ ANTES de importar el server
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


PARTES = [210566, 310565, 410491, 510430]


def ff04(nick, partes=PARTES):
    """El FF04 como lo manda el juego (medido en prod): [char_id:u32][nlen][apodo][n] n × [parte:u32]."""
    n = nick.encode("ascii")
    return struct.pack("<I", 130900) + bytes([len(n)]) + n + bytes([len(partes)]) + b"".join(struct.pack("<I", p) for p in partes)


def main():
    from servidor import almacen
    from servidor.basedatos import db_get_char, db_save_uno
    from servidor.cuenta_personajes import ELIGIENDO, eligiendo, juego_nuevo
    from servidor.lobby_menu import h_01_ff04
    from servidor.misiones import db_create_char
    from servidor import catalogo
    if not os.path.exists(os.path.join(RAIZ, "servidor", "shop_lt.txt")):
        # el repo público no trae el shop_lt.txt del juego: el «set básico» guardado al crear no es lo que se prueba acá
        catalogo.asegurar_basico = lambda usn: None

    # ── 1 · el freno ──────────────────────────────────────────────────────────────────────────────
    print("1 · FF04 sobre un personaje que ya existe")
    VIEJO = 7001
    db_create_char(VIEJO, {"char_id": 130900, "nick": "Veterano", "parts": list(PARTES)})
    ch = db_get_char(VIEJO)
    ch.update({"exp": 16890027, "rcoin": 196949, "licencia": 7,
               "inventory": [{"id": 30320102, "exp": 0, "cant": 0}, {"id": 298, "exp": 0, "cant": 10}],
               "misiones_hechas": [[10, 20], [], []], "lecciones": [6]})
    db_save_uno(VIEJO, ch)
    antes = db_get_char(VIEJO)
    revisar(antes["nick"] == "Veterano" and len(antes["inventory"]) == 2, "el personaje de prueba quedó armado")
    ELIGIENDO.add(VIEJO)
    st = _St(VIEJO)
    h_01_ff04(st, 0x04, ff04("Pisador"))
    despues = db_get_char(VIEJO)
    for k in ("nick", "exp", "rcoin", "licencia", "inventory", "parts", "misiones_hechas", "lecciones"):
        revisar(despues.get(k) == antes.get(k), f"no cambió `{k}` ({antes.get(k)!r:.60})")
    cmds = [c for c, _ in st.enviados]
    revisar(cmds == [0x04, 0x136], f"contesta el ack y el FF136 de la recarga (mandó {[hex(c) for c in cmds]})")
    revisar(st.enviados and struct.unpack_from("<i", st.enviados[0][1])[0] not in (0, -1),
            "el ack es de ÉXITO (status ≠ 0 y ≠ −1: sin cartel de error)")
    revisar(not eligiendo(VIEJO), "le sacó la marca del selector (si no, la recarga trae la ficha vacía otra vez)")
    revisar(not almacen.uids_por_nick("Pisador"), "el apodo tecleado NO quedó en la base")

    print("  CONTROL: sobre un usn SIN personaje sí crea")
    NUEVO = 7002
    st2 = _St(NUEVO)
    h_01_ff04(st2, 0x04, ff04("Novato"))
    n = db_get_char(NUEVO) or {}
    revisar(n.get("nick") == "Novato", f"creó el personaje nuevo ({n.get('nick')!r})")
    revisar([c for c, _ in st2.enviados] == [0x04, 0x136], "con el ack y el FF136 de siempre")

    print("  CONTROL: el apodo repetido se sigue rechazando")
    OTRO = 7003
    st3 = _St(OTRO)
    h_01_ff04(st3, 0x04, ff04("Veterano"))
    revisar(not (db_get_char(OTRO) or {}).get("nick"), "no creó con un apodo que ya existe")
    revisar(st3.enviados and struct.unpack_from("<i", st3.enviados[0][1])[0] == 0, "contestó status=0 (cartel #62)")

    # ── 2 · la marca vieja del selector ─────────────────────────────────────────────────────────────
    print("2 · el launcher abre sesión: se borra la marca vieja del selector")
    ELIGIENDO.clear()
    ELIGIENDO.update({8001, 8002})
    revisar(juego_nuevo(8001) is True and not eligiendo(8001), "borró la marca de ese usn")
    revisar(eligiendo(8002), "CONTROL: la del otro usn sigue puesta")
    revisar(juego_nuevo(8001) is False, "CONTROL: sin marca no hace nada (False)")

    # ── 3 · el login con pase la llama ──────────────────────────────────────────────────────────────
    print("3 · el login con pase del launcher llama a juego_nuevo")
    src = open(os.path.join(RAIZ, "servidor", "lobby.py"), encoding="utf-8").read()
    m = re.search(r"_vc = sesion_abrir\(_usn_pase\)(.*?)LAUNCHER PASE OK", src, re.S)
    revisar(bool(m) and "juego_nuevo(_usn_pase)" in m.group(1), "entre sesion_abrir y el «LAUNCHER PASE OK» está juego_nuevo")

    print()
    if FALLAS:
        print(f"⛔ {len(FALLAS)} FALLA(S)")
        sys.exit(1)
    print("✅ todo bien")


if __name__ == "__main__":
    main()
