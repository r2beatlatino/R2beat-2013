#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_bonos_fecha — el «Bono Año Nuevo» (`servidor/bonos_fecha.py`, 14-dic-2026).

    §1 las fechas: 31-dic 15:59 todavía no · 16:00 sí · 1-ene 23:59 sí · 2-ene 00:00 ya no (32 h)
    §2 a CADA uno que llegó, su propio sorteo dentro del rango (EXP 1.000-3.000, RCoin 100-400)
                                                     ⟲ fuera de fecha, el que no llegó y los NPC no cobran
    §3 la fila trae todo (se cobra una vez) y el cartel lo muestra aparte, con sus renglones 119 / 120, también con el x2
       andando (el x2 no lo dobla) · en la misión sólo la EXP · la línea del chat
    §4 los tipos 119 y 120 no los cobra nadie más
    §5 los avisos: 10 min antes (una vez), al empezar (cartel + celeste), cada 15 min, al terminar, al entrar, `.bonus`
    §6 lo de ajustes.py: fechas o rangos mal escritos no pasan

    python pruebas/probar_bonos_fecha.py
"""
import os
import random
import sys
import tempfile
from datetime import datetime, timedelta, timezone

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass

_TMP = tempfile.mkdtemp(prefix="r2_bonos_fecha_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")

from servidor import ajustes, bonos_fecha as F, horario_bonus as H  # noqa: E402
from servidor import lobby_carrera as LC                             # noqa: E402

FALLAS = []
PERU = timezone(timedelta(hours=-5))


def ok(cond, texto):
    print(f"  {'ok  ' if cond else '⛔  '} {texto}")
    if not cond:
        FALLAS.append(texto)


def en(mes, dia, h, m=0, anio=2026):
    return datetime(anio, mes, dia, h, m, tzinfo=PERU).timestamp()


DENTRO = en(12, 31, 20)


def filas(n=3, fallo=()):
    return [{"usn": i + 1, "exp": 500, "coin": 100, "fallo": i in fallo} for i in range(n)]


def main():
    print("§1 las fechas (hora de Perú)")
    e = F.vigente(en(12, 31, 16))
    ok(e is not None and e["nombre"] == "Bono Año Nuevo", "31-dic 16:00 en punto: empieza el Bono Año Nuevo")
    ok(F.vigente(en(12, 31, 15, 59)) is None, "revés: 31-dic 15:59 todavía no")
    ok(F.vigente(en(1, 1, 23, 59, 2027)) is e, "1-ene 23:59 todavía")
    ok(F.vigente(en(1, 2, 0, 0, 2027)) is None, "revés: 2-ene 00:00 (la medianoche del 1-ene) ya no")
    d, h, _e = F.lista()[0]
    ok((h - d) == timedelta(hours=32), f"dura 32 h ({h - d})")
    utc = datetime(2026, 12, 31, 21, 0, tzinfo=timezone.utc).timestamp()   # 21:00 UTC = 16:00 Perú
    ok(F.vigente(utc) is e and F.vigente(utc - 60) is None, "la hora es la de Perú (21:00 UTC = 16:00)")

    print("§2 el reparto: todos los que llegaron, cada uno su sorteo")
    f = filas(4, fallo=(2,)) + [{"usn": None, "exp": 300, "coin": 30, "fallo": False}]
    dieron = F.repartir(f, DENTRO, random.Random(7))
    ok(len(dieron) == 3 and all(r["usn"] in (1, 2, 4) for r in dieron),
       f"a los 3 que llegaron; ni al que no llegó ni al NPC ({[r['usn'] for r in dieron]})")
    ok("bonos_fecha" not in f[2] and f[2]["exp"] == 500 and "bonos_fecha" not in f[4], "revés: esos dos quedan igual")
    xs, cs = set(), set()
    for semilla in range(300):
        for r in F.repartir(filas(3), DENTRO, random.Random(semilla)):
            _n, x, c, _te, _tr = r["bonos_fecha"][0]
            xs.add(x)
            cs.add(c)
    ok(min(xs) >= 1000 and max(xs) <= 3000 and min(cs) >= 100 and max(cs) <= 400,
       f"siempre dentro del rango: EXP {min(xs)}-{max(xs)} · RCoin {min(cs)}-{max(cs)}")
    ok(len(xs) > 200 and len(cs) > 150, f"y es al azar ({len(xs)} EXP distintas, {len(cs)} RCoin distintos en 900)")
    f = filas(3)
    F.repartir(f, DENTRO, random.Random(1))
    ok(len({r["bonos_fecha"][0][1] for r in f}) == 3, "cada uno tiene su propio sorteo (no todos lo mismo)")
    f = filas(3)
    ok(F.repartir(f, en(12, 31, 15, 59)) == [] and all("bonos_fecha" not in r for r in f),
       "revés: fuera de fecha nadie cobra")
    f = filas(1)
    ok(len(F.repartir(f, DENTRO)) == 1, "uno solo en la sala también cobra (es para todos, no es sorteo)")

    print("§3 el cobro y el cartel")
    H._difundir = lambda *a, **k: 0
    ajustes.poner_rate("exp", 2.0)
    ajustes.poner_rate("coin", 2.0)
    try:
        f = [{"usn": 1, "exp": 773, "coin": 50}]
        LC.aplicar_rates_de_evento(f)
        x2_exp, x2_coin = f[0]["exp"], f[0]["coin"]
        F.repartir(f, DENTRO, random.Random(3))
        r = f[0]
        _n, bx, bc, _te, _tr = r["bonos_fecha"][0]
        ok(r["exp"] == x2_exp + bx and r["coin"] == x2_coin + bc,
           f"la fila: el x2 y DESPUÉS el bono, sin doblar (+{bx} EXP, +{bc} RCoin)")
        xp, rc, bt = LC.renglon_bonus_time(r)
        ok((119, bx) in bt and (120, bc) in bt, f"el cartel: sus renglones 119 (+{bx} EXP) y 120 (+{bc} RCoin): {bt}")
        tipos_xp = {ajustes.BONUS_TIME_TIPO_EXP, 119}
        tipos_rc = {ajustes.BONUS_TIME_TIPO_RCOIN, 120}
        ok(xp + sum(v for t, v in bt if t in tipos_xp) == r["exp"], "EXP: columna + renglones = lo que se cobra")
        ok(rc + sum(v for t, v in bt if t in tipos_rc) == r["coin"], "RCoin: columna + renglones = lo que se cobra")
    finally:
        ajustes.poner_rate("exp", 1.0)
        ajustes.poner_rate("coin", 1.0)
    lin = H.linea_de_carrera(r) or ""
    ok(f"¡Bono Año Nuevo! +{bx:,} EXP".replace(",", ".") in lin and "RCoin" in lin, f"la línea del chat: {lin!r}")
    f = filas(2)
    F.repartir(f, DENTRO, random.Random(5), mision=True)
    ok(all(r["coin"] == 100 and r["bonos_fecha"][0][2] == 0 and r["exp"] > 500 for r in f),
       "en la misión coop: sólo la EXP (ahí no se paga RCoin)")
    bt = LC.renglon_bonus_time(f[0], True)[2]
    ok([t for t, _v in bt] == [119], f"y en el cartel de la misión sólo el renglón de EXP ({bt})")
    ok("RCoin" not in (H.linea_de_carrera(f[0]) or ""), "ni la línea del chat habla de RCoin")

    print("§4 nadie más cobra 119 / 120")
    from servidor.ajustes import (BONO_DERROTA, BONO_HEROE, CUPONES_PREMIO, PAREJA_BONO_TIPO_EXP,
                                  PAREJA_BONO_TIPO_RCOIN, PROFECIAS)
    usados = ({t for _q, t in CUPONES_PREMIO.values()} | {t for t, _v in BONO_DERROTA.values()}
              | {t for t, _v in BONO_HEROE.values()} | {t for _q, a, b in PROFECIAS.values() for t in (a, b)}
              | {PAREJA_BONO_TIPO_EXP, PAREJA_BONO_TIPO_RCOIN, ajustes.CIRCULO_BONO_TIPO_EXP}
              | set(ajustes.CAMPANA_BONUSTYPE.values()) | set(ajustes.BONOS_AZAR_TIPO.values())
              | set(range(ajustes.ALMA_BONO_TIPO_BASE + 1, ajustes.ALMA_BONO_TIPO_BASE + 6))
              | {ajustes.BONUS_TIME_TIPO_EXP, ajustes.BONUS_TIME_TIPO_RCOIN, ajustes.BONUS_TIME_TIPO_SOLO_EXP,
                 ajustes.BONUS_TIME_TIPO_SOLO_RCOIN}
              | {t for esp in ajustes.HORARIO_ESPECIALES for t in (esp["tipo_exp"], esp["tipo_rcoin"])})
    ok(not usados & {119, 120}, "los tipos 119 y 120 no los usa ningún otro bono (sólo dibujo: se paga por la fila)")

    print("§5 los avisos")
    DICHOS = []
    H._difundir = lambda texto_chat, cartel=None, color=None: DICHOS.append((texto_chat, cartel, color)) or 1
    F._ULTIMO.clear()
    F._PREVIO.clear()
    F._RECORDAR.clear()
    F.vuelta(en(12, 31, 15, 0), avisar=False)
    for k in range(6):
        F.vuelta(en(12, 31, 15, 50) + 20 * k + 0.3)
    ok([d[0] for d in DICHOS] == ["En 10 minutos empieza el Bono Año Nuevo: en cada carrera, todos los que llegan ganan "
                                  "al azar de 1.000 a 3.000 EXP y de 100 a 400 RCoin (desde el 31-dic a las 16:00 "
                                  "hasta la medianoche del 1-ene)"]
       and DICHOS[0][1] == "¡Bono Año Nuevo en 10 minutos!",
       f"10 minutos antes, UNA vez, con su cartel ({DICHOS})")
    DICHOS.clear()
    F.vuelta(en(12, 31, 16, 0))
    ok(len(DICHOS) == 1 and DICHOS[0][0] == "¡Empezó el Bono Año Nuevo! En cada carrera, TODOS los que llegan ganan al "
       "azar de 1.000 a 3.000 EXP y de 100 a 400 RCoin (hasta la medianoche del 1-ene)"
       and DICHOS[0][1] == "¡Bono Año Nuevo activo!" and DICHOS[0][2] == ajustes.BONOS_FECHA_COLOR,
       f"al empezar: la línea en celeste y el cartel «SERVIDOR» ({DICHOS})")
    DICHOS.clear()
    F.vuelta(en(12, 31, 16, 10))
    ok(DICHOS == [], "revés: mientras sigue, el «empezó» no se repite")
    F.vuelta(en(12, 31, 16, 15))
    ok([d[0] for d in DICHOS] == ["¡Sigue el Bono Año Nuevo! Todos los que llegan ganan al azar de 1.000 a 3.000 EXP y "
                                  "de 100 a 400 RCoin en cada carrera · faltan 31 h 45 min para que termine (la "
                                  "medianoche del 1-ene)"],
       f"cada 15 minutos, cuánto falta ({[d[0] for d in DICHOS]})")
    DICHOS.clear()
    F.vuelta(en(1, 2, 0, 0, 2027))
    ok([d[0] for d in DICHOS] == ["Terminó el Bono Año Nuevo. ¡Gracias por jugar!"] and DICHOS[0][1] is None,
       f"al terminar: sólo la línea ({DICHOS})")
    DICHOS.clear()
    F.vuelta(en(1, 2, 0, 30, 2027))
    ok(DICHOS == [], "revés: después de terminar, silencio")
    largos = [len(t.encode("cp1252")) for t in (F.texto_empezo(e),)]
    ok(max(largos) <= 0xFF, f"las líneas entran en el chat (≤ 255 bytes en cp1252: {largos})")
    ok(len("¡Bono Año Nuevo en 10 minutos!".encode("cp1252")) <= ajustes.MEGAFONO_LARGO_MAX, "el cartel, corto")

    class _Con:
        cerrado = False

        def __init__(self):
            self.env = []

        def send_ff55(self, sub, pk, name=""):
            self.env.append((sub, pk))

    con = _Con()
    ok(F.al_entrar(con, DENTRO) and len(con.env) == 1 and "Bono Año Nuevo".encode("cp1252") in con.env[0][1],
       "al entrar con el bono andando: una línea sólo para él")
    con = _Con()
    ok(not F.al_entrar(con, en(12, 30, 20)) and con.env == [], "revés: fuera de fecha, nada")
    ok(any("Bono Año Nuevo AHORA" in l for l in H.para_jugador(DENTRO)), "`.bonus` lo muestra mientras anda")
    ok(any(l.startswith("Próximo: Bono Año Nuevo") for l in F.para_jugador(en(12, 28, 12))),
       "`.bonus` lo anuncia en la semana anterior")

    print("§6 lo de ajustes.py")
    for malo, que in (({"desde": "31/12/2026 16:00"}, "fecha mal escrita"),
                      ({"hasta": "2026-12-31 15:00"}, "termina antes de empezar"),
                      ({"exp": (3000, 1000)}, "rango al revés"), ({"rcoin": (0, 70000)}, "más de 65535")):
        try:
            F.validar({**ajustes.BONOS_FECHA[0], **malo})
            ok(False, f"revés: {que} pasó")
        except ValueError as ex:
            ok(True, f"revés: {que} no pasa ({ex})")

    print()
    if FALLAS:
        print(f"⛔ {len(FALLAS)} falla(s)")
        sys.exit(1)
    print("✔ todo bien")


if __name__ == "__main__":
    main()
