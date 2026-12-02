#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_npc_regalo — el regalo de los NPC de la sala de Navidad (`servidor/npc_regalo.py`, 02-dic-2026).

Contra una base TEMPORAL, con un cliente de mentira que sólo anota lo que el server le manda:
    §1 con la temporada PRENDIDA: el 1.er pedido paga (+100 Rcoin, FFAB con el saldo, FF54 «Ha recibido…»)
                                                                 ⟲ el MISMO pedido otra vez (antes de CADA): no paga
    §2 pasado CADA, el mismo NPC vuelve a pagar                 ⟲ un segundo antes de CADA: no paga
    §3 otro NPC de la lista paga aparte                          ⟲ un NPC que no existe: no paga ni anota nada
    §4 ⛔ con la temporada APAGADA (el valor de fábrica): nada paga, ni el 1.er pedido de un NPC nuevo
    §5 un FF59 que no es un pedido de regalo no se toma
    §6 el enganche en `lobby_carrera.h_24_ff59` existe y va ANTES del antitrampa
    §7 las pistas 86/87 sólo con R2_NAVIDAD=1                   ⟲ sin la variable, no se ofrecen

    python pruebas/probar_npc_regalo.py
"""
import os
import subprocess
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass

_TMP = tempfile.mkdtemp(prefix="r2_npcregalo_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")
os.environ.pop("R2_NAVIDAD", None)                                 # ⛔ la fábrica: APAGADA
os.environ.pop("R2_NPC_REGALO_CADA", None)

from servidor import ajustes, npc_regalo as N                       # noqa: E402
from servidor.basedatos import cuenta_crear, db_get_char, hash_pass  # noqa: E402
from servidor.misiones import db_create_char                         # noqa: E402

FALLAS = []


def ok(cond, que):
    print(("  ✔ " if cond else "  ✘ ") + que)
    if not cond:
        FALLAS.append(que)


class Cliente:
    def __init__(self, usn):
        self.usn = usn
        self.enviados = []

    def send_ff55(self, sub, data, name=""):
        self.enviados.append((sub, name))


def rcoin(usn):
    return int((db_get_char(usn) or {}).get("rcoin", 0) or 0)


u, _ = cuenta_crear("jugador_navidad", hash_pass("x"))
db_create_char(u, {"char_id": 130900, "gender": 0, "nick": "Navidad", "parts": []})
ok(ajustes.NAVIDAD is False, "de fábrica la temporada está APAGADA (sin R2_NAVIDAD)")

print("§1 con la temporada prendida, el 1.er pedido paga y el segundo no")
ajustes.NAVIDAD = True
c = Cliente(u)
r0 = rcoin(u)
ok(N.al_ff59(c, "USN:1 TIME:2026-12-2 R2NPC regalo Silver") is True, "el pedido se atiende")
ok(rcoin(u) == r0 + N.REGALO_RCOIN, f"paga {N.REGALO_RCOIN} Rcoin ({r0} → {rcoin(u)})")
subs = [s for s, _ in c.enviados]
ok(0xAB in subs and 0x54 in subs, "le manda el FFAB (saldo) y el FF54 (el cartel)")
r1 = rcoin(u)
N.al_ff59(c, "R2NPC regalo silver")
ok(rcoin(u) == r1, "⟲ el MISMO NPC otra vez enseguida: NO paga")

print("§2 el tiempo de espera")
ahora = 2_000_000_000.0
toca, _ = N.decidir(u, "king", ahora)
ok(toca, "King, la primera vez: toca")
toca, falta = N.decidir(u, "king", ahora + N.CADA - 1)
ok(not toca and falta == 1, "⟲ un segundo antes de CADA: no toca (falta 1 s)")
toca, _ = N.decidir(u, "king", ahora + N.CADA)
ok(toca, "pasado CADA: vuelve a tocar")

print("§3 otro NPC paga aparte; uno que no existe, no")
r2 = rcoin(u)
N.al_ff59(c, "R2NPC regalo Marie")
ok(rcoin(u) == r2 + N.REGALO_RCOIN, "Marie paga aparte de Silver")
r3 = rcoin(u)
N.al_ff59(c, "R2NPC regalo Papanoel")
ok(rcoin(u) == r3, "⟲ un NPC que no existe: no paga")
toca, _ = N.decidir(u, "papanoel")
ok(not toca, "⟲ … y tampoco se anota")

print("§4 ⛔ con la temporada APAGADA nada paga")
ajustes.NAVIDAD = False
r4 = rcoin(u)
ok(N.al_ff59(c, "R2NPC regalo Lindsey") is True, "el pedido se atiende (y se descarta)")
ok(rcoin(u) == r4, "⟲ Lindsey (nunca dio regalo) con la temporada apagada: NO paga")
toca, _ = N.decidir(u, "sue")
ok(not toca, "⟲ decidir() con la temporada apagada: nunca toca")
ajustes.NAVIDAD = True
toca, _ = N.decidir(u, "lindsey")
ok(toca, "la misma Lindsey, ya prendida: sí toca (el apagado no la había anotado)")

print("§5 lo que no es un pedido de regalo")
ok(N.al_ff59(c, "USN:1 c2DImage::LoadImage - rnr_bg/back11/logo_lt.tga") is False, "un FF59 de assets no se toma")
ok(N.al_ff59(c, "R2AT latido=1") is False, "un renglón del antitrampa no se toma")

print("§6 el enganche en lobby_carrera")
src = open(os.path.join(RAIZ, "servidor", "lobby_carrera.py"), encoding="utf-8").read()
i_np, i_at = src.find("npc_regalo.al_ff59(st, txt)"), src.find("antitrampa.al_ff59(st, txt)")
ok(i_np > 0 and i_at > 0 and i_np < i_at, "h_24_ff59 llama a npc_regalo ANTES que al antitrampa")

print("§7 las pistas 86/87 sólo con R2_NAVIDAD=1")
cod = ("import sys; sys.path.insert(0, %r); from servidor import ajustes as A; "
       "print(86 in A.OWNED_STAGES_2013, 87 in A.OWNED_STAGES_2013, 86 in A.OBSTACULOS_2013, A.NAVIDAD)") % RAIZ
for valor, esperado in (("1", "True True True True"), (None, "False False False False")):
    env = dict(os.environ)
    env.pop("R2_NAVIDAD", None)
    if valor:
        env["R2_NAVIDAD"] = valor
    r = subprocess.run([sys.executable, "-c", cod], capture_output=True, text=True, env=env)
    linea = (r.stdout.strip().splitlines() or [""])[-1]
    ok(linea == esperado, f"R2_NAVIDAD={valor!r}: {linea or r.stderr.strip()[-120:]}")

print()
print("✘ %d falla(s)" % len(FALLAS) if FALLAS else "✔ todo bien")
sys.exit(1 if FALLAS else 0)
