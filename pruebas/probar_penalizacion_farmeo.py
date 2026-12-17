#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_penalizacion_farmeo — la PENALIZACIÓN POR FARMEAR se cumple en partidas, y se le avisa al jugador (17-dic-2026).

    python pruebas/probar_penalizacion_farmeo.py

Eñeños: «al ser penalizado que el servidor avise solo al infractor», «3 partidas sin cobrar, luego de dejar de repetir la
misma; si sigue jugando la misma sigue castigado; si termina las 3 y vuelve a repetir hasta ser sancionado, pasa a 5, luego
8, 12, 15, 18…», «los penalizados no tienen un acabarse penalización». Cada cosa con su revés.

§1 la escalera de partidas (función pura)
§2 lo pillan farmeando: no cobra, le quedan 3 y se lo dicen SÓLO a él · revés: repetir la canción sin otra señal no sanciona
§3 repetir la misma canción no descuenta · una partida sin jugar tampoco · otra canción sí · a la 4.ª cobra
§4 vuelve a farmear: 5, después 8 · la penalización sobrevive a cerrar el juego y a reiniciar el server
§5 no deja pendiente, no suma faltas y no lo echa · un GM lo puede perdonar · con el castigo apagado cobra y no corre
"""
import os
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix="r2b_farmeo_")
os.environ.update(R2_BASE=os.path.join(TMP, "datos.db"), R2_LOG=os.path.join(TMP, "servidor.log"),
                  R2_ANTITRAMPA=os.path.join(TMP, "antitrampa.jsonl"), R2_LOG_CONSOLA="0")
for _k in ("R2_CUENTAS_URL", "R2_CUENTAS_FICHA_INTERNA"):
    os.environ.pop(_k, None)
sys.path.insert(0, RAIZ)
for _s in (sys.stdout, sys.stderr):
    try:
        _s.reconfigure(encoding="utf-8", errors="replace")
    except Exception:                                              # noqa: BLE001
        pass

from servidor import almacen, antitrampa as AT, notas, salas       # noqa: E402
from servidor.ajustes import ANTITRAMPA_REGLAS                     # noqa: E402

FALLAS = []
REPE, OTRAS = 500, (601, 602, 603, 604, 605, 606, 607, 608)


def ok(cond, que):
    print(("  ok  " if cond else "  MAL ") + que)
    if not cond:
        FALLAS.append(que)


class Jugador:
    def __init__(self, usn):
        self.usn, self.dicho, self.cerrado, self.room_id, self.n = usn, [], False, 1, 0

    def send_ff55(self, cmd, data=b"", name=""):
        if cmd == 0x08:
            self.dicho.append(bytes(data))

    def textos(self):
        t = [d[d[0] + 2:-2].decode("cp1252") for d in self.dicho]
        self.dicho = []
        return t


def carrera(j, cancion, campana=False, jugo=True, res=None):
    """Una partida terminada. -> ¿NO cobra?"""
    j.n += 1
    if campana:
        AT.al_campana(j)
    with AT._cuentas_lock:
        AT._sesion(j.usn)["hola"] = True                           # tiene nuestra dll
    AT.al_hablar(j)
    if res:
        return AT.juzgar_cartel(j, res[0] + j.n if res[0] != AT.FRAME_SIN_META else res[0], res[1], res[2], 10, cancion)
    return AT.juzgar_cartel(j, 9000 + j.n, (100 + j.n) if jugo else 0, 80 if jugo else 0, 50 if jugo else 0, cancion)


def farmear(j, cancion=REPE):
    """Repite la misma tocando la campana hasta que lo pillan. -> cuántas tardó (o None)."""
    for i in range(1, 41):
        if carrera(j, cancion, campana=True):
            return i
    return None


def cuenta(usn, nombre):
    c = almacen.conectar()
    c.execute("INSERT OR REPLACE INTO users (uid, username, pass_hash) VALUES (?, ?, 'x')", (usn, nombre))
    c.execute("INSERT OR REPLACE INTO chars (uid, nickname, gender, char_id, exp, coin) VALUES (?, ?, 0, 130900, 0, 0)",
              (usn, nombre))
    c.commit()


def main():
    notas.combo_total_de = lambda cancion: 5000
    notas.nivel_de = lambda cancion, por_defecto=None: 5
    notas.duracion_minima_de = lambda cancion: None
    notas.titulo_de = lambda cancion: "Canon D" if cancion == REPE else "Otra"
    a_gms = []
    AT._avisar_gms = a_gms.append
    for u, n in ((7001, "farmero"), (7002, "honesto"), (7003, "vecino")):
        cuenta(u, n)

    print("§1 · la escalera")
    ok([AT.partidas_de_castigo(i) for i in range(1, 10)] == [3, 5, 8, 12, 15, 18, 21, 24, 27], "3, 5, 8, 12, 15, 18 y de a 3 más")

    print("§2 · lo pillan y se le avisa sólo a él")
    h = Jugador(7002)
    ok(not any(carrera(h, REPE) for _ in range(20)) and not h.textos(), "revés: repetir 20 veces SIN otra señal no penaliza ni molesta")
    j, v = Jugador(7001), Jugador(7003)
    salas.CONEXIONES.update({7001: j, 7003: v})
    ok(farmear(j) is not None, "repetir la misma con campana en todas: penalizado, esa partida no cobra")
    ok(almacen.farmeo_castigo("farmero") == {"nivel": 1, "faltan": 3, "cancion": REPE}, "debe 3 partidas, anotadas en su cuenta")
    t = j.textos()
    ok(any("3 partidas sin EXP ni Rcoin" in x for x in t) and any("Canon D" in x for x in t), f"se le dice cuántas y cómo se cumple: {t}")
    ok(all(len(x) <= 42 and x.isascii() for x in t) and all(
        len(x) <= 42 for m in AT.FARMEO_AVISO.values()
        for x in m.format(n=27, p="partidas", f="faltan", cancion="'" + "M" * 18 + "'").split("|")), "todas las líneas, de 42 letras como mucho y sin tildes (el chat las corta)")
    AT.farmeo_en_la_sala(j)
    ok(j.textos() == t, "de vuelta en la sala (el chat se limpia) se lo repite igual")
    AT.farmeo_en_la_sala(j)
    ok(not j.textos(), "revés: una sola vez")
    ok(not v.textos() and len(a_gms) >= 1, "a los demás no les llega nada (los GM conectados sí lo ven)")

    print("§3 · cómo se cumple")
    ok(all(carrera(j, REPE) for _ in range(4)) and almacen.farmeo_castigo("farmero")["faltan"] == 3,
       "sigue con la misma: no cobra y no descuenta ninguna")
    ok(any("no descuenta" in x for x in j.textos()), "y se lo dice")
    ok(carrera(j, OTRAS[0], jugo=False) and almacen.farmeo_castigo("farmero")["faltan"] == 3, "una partida sin jugar tampoco descuenta")
    for que, res in (("parado toda la carrera (combo 0, 10 %)", (9000, 0, 10)), ("unas teclas sueltas (combo 12, 20 %)", (9000, 12, 20)),
                     ("precisión pero sin combo (3)", (9000, 3, 90)), ("jugó bien y se fue antes de la meta", (AT.FRAME_SIN_META, 300, 95))):
        ok(carrera(j, OTRAS[1], res=res) and almacen.farmeo_castigo("farmero")["faltan"] == 3, f"tampoco: {que}")
    ok(j.textos().count("No descuenta: juegala y llega a la meta") == 5, "y cada vez se lo dice")
    ok(AT.partida_jugada(9000, 10, 40), "revés: un principiante que la jugó y llegó (combo 10, 40 %) sí descuenta")
    faltan = []
    for c in OTRAS[:3]:
        ok(carrera(j, c), f"otra canción ({c}): no cobra…")
        faltan.append(almacen.farmeo_castigo("farmero")["faltan"])
    ok(faltan == [2, 1, 0], f"…y va descontando {faltan}")
    t = j.textos()
    ok("Penalizacion: te falta 1 partida" in t and "Penalizacion cumplida" in t, f"se le cuenta y se le dice que terminó: {t}")
    ok(not carrera(j, OTRAS[3]), "★ la siguiente COBRA")
    ok(not any(carrera(j, REPE) for _ in range(3)) and not j.textos(), "y volver a jugar esa canción un par de veces no es farmear")

    print("§4 · reincide: 5, después 8")
    ok(farmear(j) and almacen.farmeo_castigo("farmero")["faltan"] == 5, "la segunda vez debe 5")
    ok(not any(p["regla"] == "farmeo" for p in almacen.antitrampa_pendientes(0)), "(sin pendientes para el admin)")
    carrera(j, OTRAS[0])
    with AT._cuentas_lock:
        AT._CUENTAS.clear()
    AT._FARMEO.clear()                                             # cerró el juego y además se reinició el server
    j = Jugador(7001)
    ok(AT.farmeo_recordar(j) and any("Te faltan 4 partidas" in x for x in j.textos()), "cerrar el juego no la borra: al volver le recuerda que faltan 4")
    ok([carrera(j, c) for c in OTRAS[1:6]] == [True] * 4 + [False], "cumple las 4 que le quedaban y vuelve a cobrar")
    ok(not AT.farmeo_recordar(j), "revés: sin nada pendiente no le recuerda nada")
    ok(farmear(j) and almacen.farmeo_castigo("farmero")["faltan"] == 8, "la tercera vez debe 8")

    print("§5 · lo que NO hace, el perdón y el interruptor")
    ok(almacen.antitrampa_faltas("farmero") == 0 and not AT.fue_expulsado(j) and not j.cerrado, "ni faltas, ni expulsión, ni baneo")
    AT.CASTIGOS = False
    ok(not carrera(j, OTRAS[0]) and almacen.farmeo_castigo("farmero")["faltan"] == 8, "castigos apagados: cobra y la cuenta queda quieta")
    AT.CASTIGOS = True
    ok(carrera(j, OTRAS[0]) and almacen.farmeo_castigo("farmero")["faltan"] == 7, "revés: prendidos, sigue donde estaba")
    ANTITRAMPA_REGLAS["farmeo"] = "registrar"
    ok(not carrera(j, OTRAS[1]), "con sólo el farmeo en «anotar», también cobra")
    ANTITRAMPA_REGLAS["farmeo"] = "expulsar"
    r = AT.perdonar_pendientes("farmero", "gm")
    ok(any("ya no debe" in x for x in r) and almacen.farmeo_castigo("farmero") == {"nivel": 2, "faltan": 0, "cancion": 0},
       f"un GM lo perdona: no debe nada y esa vez no cuenta ({r})")
    ok(not carrera(j, OTRAS[2]), "y cobra ya")
    ok(AT.perdonar_pendientes("honesto", "gm")[0].endswith("no tiene detecciones pendientes"), "revés: a quien no debe nada, lo dice")
    ok(farmear(j) and almacen.farmeo_castigo("farmero")["faltan"] == 8, "si vuelve a farmear después del perdón, salta otra vez (8)")

    print(f"\n{'⛔ ' + str(len(FALLAS)) + ' mal' if FALLAS else '✅ todo bien'}")
    return 1 if FALLAS else 0


if __name__ == "__main__":
    sys.exit(main())
