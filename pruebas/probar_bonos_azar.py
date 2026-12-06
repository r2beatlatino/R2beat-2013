#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_bonos_azar — el «Bono Soplón» y el «Bono Sapo» (`servidor/bonos_azar.py`, 05-dic-2026).

    §1 de fábrica los dos apagados ⇒ nadie gana nada                    ⟲ activos pero fuera de horario, tampoco
    §2 en su horario (22:00 entra, 22:59 sí, 23:00 no) y en sus días
    §3 el sorteo: UNO por bono, entre los que LLEGARON, y si alcanza en jugadores distintos
                                                                         ⟲ con 1 solo que llegó no hay sorteo
    §4 la fila trae la EXP (se cobra una vez) y el cartel la muestra aparte con su renglón (101 / 103),
       también con el x2 andando (el x2 no dobla el bono) · la línea del chat «¡Bono Soplón! +1.000 EXP»
    §5 lo que se guarda desde el panel: manda sobre lo de fábrica, queda en «Acciones admin», y lo malo no pasa
    §6 los tipos 101 y 103 no los cobra nadie más
    §7 los avisos: 10 minutos antes (una vez), al empezar (cartel + verde), al terminar, al prenderlo desde el panel, al entrar

    python pruebas/probar_bonos_azar.py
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

_TMP = tempfile.mkdtemp(prefix="r2_bonos_azar_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")

from servidor import ajustes, almacen, bonos_azar as B, horario_bonus as H  # noqa: E402
from servidor import lobby_carrera as LC                                      # noqa: E402

FALLAS = []
PERU = timezone(timedelta(hours=-5))
LUNES = datetime(2026, 12, 7, tzinfo=PERU)                       # 7-dic-2026 es lunes


def ok(cond, texto):
    print(f"  {'ok  ' if cond else '⛔  '} {texto}")
    if not cond:
        FALLAS.append(texto)


def en(dia, h, m=0):
    return (LUNES + timedelta(days=dia, hours=h, minutes=m)).timestamp()


TODOS = list(B.DIAS)


def poner(soplon=True, sapo=True, desde=22, hasta=23, dias=TODOS, exp=1000):
    return B.guardar({"soplon": {"activo": soplon, "exp": exp, "desde": desde, "hasta": hasta, "dias": dias},
                      "sapo": {"activo": sapo, "exp": exp, "desde": desde, "hasta": hasta, "dias": dias}}, "gm_prueba")


def filas(n=3, fallo=()):
    return [{"usn": i + 1, "exp": 500, "coin": 100, "fallo": i in fallo} for i in range(n)]


def main():
    print("§1 de fábrica, apagados")
    B.restablecer("gm_prueba")
    ok(B.config()["de_fabrica"] and not B.config()["soplon"]["activo"] and not B.config()["sapo"]["activo"],
       "de fábrica los dos están apagados")
    f = filas()
    ok(B.repartir(f, en(0, 22, 30)) == [] and all("bonos_azar" not in r for r in f), "apagados: nadie gana nada")

    print("§2 el horario")
    poner()
    ok(B.activos(en(0, 22, 0)) == ["soplon", "sapo"], "22:00 en punto ya están")
    ok(B.activos(en(0, 22, 59)) == ["soplon", "sapo"], "22:59 todavía")
    ok(B.activos(en(0, 23, 0)) == [], "revés: 23:00 ya no")
    ok(B.activos(en(0, 21, 59)) == [], "revés: 21:59 todavía no")
    poner(sapo=False, dias=["sabado", "domingo"])
    ok(B.activos(en(5, 22, 10)) == ["soplon"], "sábado 22:10: sólo el que está activo")
    ok(B.activos(en(0, 22, 10)) == [], "revés: el lunes no está entre sus días")
    f = filas()
    ok(B.repartir(f, en(0, 22, 10)) == [], "fuera de sus días: nadie gana nada")

    print("§3 el sorteo")
    poner()
    for semilla in range(30):
        f = filas(4, fallo=(0,))
        g = B.repartir(f, en(0, 22, 30), random.Random(semilla))
        if not (len(g) == 2 and g[0][1] is not g[1][1] and all(not r["fallo"] for _k, r in g)):
            ok(False, f"semilla {semilla}: {g}")
            break
    else:
        ok(True, "30 sorteos: un ganador por bono, distintos, y nunca el que no llegó")
    vistos = set()
    for semilla in range(60):
        f = filas(3)
        vistos.add(B.repartir(f, en(0, 22, 30), random.Random(semilla))[0][1]["usn"])
    ok(vistos == {1, 2, 3}, f"es al azar: en 60 sorteos el Soplón le tocó a los tres ({sorted(vistos)})")
    f = filas(2, fallo=(1,))
    ok(B.repartir(f, en(0, 22, 30)) == [], "revés: con 1 solo que llegó no hay sorteo (BONOS_AZAR_MIN_JUGADORES = 2)")
    f = filas(1) + [{"usn": None, "exp": 500, "coin": 30, "fallo": False}]
    ok(B.repartir(f, en(0, 22, 30)) == [] and all("bonos_azar" not in r for r in f),
       "revés: 1 jugador + 1 NPC (usn None) no es «2 que llegaron»: nadie gana (el NPC no cuenta)")
    for semilla in range(20):
        f = filas(2) + [{"usn": None, "exp": 500, "coin": 30, "fallo": False}]
        if any(r["usn"] is None for _k, r in B.repartir(f, en(0, 22, 30), random.Random(semilla))):
            ok(False, f"semilla {semilla}: el bono le tocó a un NPC"); break
    else:
        ok(True, "con NPC en la carrera, el bono nunca le toca a un NPC (20 sorteos)")
    f = filas(2)
    g = B.repartir(f, en(0, 22, 30), random.Random(1))
    ok(len(g) == 2 and g[0][1] is not g[1][1], "con 2 que llegaron, uno cada uno")

    print("§4 el cobro y el cartel")
    H._difundir = lambda *a, **k: 0
    H._ULTIMO.update({"exp": None, "coin": None})
    H.vuelta(en(0, 22, 0), avisar=False)                         # lunes 22:00 = Ambos x2 (de fábrica)
    f = [{"usn": 1, "exp": 773, "coin": 0}, {"usn": 2, "exp": 300, "coin": 0}]
    LC.aplicar_rates_de_evento(f)
    B.repartir(f, en(0, 22, 0), random.Random(3))
    r = next(x for x in f if any(k == "soplon" for k, _v in x.get("bonos_azar", [])))
    otro = next(x for x in f if x is not r)
    base = {1: 773, 2: 300}[r["usn"]]
    ok(r["exp"] == base * 2 + 1000, f"la fila: el x2 y DESPUÉS +1000 (el x2 no dobla el bono): {r['exp']}")
    xp, rc, bt = LC.renglon_bonus_time(r)
    ok(xp == base and (7, base) in bt and (101, 1000) in bt,
       f"el cartel: la columna lo normal ({xp}), «BONUS TIME» +{base} y el Soplón (101) +1000 ({bt})")
    ok(xp + sum(v for t, v in bt if t in (7, 101, 103)) == r["exp"], "columna + renglones = lo que se cobra")
    xp2, _rc2, bt2 = LC.renglon_bonus_time(otro)
    ok((103, 1000) in bt2, f"y el otro se lleva el Sapo (103) ({bt2})")
    ok("¡Bono Soplón! +1.000 EXP" in (H.linea_de_carrera(r) or ""), f"la línea del chat: {H.linea_de_carrera(r)!r}")
    ajustes.BONUS_TIME_RENGLON = False
    try:
        ok(LC.renglon_bonus_time(r)[2] == [(101, 1000)], "con BONUS_TIME_RENGLON = False el bono igual sale aparte")
    finally:
        ajustes.BONUS_TIME_RENGLON = True
    ajustes.poner_rate("exp", 1.0)
    ajustes.poner_rate("coin", 1.0)

    print("§5 el panel")
    okg, msj = poner(soplon=True, sapo=False, desde=20, hasta=21, exp=1500)
    c = B.config()
    ok(okg and not c["de_fabrica"] and c["soplon"]["exp"] == 1500 and c["por"] == "gm_prueba", f"guardado: {msj}")
    acc = [a for a in almacen.at_acciones(50) if a.get("accion") == "bonos_azar"]
    ok(bool(acc), "queda en «Acciones admin»")
    for malo, que in ((dict(desde=23, hasta=22), "termina antes de empezar"), (dict(hasta=25), "pasa de las 24"),
                      (dict(exp=0), "0 de EXP"), (dict(dias=["lunes", "feriado"]), "un día que no existe")):
        okm, m = poner(**malo)
        ok(not okm, f"revés: {que} no pasa ({m})")
    ok(B.config()["soplon"]["exp"] == 1500, "y lo malo no pisó lo guardado")
    B.restablecer("gm_prueba")
    ok(B.config()["de_fabrica"], "volver a lo de fábrica")

    print("§6 nadie más cobra 101 / 103")
    from servidor.ajustes import CUPONES_PREMIO, BONO_DERROTA, BONO_HEROE, PAREJA_BONO_TIPO_EXP, PAREJA_BONO_TIPO_RCOIN
    usados = ({t for _q, t in CUPONES_PREMIO.values()} | {t for t, _v in BONO_DERROTA.values()}
              | {t for t, _v in BONO_HEROE.values()}
              | {PAREJA_BONO_TIPO_EXP, PAREJA_BONO_TIPO_RCOIN, ajustes.CIRCULO_BONO_TIPO_EXP}
              | set(range(ajustes.ALMA_BONO_TIPO_BASE + 1, ajustes.ALMA_BONO_TIPO_BASE + 6)))
    ok(not usados & {101, 103}, "los tipos 101 y 103 no los cobra nadie más (sólo dibujo: se paga por la fila)")

    print("§7 los avisos: al empezar, al terminar, 10 minutos antes, al prenderlo desde el panel y al entrar")
    DICHOS = []
    H._difundir = lambda texto_chat, cartel=None, color=None: DICHOS.append((texto_chat, cartel, color)) or 1
    B._ULTIMO.update({k: None for k in B.BONOS})
    B._PREVIO.clear()
    poner(soplon=False, sapo=False)
    poner(desde=22, hasta=23)                                    # sin avisar: lo de abajo usa horas inventadas
    B.vuelta(en(0, 21, 0), avisar=False)
    DICHOS.clear()
    for k in range(6):
        B.vuelta(en(0, 21, 50) + 20 * k + 0.3)
    ok([d[0] for d in DICHOS] == ["En 10 minutos empieza el Bono Soplón y el Bono Sapo (de 22:00 a 23:00): "
                                  "+1.000 EXP a un jugador al azar en cada carrera"],
       f"10 minutos antes, UNA vez ({[d[0] for d in DICHOS]})")
    DICHOS.clear()
    B.vuelta(en(0, 22, 0))
    ok(len(DICHOS) == 1 and DICHOS[0][0] == "¡Empezaron el Bono Soplón y el Bono Sapo! En cada carrera, dos jugadores al "
       "azar ganan +1.000 EXP cada uno (hasta las 23:00)" and DICHOS[0][1] and DICHOS[0][2] == ajustes.BONOS_AZAR_COLOR,
       f"al empezar: la línea en verde y el cartel «SERVIDOR» ({DICHOS})")
    ok(DICHOS[0][1] == "¡Bono Soplón y Bono Sapo activos!"
       and len(DICHOS[0][1].encode("cp1252")) <= ajustes.MEGAFONO_LARGO_MAX,
       f"el cartel, corto: entra en los {ajustes.MEGAFONO_LARGO_MAX} del cartel ({DICHOS[0][1]})")
    DICHOS.clear()
    B.vuelta(en(0, 22, 10))
    ok(DICHOS == [], "revés: mientras sigue, el «empezó» no se repite")
    B.vuelta(en(0, 22, 15))
    ok([d[0] for d in DICHOS] == ["¡Siguen el Bono Soplón y el Bono Sapo! +1.000 EXP a un jugador al azar en cada carrera "
                                  "· faltan 45 min para que termine (23:00)"],
       f"cada 15 minutos, cuánto falta ({[d[0] for d in DICHOS]})")
    DICHOS.clear()
    B.vuelta(en(0, 22, 25))
    ok(DICHOS == [], "revés: a los 10 minutos del recordatorio, todavía no")
    B.vuelta(en(0, 23, 0))
    ok([d[0] for d in DICHOS] == ["Terminó el Bono Soplón y el Bono Sapo"] and DICHOS[-1][1] is None,
       f"al terminar: sólo la línea ({DICHOS})")
    DICHOS.clear()
    B._ULTIMO.update({k: False for k in B.BONOS})
    real = B.activos
    B.activos = lambda ahora=None: ["sapo"]                       # «ahora» está en el horario del sapo
    try:
        poner(soplon=False, sapo=True, exp=1500)
    finally:
        B.activos = real
    ok([d[0] for d in DICHOS] == ["¡Empezó el Bono Sapo! En cada carrera, un jugador al azar gana +1.500 EXP (hasta las 23:00)"],
       f"prendido desde el panel en su horario: se avisa al guardar ({DICHOS})")

    class _Con:
        cerrado = False

        def __init__(self):
            self.env = []

        def send_ff55(self, sub, pk, name=""):
            self.env.append((sub, pk))

    con = _Con()
    poner()
    ok(B.al_entrar(con, en(0, 22, 30)) and len(con.env) == 1 and b"Bono Sapo" in con.env[0][1],
       "al entrar con los bonos andando: una línea sólo para él")
    ok(not B.al_entrar(_Con(), en(0, 15, 0)), "revés: fuera de horario, al entrar no se dice nada")
    B.restablecer("gm_prueba")

    print("\ntodo bien" if not FALLAS else f"\n⛔ {len(FALLAS)} fallas")
    return 1 if FALLAS else 0


if __name__ == "__main__":
    sys.exit(main())
