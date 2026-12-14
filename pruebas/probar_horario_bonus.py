#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_horario_bonus — el «Bonus Time» semanal (`servidor/horario_bonus.py`, 03-dic-2026).

    §1 la tabla de `ajustes.HORARIO_BONUS` es la planilla de anonimo03, hora por hora (7 × 24) y 39 / 39 / 51 h
    §2 los bordes: 12:00 entra, 13:59 sí, 14:00 no · domingo 23:59 sí, lunes 00:00 no · hora de Perú (UTC−5)
    §3 el reloj mueve las perillas de `.rate`, avisa al cambiar          ⟲ sin cambio no avisa ni toca nada
    §4 un `.rate` a mano manda hasta que el horario cambia ESA perilla    ⟲ la otra perilla no se pisa
    §5 un reinicio en medio de una franja sigue con el bonus             ⟲ arrancar sin bonus no avisa «terminó»
    §6 el cobro: el x2 del horario dobla la fila y con la sala en x2 da x4
    §7 un error de tipeo (en ajustes o en la ventana) no pasa: días, horas, solapes, multiplicador
    §9 el aviso al EMPEZAR (05-dic): cartel de sistema del server + línea en color, «hasta las…», y al que entra con el x2 andando
                                                                 ⟲ al terminar, sin cartel · ⟲ al entrar sin x2, nada
    §11 el recordatorio cada 10 minutos mientras dura el x2 («¡Seguimos en evento x2!…»)
    §12 el renglón «Bonus Time» del cartel (columna normal + el cartel del x2: BONUS TIME / EXP x2 / RCOIN; el saldo igual)
    §10 «.bonus» (ahora / el próximo / hoy), la línea «Bonus Time: +… de más» y la EXP de CÍRCULO por ronda ganada
        (1.º 2.000 · 2.º 1.000 · 3.º 500 · equipo ganador 2.000 · x2 en el Bonus Time · el tope del nivel)
    §13 cada evento con su aviso: «Bonus Time» (los dos) · «Evento EXP x2» · «Evento RCoin x2» · el «En 10 minutos…» UNA vez
    §14 el Bono Navidad (24-dic 12:00 → 25-dic 12:00, x2.5): manda sobre el semanal, sus avisos y su renglón
    §8 la ventana: guardar (manda sobre ajustes, queda en la base y en «Acciones admin»), apagar, volver al de fábrica

    python pruebas/probar_horario_bonus.py
"""
import os
import sys
import tempfile
from datetime import datetime, timedelta, timezone

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass

_TMP = tempfile.mkdtemp(prefix="r2_horario_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")

from servidor import ajustes, chat, horario_bonus as H            # noqa: E402

FALLAS = []


def ok(cond, texto):
    print(f"  {'ok  ' if cond else '⛔  '} {texto}")
    if not cond:
        FALLAS.append(texto)


PERU = timezone(timedelta(hours=-5))
LUNES = datetime(2026, 12, 7, tzinfo=PERU)                       # 7-dic-2026 es lunes
assert LUNES.weekday() == 0


def en(dia, h, m=0):
    """El timestamp del `dia` (0 = lunes) a las h:m de Perú."""
    return (LUNES + timedelta(days=dia, hours=h, minutes=m)).timestamp()


# La planilla, tal cual (filas 10:00…23:00; "—" = normal). Columnas: lunes … domingo.
_ = "—"
E, C, A = "EXP x2", "RCoin x2", "Ambos x2"
PLANILLA = {
    10: (_, _, _, _, _, A, A), 11: (_, _, _, _, _, A, A),
    12: (E, C, E, C, A, _, _), 13: (E, C, E, C, A, _, _),
    14: (_, _, _, _, _, _, _), 15: (_, _, _, _, _, _, _),
    16: (_, _, _, _, _, E, E), 17: (_, _, _, _, _, E, E),
    18: (_, _, _, _, _, C, C), 19: (C, E, C, E, A, C, C),
    20: (C, E, C, E, A, A, A), 21: (A, A, A, A, A, A, A),
    22: (A, A, A, A, A, A, A), 23: (_, _, _, _, A, A, A),
}


def esperado(celda):
    return {"exp": 2.0 if celda in (E, A) else 1.0, "coin": 2.0 if celda in (C, A) else 1.0}


def reiniciar():
    H._ULTIMO.update({"exp": None, "coin": None})
    H._RECORDAR["ts"] = None
    ajustes.poner_rate("exp", 1.0)
    ajustes.poner_rate("coin", 1.0)


AVISOS, CARTELES, COLORES = [], [], []


def _atrapar(texto_chat, cartel=None, color=None):
    AVISOS.append(texto_chat)
    COLORES.append(ajustes.HORARIO_BONUS_COLOR if color is None else color)
    if cartel:
        CARTELES.append(cartel)
    return 3


H_DIFUNDIR = H._difundir
H._difundir = _atrapar


def main():
    print("§1 la tabla es la planilla")
    malas = [(d, h) for d in range(7) for h in range(24)
             if H.que_toca(en(d, h, 30)) != esperado(PLANILLA.get(h, (_,) * 7)[d])]
    ok(not malas, f"las 168 horas de la semana coinciden con la planilla{'' if not malas else f' (no: {malas[:5]})'}")
    ok(H.horas_semanales() == (39, 39, 51), f"39 h de EXP x2, 39 h de RCoin x2, 51 h con evento ({H.horas_semanales()})")

    print("§2 los bordes")
    ok(H.que_toca(en(0, 12, 0))["exp"] == 2.0, "lunes 12:00 en punto ya es EXP x2")
    ok(H.que_toca(en(0, 13, 59))["exp"] == 2.0, "lunes 13:59 todavía es EXP x2")
    ok(H.que_toca(en(0, 14, 0)) == {"exp": 1.0, "coin": 1.0}, "revés: lunes 14:00 ya es normal")
    ok(H.que_toca(en(6, 23, 59)) == {"exp": 2.0, "coin": 2.0}, "domingo 23:59 sigue Ambos x2")
    ok(H.que_toca(en(7, 0, 0)) == {"exp": 1.0, "coin": 1.0}, "revés: el lunes 00:00 siguiente es normal")
    utc = datetime(2026, 12, 8, 2, 30, tzinfo=timezone.utc).timestamp()   # = lunes 21:30 de Perú
    ok(H.que_toca(utc) == {"exp": 2.0, "coin": 2.0}, "martes 02:30 UTC es lunes 21:30 en Perú: Ambos x2")

    print("§3 el reloj")
    ajustes.HORARIO_BONUS_RECORDAR_MIN = 0                     # el recordatorio tiene su §11
    reiniciar()
    AVISOS.clear()
    m = H.vuelta(en(0, 19, 10))
    ok(m.get("coin") == 2.0 and ajustes.rate_de("coin") == 2.0 and ajustes.rate_de("exp") == 1.0,
       "lunes 19:10: RCoin x2 (la perilla del .rate)")
    ok(AVISOS == ["Evento RCoin x2 (hasta las 21:00)"], f"y se avisa a todos, con hasta cuándo ({AVISOS})")
    AVISOS.clear()
    ok(H.vuelta(en(0, 20, 30)) == {} and not AVISOS, "revés: dentro de la misma franja no toca nada ni avisa")
    ok(H.vuelta(en(0, 20, 50)) == {} and AVISOS == ["En 10 minutos empieza el Bonus Time: EXP y RCoin x2 (de 21:00 a 23:00)"],
       f"★ 10 minutos antes de que se sume la EXP: «En 10 minutos empieza…» ({AVISOS})")
    AVISOS.clear()
    H.vuelta(en(0, 20, 51))
    ok(not AVISOS, "revés: el aviso de antes sale una sola vez")
    m = H.vuelta(en(0, 21, 0))
    ok(m == {"exp": 2.0} and ajustes.rate_de("exp") == 2.0, "lunes 21:00: se suma la EXP (sólo esa perilla se mueve)")
    ok(AVISOS == ["Terminó el evento RCoin x2 · ahora: Bonus Time: EXP y RCoin x2 (hasta las 23:00)"],
       f"se suma la EXP: «… ahora: Bonus Time: EXP y RCoin x2 (hasta las 23:00)» ({AVISOS})")
    ok(all(len(t.encode("cp1252")) < 0xFF for t in (H.texto({"exp": 1.0, "coin": 1.0}), H.texto({"exp": 2.0, "coin": 1.0}))),
       "los avisos entran en una línea de chat (cp1252, < 255)")

    ajustes.HORARIO_BONUS_RECORDAR_MIN = 10
    print("§4 el .rate a mano")
    ajustes.poner_rate("exp", 3.0)                               # un GM: `.rate exp 3`
    ajustes.poner_rate("coin", 1.0)                              # y `.rate coin 1`
    H.vuelta(en(0, 22, 30))
    ok(ajustes.rate_de("exp") == 3.0 and ajustes.rate_de("coin") == 1.0,
       "el .rate del GM manda mientras el horario no cambia")
    AVISOS.clear()
    H.vuelta(en(0, 23, 0))
    ok(ajustes.rate_de("exp") == 1.0 and ajustes.rate_de("coin") == 1.0, "a las 23:00 el horario vuelve a mandar")
    ok(AVISOS == ["Terminó el Bonus Time: EXP y RCoin vuelven a lo normal"], f"y avisa que terminó ({AVISOS})")
    H.vuelta(en(1, 12, 0))                                       # martes 12: RCoin x2
    ajustes.poner_rate("exp", 1.5)
    H.vuelta(en(1, 19, 0))                                       # martes 19: EXP x2, RCoin normal
    ok(ajustes.rate_de("exp") == 2.0, "el horario cambia la EXP: pisa el x1.5 del GM")
    ajustes.poner_rate("exp", 1.5)
    H.vuelta(en(1, 21, 0))                                       # martes 21: Ambos (cambia la RCoin, no la EXP)
    ok(ajustes.rate_de("exp") == 1.5 and ajustes.rate_de("coin") == 2.0,
       "revés: si sólo cambia la RCoin, la EXP del GM no se pisa")

    print("§5 el reinicio")
    reiniciar()
    AVISOS.clear()
    H.vuelta(en(5, 21, 15))                                      # sábado 21:15, recién arrancado
    ok(ajustes.rate_de("exp") == 2.0 and ajustes.rate_de("coin") == 2.0, "arrancar en medio de una franja: sigue el x2")
    reiniciar()
    AVISOS.clear()
    m = H.vuelta(en(2, 3, 0))
    ok(m and not AVISOS, "revés: arrancar a las 03:00 (sin bonus) no avisa «terminó»")
    ok(H.resumen(en(4, 20, 0)).endswith("EXP x2 · RCoin x2"), f"`.rate` muestra el horario ({H.resumen(en(4, 20, 0))})")

    print("§6 el cobro")
    from servidor import lobby_carrera, salas
    reiniciar()
    H.vuelta(en(6, 22, 0))
    filas = [{"exp": 100, "coin": 50}]
    lobby_carrera.aplicar_rates_de_evento(filas)
    base = ajustes.FF28_BASECOIN
    ok(filas[0]["exp"] == 200 and filas[0]["coin"] == (50 + base) * 2 - base, f"Ambos x2 dobla la fila ({filas[0]})")
    salas.poner_rate_sala(999, "exp", 2.0)
    ok(lobby_carrera.rate_efectivo("exp", 999) == 4.0, "con la sala en x2: x4 (como con el .rate a mano)")
    salas.limpiar_rate_sala(999)
    reiniciar()

    print("§7 errores de tipeo (en ajustes y en la ventana)")
    antes = dict(ajustes.HORARIO_BONUS)
    try:
        ajustes.HORARIO_BONUS["miércoles"] = [(12, 14, "exp")]
        _h, err = H.validar(H.de_fabrica())
        ok(err and "miércoles" in err, f"un día con tilde en ajustes se avisa ({err})")
        del ajustes.HORARIO_BONUS["miércoles"]
        ajustes.HORARIO_BONUS["lunes"] = [(12, 14, "xp")]
        _h, err = H.validar(H.de_fabrica())
        ok(bool(err), f"un «qué» mal escrito se avisa ({err})")
    finally:
        ajustes.HORARIO_BONUS.clear()
        ajustes.HORARIO_BONUS.update(antes)
    for malo, que in (({"x": 2, "dias": {"lunes": [[14, 12, "exp"]]}}, "termina antes de empezar"),
                      ({"x": 2, "dias": {"lunes": [[12, 25, "exp"]]}}, "pasa de las 24"),
                      ({"x": 2, "dias": {"lunes": [[12, 15, "exp"], [14, 16, "rcoin"]]}}, "dos franjas que se pisan"),
                      ({"x": 50, "dias": {}}, "un multiplicador fuera de x1…x10"),
                      ({"x": "dos", "dias": {}}, "un multiplicador que no es número"),
                      ({"x": 2, "dias": {"lunes": [[12, 14, "ambos"]], "feriado": []}}, "un día que no existe")):
        _h, err = H.validar(malo)
        ok(bool(err), f"revés: no se acepta {que} ({err})")
    h, err = H.validar({"activo": True, "x": 2, "dias": {"lunes": [[14, 16, "exp"], [12, 14, "rcoin"]]}})
    ok(not err and h["dias"]["lunes"][0][0] == 12 and h["dias"]["domingo"] == [],
       "una franja pegada a otra sí vale; se ordenan y los días que faltan quedan vacíos")

    print("§8 la ventana: guardar, apagar y volver al de fábrica")
    from servidor import almacen
    reiniciar()
    AVISOS.clear()
    H._CACHE.clear()
    ok(H.horario()["de_fabrica"] and H.horas_semanales() == (39, 39, 51), "sin nada guardado: el de fábrica")
    nuevo = {"activo": True, "x": 3, "dias": {"martes": [[3, 5, "exp"]]}}
    ok_, msj = H.guardar(nuevo, "ana")
    ok(ok_ and not H.horario()["de_fabrica"] and H.horario()["por"] == "ana", f"guardar desde la ventana ({msj})")
    ok(H.que_toca(en(1, 4, 0)) == {"exp": 3.0, "coin": 1.0} and H.que_toca(en(0, 21, 30)) == {"exp": 1.0, "coin": 1.0},
       "lo guardado manda sobre el de fábrica (martes 04:00 EXP x3; el lunes 21:30 ya no)")
    H._CACHE.clear()
    ok(H.horario()["x"] == 3.0, "queda en la base: sobrevive a un reinicio (se vuelve a leer)")
    acc = almacen.at_acciones(5)
    ok(acc and acc[0]["accion"] == "horario_bonus" and acc[0]["admin"] == "ana", "queda en «Acciones admin»")
    ok_, msj = H.guardar({"x": 2, "dias": {"lunes": [[12, 15, "exp"], [14, 16, "rcoin"]]}}, "ana")
    ok(not ok_ and H.horario()["x"] == 3.0, f"revés: uno inválido no se guarda y queda el anterior ({msj})")
    H.vuelta(en(1, 4, 0))
    AVISOS.clear()
    ok_, _m = H.guardar({**nuevo, "activo": False}, "ana")
    ok(H.que_toca(en(1, 4, 0)) == {"exp": 1.0, "coin": 1.0} and H.resumen() == "horario bonus: apagado",
       "apagado: el horario dice x1 y `.rate` lo dice")
    ok(any("terminó" in t for t in AVISOS) or ajustes.rate_de("exp") == 1.0, "al apagarlo en medio de una franja vuelve a x1")
    ok_, _m = H.restablecer("beto")
    ok(ok_ and H.horario()["de_fabrica"] and H.horas_semanales() == (39, 39, 51), "«Volver al de fábrica»")
    e = H.estado(en(0, 21, 30))
    ok(e["ahora"] == {"exp": 2.0, "coin": 2.0} and e["hora"] == "lunes 21:30" and e["horas"]["evento"] == 51,
       f"lo que muestra la ventana ({e['hora']}, {e['horas']})")
    reiniciar()

    print("§9 el aviso al empezar el x2")
    reiniciar()
    AVISOS.clear()
    CARTELES.clear()
    H.vuelta(en(0, 19, 10))
    ok(CARTELES == ["¡Bono RCoin x2 activo!"], f"empieza: el cartel del server ({CARTELES})")
    CARTELES.clear()
    H.vuelta(en(0, 21, 0))
    ok(CARTELES == ["¡Bonus Time activo!"], f"se suma la EXP: otro cartel ({CARTELES})")
    CARTELES.clear()
    AVISOS.clear()
    H.vuelta(en(0, 23, 0))
    ok(not CARTELES and AVISOS == ["Terminó el Bonus Time: EXP y RCoin vuelven a lo normal"],
       "revés: al terminar, sólo la línea del chat (sin cartel)")
    ajustes.HORARIO_BONUS_CARTEL = False
    H.vuelta(en(1, 12, 0))
    ok(not CARTELES and AVISOS[-1].startswith("Evento RCoin x2"), "revés: con el cartel apagado, sólo el chat")
    ajustes.HORARIO_BONUS_CARTEL = True
    ok(H.hasta(en(4, 19, 30)) == "00:00" and H.hasta(en(6, 23, 59)) == "00:00", "el viernes de 19 a 24: «hasta las 00:00»")
    # lo de verdad: la línea en color y el cartel por la red, a cada conectado
    from servidor import salas

    class Falsa:
        cerrado = False

        def __init__(self):
            self.env = []

        def send_ff55(self, cmd, payload, name=None):
            self.env.append((cmd, bytes(payload)))

    a, b = Falsa(), Falsa()
    b.cerrado = True
    antes_con = dict(salas.CONEXIONES)
    salas.CONEXIONES.clear()
    salas.CONEXIONES.update({901: a, 902: b})
    try:
        n = H_DIFUNDIR("Bonus Time: EXP y RCoin x2 (hasta las 23:00)", "¡Empezó el Bonus Time! EXP y RCoin x2 hasta las 23:00")
        chat_ = [p for c, p in a.env if c == 0x08]
        cartel_ = [p for c, p in a.env if c == 0x40]
        ok(n == 1 and chat_ and chat_[0][-1] == ajustes.HORARIO_BONUS_COLOR, "la línea del chat sale en color (amarillo)")
        ok(cartel_ and cartel_[0][0] == 0x12 and cartel_[0][1:5] == b"\xff\xff\xff\xff" and cartel_[0][5:14] == b"\x08SERVIDOR"
           and "¡Empezó".encode("cp1252") in cartel_[0],
           "y el cartel de SISTEMA del server (FF40 0x12, u32 FFFFFFFF, «SERVIDOR»), no un megáfono del juego")
        ok(not b.env, "revés: a una conexión cerrada no se le manda nada")
        a.env.clear()
        H_DIFUNDIR("¡Seguimos en evento x2! …", None, color=ajustes.HORARIO_BONUS_RECORDAR_COLOR)
        ok([p[-1] for c, p in a.env] == [8], "★ el paquete del recordatorio lleva el naranja (8) y nada de cartel")
        a.env.clear()
        reiniciar()
        ok(H.al_entrar(a, en(5, 21, 0)) and a.env and b"en curso" in a.env[0][1] and b"23:59" not in a.env[0][1]
           and b"00:00" in a.env[0][1], "al entrar con el x2 andando: «Bonus Time en curso… (hasta las 00:00)»")
        a.env.clear()
        ok(not H.al_entrar(a, en(0, 15, 0)) and not a.env, "revés: al entrar sin x2, nada")
    finally:
        salas.CONEXIONES.clear()
        salas.CONEXIONES.update(antes_con)
        reiniciar()

    print("§10 «.bonus», la línea al terminar la carrera y la EXP de círculo por ronda ganada")
    reiniciar()
    H._CACHE.clear()
    lin = H.para_jugador(en(0, 21, 30))
    ok(lin[0] == "Bonus Time AHORA: EXP y RCoin x2 hasta las 23:00", f"«.bonus» en una franja: lo de ahora ({lin[0]})")
    ok(lin[1] == "Próximo: mañana a las 12:00 (hasta las 14:00): Evento RCoin x2", f"y el próximo ({lin[1]})")
    ok(lin[2] == "Hoy (x2): 12-14 EXP · 19-21 RCoin · 21-23 EXP y RCoin", f"y el de hoy ({lin[2]})")
    lin = H.para_jugador(en(0, 15, 0))
    ok(lin[0] == "Ahora no hay ningún evento x2." and lin[1] == "Próximo: hoy a las 19:00 (hasta las 21:00): Evento RCoin x2",
       f"«.bonus» fuera de franja: «ahora no» y el próximo de hoy ({lin[:2]})")
    lin = H.para_jugador(en(0, 20, 0))
    ok(lin[1].startswith("Próximo: hoy a las 21:00") and "EXP y RCoin x2" in lin[1],
       f"el próximo también es cuando SE SUMA algo ({lin[1]})")
    ok(all(len(x.encode("cp1252")) < 0xFF for x in lin), "las líneas entran en el chat")
    ok("bonus" in ajustes.CONSOLA_SIN_GM, "«.bonus» lo puede usar cualquier jugador (CONSOLA_SIN_GM)")
    # la línea al terminar: lo DE MÁS que marcó aplicar_rates_de_evento
    from servidor import lobby_carrera
    H.vuelta(en(6, 22, 0))
    filas = [{"exp": 1000, "coin": 100}, {"exp": 0, "coin": 0}]
    lobby_carrera.aplicar_rates_de_evento(filas)
    ok(filas[0]["bonus_ev"] == {"exp": 1000, "x_exp": 2.0, "coin": 100 + ajustes.FF28_BASECOIN, "x_coin": 2.0, "ambos": True},
       f"el cobro anota lo de más ({filas[0]['bonus_ev']})")
    ok(H.linea_de_carrera(filas[0]) == f"Bonus Time: +1.000 EXP · +{100 + ajustes.FF28_BASECOIN} RCoin de más",
       f"la línea: «Bonus Time: +1.000 EXP · +… RCoin de más» ({H.linea_de_carrera(filas[0])})")
    ok(H.linea_de_carrera({"exp": 5}) is None, "revés: sin evento ni círculo, no se dice nada")
    ok(H.linea_de_carrera({"exp": 5}, ("ZeRo", 2000)) == "tu círculo ZeRo +2.000 EXP", "sin evento, sólo el círculo")
    # la EXP de círculo por ronda ganada, contra una base de verdad
    from servidor import almacen, circulos
    from servidor.basedatos import cuenta_crear, hash_pass
    from servidor.misiones import db_create_char

    def pj(n):
        u, _m = cuenta_crear(n, hash_pass("x"))
        db_create_char(u, {"char_id": 130900, "gender": 0, "nick": n, "parts": []})
        return u

    lider, otro = pj("circlider"), pj("circotro")
    circulos.crear(lider, "ZeRo", saltear_nivel=True)
    cid = almacen.circulo_de(lider)["id"]
    reiniciar()                                                  # rate x1
    exp0 = almacen.economia_circulo(cid)["exp"]
    ok(circulos.ronda_ganada(lider, 1, None, 4) == ("ZeRo", 2000), "1.º en individual: +2.000 al círculo")
    ok(circulos.ronda_ganada(lider, 2, None, 4) == ("ZeRo", 1000)
       and circulos.ronda_ganada(lider, 3, None, 4) == ("ZeRo", 500), "2.º +1.000 · 3.º +500")
    ok(circulos.ronda_ganada(lider, 4, None, 4) is None, "revés: 4.º no suma")
    ok(circulos.ronda_ganada(lider, 5, True, 6) == ("ZeRo", 2000) and circulos.ronda_ganada(lider, 1, False, 6) is None,
       "en equipos: el equipo ganador +2.000 (aunque llegue 5.º) · revés: el que perdió, nada (aunque llegue 1.º)")
    ok(circulos.ronda_ganada(lider, 1, None, 1) is None, "revés: corriendo solo no suma")
    ok(circulos.ronda_ganada(lider, 1, None, 4, coop=True) is None
       and circulos.ronda_ganada(lider, 1, None, 4, fallo=True) is None, "revés: ni el cooperativo ni el que no llegó")
    ok(circulos.ronda_ganada(otro, 1, None, 4) is None, "revés: sin círculo, nada")
    ok(almacen.economia_circulo(cid)["exp"] == exp0 + 5500,
       f"quedó en la base: +5.500 ({almacen.economia_circulo(cid)['exp'] - exp0})")
    H.vuelta(en(6, 22, 0))                                       # Bonus Time EXP x2
    ok(circulos.ronda_ganada(lider, 1, None, 4) == ("ZeRo", 4000), "en el Bonus Time (EXP x2): +4.000")
    almacen.poner_economia_circulo(cid, exp=circulos.tope_de(1) - 300)
    ok(circulos.ronda_ganada(lider, 1, None, 4) == ("ZeRo", 300), "se frena en el tope del nivel (como las donaciones)")
    almacen.poner_economia_circulo(cid, nivel=10, exp=5)
    ok(circulos.ronda_ganada(lider, 1, None, 4) == ("ZeRo", 0), "revés: en el nivel 10 no suma")
    ok(H.linea_de_carrera({}, ("ZeRo", 0)) is None, "y con 0 no se dice nada del círculo")
    # ★ 14-dic: la EXP del círculo en el cartel (renglón 69 «Rpunto Círculo») y el cobro acredita ESO mismo
    almacen.poner_economia_circulo(cid, nivel=1, exp=0)
    H.vuelta(en(6, 22, 0))                                       # Bonus Time EXP x2
    gan = {"usn": lider, "slot": 0, "exp": 900, "coin": 50}
    per = {"usn": otro, "slot": 1, "exp": 400, "coin": 50}
    ctx = {"coop": False}
    ren = lobby_carrera._renglon_circulo_ronda(gan, None, 0, False, {0: 1, 1: 2}, [gan, per], ctx)
    ok(ren == [(ajustes.CIRCULO_RONDA_TIPO, 4000)] and ajustes.CIRCULO_RONDA_TIPO == 69,
       f"el cartel: renglón 69 con lo que gana el círculo en el Bonus Time (+4.000) ({ren})")
    ok(almacen.economia_circulo(cid)["exp"] == 0, "dibujarlo no acredita nada")
    ren2 = lobby_carrera._renglon_circulo_ronda(gan, None, 0, False, {0: 1, 1: 2}, [gan, per], ctx)
    ok(ren2 == ren, "el cartel se puede rearmar: se calcula UNA vez por fila")
    reiniciar()                                                  # aunque el x2 termine antes del cobro…
    ok(circulos.ronda_ganada(lider, 1, None, 2, pedido=gan["circulo_ronda"]) == ("ZeRo", 4000)
       and almacen.economia_circulo(cid)["exp"] == 4000, "…el cobro acredita lo que se dibujó (+4.000)")
    ok(lobby_carrera._renglon_circulo_ronda(per, None, 0, False, {0: 1, 1: 2}, [gan, per], ctx) == []
       and per["circulo_ronda"] is None and circulos.ronda_ganada(otro, 2, None, 2, pedido=None) is None,
       "revés: sin círculo no hay renglón, y el cobro no vuelve a calcular")
    ret = {"usn": lider, "slot": 0, "exp": 900, "retenido": True}
    ok(lobby_carrera._renglon_circulo_ronda(ret, None, 0, False, {0: 1}, [ret, per], ctx) == [],
       "revés: el retenido por el antitrampa no suma al círculo")
    from servidor.ajustes import BONO_DERROTA, BONO_HEROE, CUPONES_PREMIO, PROFECIAS
    ok(69 not in ({t for _q, t in CUPONES_PREMIO.values()} | {t for t, _v in BONO_DERROTA.values()}
                  | {t for t, _v in BONO_HEROE.values()} | {t for _q, a, b in PROFECIAS.values() for t in (a, b)}
                  | {ajustes.PAREJA_BONO_TIPO_EXP, ajustes.PAREJA_BONO_TIPO_RCOIN, ajustes.CIRCULO_BONO_TIPO_EXP}),
       "el 69 no lo cobra el jugador (es EXP del círculo)")
    reiniciar()

    print("§11 el recordatorio mientras dura el x2 (cada 10 minutos)")
    reiniciar()
    H._PREVIO["ts"] = None
    AVISOS.clear()
    CARTELES.clear()
    H.vuelta(en(0, 21, 0))
    ok(len(AVISOS) == 1, f"al empezar, el anuncio de siempre ({AVISOS})")
    H.vuelta(en(0, 21, 5))
    ok(len(AVISOS) == 1, "a los 5 minutos todavía nada")
    H.vuelta(en(0, 21, 10))
    ok(AVISOS[-1] == "¡Seguimos en el Bonus Time! EXP y RCoin x2 · faltan 1 h 50 min para que termine (23:00)",
       f"a los 10 minutos: «¡Seguimos en evento x2! …» ({AVISOS[-1]})")
    ok(len(CARTELES) == 1, "el recordatorio va sólo al chat (sin cartel)")
    ok(COLORES[-1] == ajustes.HORARIO_BONUS_RECORDAR_COLOR == 8 and COLORES[0] == ajustes.HORARIO_BONUS_COLOR == 1,
       f"★ el recordatorio en NARANJA (8), el anuncio en amarillo (1) ({COLORES})")
    H.vuelta(en(0, 21, 10, ) + 20)
    H.vuelta(en(0, 21, 15))
    ok(len(AVISOS) == 2, "no se repite antes de otros 10 minutos")
    H.vuelta(en(0, 21, 20))
    ok(len(AVISOS) == 3, "y a los 20, otra vez")
    H.vuelta(en(0, 22, 0))
    ok(AVISOS[-1].endswith("faltan 1 h para que termine (23:00)"), f"a las 22:00: «faltan 1 h» ({AVISOS[-1]})")
    H.vuelta(en(0, 22, 10))
    ok(AVISOS[-1].endswith("faltan 50 min para que termine (23:00)"), f"a las 22:10: «faltan 50 min» ({AVISOS[-1]})")
    ok(H._falta(20) == "1 min" and H._falta(3600 * 2 + 600) == "2 h 10 min", "el «falta» se lee bien")
    reiniciar()
    H.vuelta(en(0, 19, 0))
    H.vuelta(en(0, 20, 10))
    ok(AVISOS[-1] == "¡Seguimos en el evento RCoin x2! · faltan 50 min para el cambio de las 21:00",
       f"si a las 21:00 no termina sino que cambia (se suma la EXP), no dice «termine» ({AVISOS[-1]})")
    H.vuelta(en(0, 23, 0))
    n = len(AVISOS)
    H.vuelta(en(0, 23, 10))
    H.vuelta(en(0, 23, 30))
    ok(len(AVISOS) == n, "revés: terminado el x2, no se recuerda nada")
    ajustes.HORARIO_BONUS_RECORDAR_MIN = 0
    try:
        reiniciar()
        AVISOS.clear()
        H.vuelta(en(0, 21, 0))
        H.vuelta(en(0, 21, 30))
        ok(len(AVISOS) == 1, "revés: con HORARIO_BONUS_RECORDAR_MIN = 0, sin recordatorio")
    finally:
        ajustes.HORARIO_BONUS_RECORDAR_MIN = 10
        reiniciar()

    print("§12 el renglón «Bonus Time» del cartel (ícono «Bono Duplicar», como el Bono Pareja)")
    from servidor import lobby_carrera as LC
    reiniciar()
    H.vuelta(en(0, 22, 0))                                        # EXP y RCoin x2
    fila = {"exp": 773, "coin": 0}
    LC.aplicar_rates_de_evento([fila])
    ok(fila["exp"] == 1546 and fila["coin"] == 400, f"la fila trae el x2 adentro: se cobra 1.546 EXP y 800 RCoin ({fila})")
    xp, rc, bt = LC.renglon_bonus_time(fila)
    ok((xp, rc) == (773, 0), f"la columna muestra lo normal: 773 EXP y 0+400 RCoin ({xp}, {rc})")
    ok(bt == [(7, 773), (8, 400)], f"y los renglones «Bono Duplicar»: +773 EXP (7) · +400 RCoin (8) ({bt})")
    ok(xp + bt[0][1] == fila["exp"] and rc + bt[1][1] == fila["coin"], "columna + renglón = lo que se cobra")
    ok(LC.renglon_bonus_time(fila, mision=True)[2] == [(7, 773)], "en la misión coop, sin renglón de RCoin")
    ok(LC.renglon_bonus_time(dict(fila, fallo=True))[2] == [], "revés: el que no llegó, sin renglón")
    reiniciar()
    H.vuelta(en(0, 19, 30))                                       # sólo RCoin x2
    fila = {"exp": 773, "coin": 0}
    LC.aplicar_rates_de_evento([fila])
    ok(LC.renglon_bonus_time(fila) == (773, 0, [(51, 400)]),
       "con RCoin x2 solo: sólo el renglón de RCoin, con el cartel «RCOIN» (51), no «BONUS TIME»")
    reiniciar()
    H.vuelta(en(0, 12, 0))                                        # sólo EXP x2
    fila = {"exp": 773, "coin": 0}
    LC.aplicar_rates_de_evento([fila])
    ok(LC.renglon_bonus_time(fila) == (773, 0, [(126, 773)]), "con EXP x2 solo: el cartel «EXP x2» (126), no «BONUS TIME»")
    ok(LC.renglon_bonus_time(fila, mision=True)[2] == [(126, 773)], "y en la misión, igual")
    reiniciar()
    H.vuelta(en(0, 22, 0))
    fila = {"exp": 773, "coin": 0}
    LC.aplicar_rates_de_evento([fila])
    ok(LC.renglon_bonus_time(fila, mision=True)[2] == [(7, 773)],
       "con los DOS x2 en la misión (sin renglón de RCoin) la EXP sigue diciendo «BONUS TIME» (7)")
    reiniciar()
    fila = {"exp": 773, "coin": 0}
    LC.aplicar_rates_de_evento([fila])
    ok(LC.renglon_bonus_time(fila) == (773, 0, []), "revés: sin x2, ni renglón ni cambio")
    ajustes.BONUS_TIME_RENGLON = False
    try:
        H.vuelta(en(0, 22, 0))
        fila = {"exp": 773, "coin": 0}
        LC.aplicar_rates_de_evento([fila])
        ok(LC.renglon_bonus_time(fila) == (1546, 400, []), "con BONUS_TIME_RENGLON = False: como antes (todo en la columna)")
    finally:
        ajustes.BONUS_TIME_RENGLON = True
        reiniciar()
    from servidor.ajustes import CUPONES_PREMIO, BONO_DERROTA, PAREJA_BONO_TIPO_EXP, PAREJA_BONO_TIPO_RCOIN
    usados = ({t for _q, t in CUPONES_PREMIO.values()} | {t for t, _v in BONO_DERROTA.values()}
              | {PAREJA_BONO_TIPO_EXP, PAREJA_BONO_TIPO_RCOIN, ajustes.CIRCULO_BONO_TIPO_EXP})
    ok(not usados & {7, 8, 51, 126}, "los tipos 7, 8, 51 y 126 no los cobra nadie más (sólo dibujo: no se paga dos veces)")

    print("§13 cada evento con su aviso (anonimo03: «Bonus Time» sólo con los dos) y el aviso previo UNA vez")
    reiniciar()
    H.vuelta(en(0, 11, 0), avisar=False)                          # lunes 11:00: nada · 12:00 EXP x2
    AVISOS.clear()
    for k in range(30):                                           # cada 20 s, con los decimales del reloj real
        H.vuelta(en(0, 11, 50) + 20 * k + 0.437 * (k % 7))
    previos = [a for a in AVISOS if a.startswith("En ")]
    ok(previos == ["En 10 minutos empieza el evento EXP x2 (de 12:00 a 14:00)"],
       f"el «En 10 minutos…» sale UNA vez aunque el reloj tenga decimales ({previos})")
    reiniciar()
    AVISOS.clear()
    CARTELES.clear()
    H.vuelta(en(0, 12, 0))
    ok(AVISOS[0] == "Evento EXP x2 (hasta las 14:00)" and CARTELES == ["¡Bono EXP x2 activo!"],
       f"EXP x2 solo: «Evento EXP x2», no «Bonus Time» ({AVISOS[0]} · {CARTELES})")
    H.vuelta(en(0, 12, 10))
    ok(AVISOS[-1] == "¡Seguimos en el evento EXP x2! · faltan 1 h 50 min para que termine (14:00)", f"su recordatorio ({AVISOS[-1]})")
    AVISOS.clear()
    H.vuelta(en(0, 14, 0))
    ok(AVISOS == ["Terminó el evento EXP x2: EXP y RCoin vuelven a lo normal"], f"y su final ({AVISOS})")
    ok(H.nombre({"exp": 2.0, "coin": 2.0}) == "Bonus Time" and H.nombre({"exp": 1.0, "coin": 2.0}) == "evento RCoin x2"
       and H.nombre({"exp": 1.0, "coin": 1.0}) is None, "los tres nombres: Bonus Time · evento EXP x2 · evento RCoin x2")
    ok(H.linea_de_carrera({"bonus_ev": {"exp": 773, "x_exp": 2.0}}) == "Evento EXP x2: +773 EXP de más",
       "la línea al terminar la carrera también dice de qué evento")
    reiniciar()

    print("§14 el Bono Navidad: EXP y RCoin x2.5 del 24 a las 12:00 al 25 a las 12:00 (manda sobre el semanal)")
    NAV = 17                                                      # 24-dic-2026 es jueves: LUNES + 17 días
    ok(H.que_toca(en(NAV, 11, 59)) == {"exp": 1.0, "coin": 1.0}, "24-dic 11:59: todavía lo de siempre")
    r = H.que_toca(en(NAV, 12, 0))
    ok(dict(r) == {"exp": 2.5, "coin": 2.5} and r.especial and H.nombre(r) == "Bono Navidad",
       "24-dic 12:00: EXP y RCoin x2.5, «Bono Navidad» (y no el RCoin x2 del jueves)")
    ok(dict(H.que_toca(en(NAV + 1, 11, 59))) == {"exp": 2.5, "coin": 2.5}, "25-dic 11:59: sigue")
    ok(H.nombre(H.que_toca(en(NAV + 1, 12, 0))) == "Bonus Time", "revés: 25-dic 12:00 vuelve el semanal (viernes: Bonus Time)")
    ok(H.que_toca(en(NAV + 1, 12, 0)) != H.que_toca(en(NAV + 1, 11, 59)), "el reloj ve el cambio")
    reiniciar()
    ajustes.HORARIO_BONUS_RECORDAR_MIN = 15
    try:
        H.vuelta(en(NAV, 11, 0), avisar=False)
        AVISOS.clear()
        CARTELES.clear()
        for k in range(30):
            H.vuelta(en(NAV, 11, 50) + 20 * k + 0.37)
        ok(AVISOS == ["En 10 minutos empieza el Bono Navidad: EXP y RCoin x2.5 (de 12:00 a 12:00 del 25/12)"]
           and CARTELES == ["¡Bono Navidad en 10 minutos!"], f"10 minutos antes, una vez ({AVISOS} · {CARTELES})")
        AVISOS.clear()
        CARTELES.clear()
        H.vuelta(en(NAV, 12, 0))
        ok(AVISOS == ["Bono Navidad: EXP y RCoin x2.5 (hasta las 12:00 del 25/12)"] and CARTELES == ["¡Bono Navidad activo!"],
           f"al empezar: «¡Bono Navidad activo!» y hasta cuándo ({AVISOS} · {CARTELES})")
        ok(ajustes.rate_de("exp") == 2.5 and ajustes.rate_de("coin") == 2.5, "las perillas en x2.5")
        H.vuelta(en(NAV, 12, 15))
        ok(AVISOS[-1] == "¡Seguimos en el Bono Navidad! EXP y RCoin x2.5 · faltan 23 h 45 min para el cambio de las 12:00 del 25/12",
           f"cada 15 minutos, cuánto falta ({AVISOS[-1]})")
        fila = {"exp": 1000, "coin": 0}
        from servidor import lobby_carrera as LC
        LC.aplicar_rates_de_evento([fila])
        xp, rc, bt = LC.renglon_bonus_time(fila)
        ok(fila["exp"] == 2500 and (99, 1500) in bt and (100, fila["coin"] - rc) in bt and xp == 1000,
           f"el resultado: x2.5 y su renglón «Bono Navidad» (99 EXP / 100 RCoin) ({fila} · {bt})")
        ok(H.linea_de_carrera(fila).startswith("Bono Navidad: +1.500 EXP"), f"la línea: {H.linea_de_carrera(fila)!r}")
        AVISOS.clear()
        CARTELES.clear()
        H.vuelta(en(NAV + 1, 12, 0))
        ok(AVISOS == ["Terminó el Bono Navidad · ahora: Bonus Time: EXP y RCoin x2 (hasta las 14:00)"],
           f"al terminar, lo dice y sigue el semanal ({AVISOS})")
        ok(H.especial_vigente() is None, "y el resultado ya no dice Navidad")
    finally:
        ajustes.HORARIO_BONUS_RECORDAR_MIN = 10
        reiniciar()
        H._ESP_AHORA["e"] = None

    print("\ntodo bien" if not FALLAS else f"\n⛔ {len(FALLAS)} fallas")
    return 1 if FALLAS else 0


if __name__ == "__main__":
    sys.exit(main())
