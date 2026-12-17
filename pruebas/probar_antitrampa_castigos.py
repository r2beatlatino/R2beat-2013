#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_antitrampa_castigos — los CASTIGOS EN VIVO, la ZONA de memoria y el DESHACER (29-nov-2026).

    python pruebas/probar_antitrampa_castigos.py

Eñeños: «switches activar desactivar castigos de exp rcoin» · «¿podríamos permitir por sección de memoria reportada
por la dll?» · «todo puede ir o volver a un estado pasado». Sin el juego: la base va a una carpeta temporal.
Cada cosa con su revés (el caso que tiene que dar lo contrario).

§1 el interruptor general: apagado, el que no cobraba vuelve a cobrar SIN reabrir el juego; prendido, otra vez no
§2 una regla sola a «registrar»: suelta sólo a los que frenó ESA regla
§3 lo sancionado por un GM no lo suelta un interruptor
§4 apagado, lo nuevo no queda pendiente para la tanda
§5 permitir la ZONA (4 KB) de una dirección
§6 deshacer un permiso: los eventos vuelven a su estado y los pendientes a la tanda
§7 deshacer una falta (local): una menos, nunca bajo 0, y el baneo
§8 `codigo_previo` trae su dirección como firma
"""
import os
import shutil
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix="r2b_at_castigos_")
os.environ.update(R2_BASE=os.path.join(TMP, "datos.db"), R2_CHARS_DB=os.path.join(TMP, "chars_db.json"),
                  R2_CUENTAS=os.path.join(TMP, "cuentas.json"), R2_SESIONES=os.path.join(TMP, "sesiones.json"),
                  R2_LOG=os.path.join(TMP, "servidor.log"), R2_STATUS=os.path.join(TMP, "status.json"),
                  R2_ANTITRAMPA=os.path.join(TMP, "antitrampa.jsonl"), R2_LOG_CONSOLA="0", PYTHONIOENCODING="utf-8")
for _k in ("R2_CUENTAS_URL", "R2_CUENTAS_FICHA_INTERNA"):         # la escalera LOCAL (sin Coordinador)
    os.environ.pop(_k, None)
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                  # noqa: BLE001
    pass

from servidor import almacen, antitrampa, antitrampa_eventos as eventos, basedatos   # noqa: E402

EXE_BUENO = next(iter(antitrampa.ANTITRAMPA_EXE_MD5))
DLL = next(iter(antitrampa._dlls_nuestras()), "") if antitrampa._dlls_nuestras() else ""
FALLAS = []


def ok(cond, que):
    print(("  ok  " if cond else "  MAL ") + que)
    if not cond:
        FALLAS.append(que)


class Socket:
    def __init__(self):
        self.cerrado = False

    def shutdown(self, _como):
        self.cerrado = True


class Conn:
    room_id = None
    room_mode = 0
    room_colab = False

    def __init__(self, usn):
        self.usn = usn
        self.conn = Socket()
        self.enviados = []
        self.addr = ("127.0.0.1", 5000)

    def send_ff55(self, cmd, body, name=""):
        self.enviados.append((cmd, name))


def cuenta(nombre):
    usn, _m = basedatos.cuenta_crear(nombre, nombre[0].upper() * 64)
    return usn


def jugador(nombre):
    c = Conn(cuenta(nombre))
    antitrampa.al_ff59(c, f"USN:{c.usn}\nR2AT v=1 exe={EXE_BUENO} previo=0{' dll=' + DLL if DLL else ''} lat=60")
    return c


def cobra(c):
    """¿La próxima carrera le paga? (lo que mira `juzgar_cartel` antes de juzgar el cartel)."""
    return not antitrampa._revisar_cuenta(c)


def evs(**f):
    eventos.esperar()
    return almacen.ev_listar(f, 500)


def pendientes_de(nombre):
    return [f for f in almacen.antitrampa_pendientes(0) if f.get("cuenta") == nombre]


# ═══ 1 · el interruptor general ═════════════════════════════════════════════════════════════════════════════════
def probar_general():
    print("§1 el interruptor general (sin reiniciar, sin reabrir el juego):")
    ok(antitrampa.ANTITRAMPA_SILENCIOSO, "control: el modo silencioso está prendido (expulsar = retener y pendiente)")
    c = jugador("tool1")
    ok(cobra(c), "revés: antes de detectar nada, cobra")
    antitrampa.anotar(c, "modulo_prohibido", "tiene cargado toolbit.dll", {}, firma="toolbit.dll")
    ok(not cobra(c), "ToolBit detectado: NO cobra")
    antitrampa.CASTIGOS = False
    try:
        ok(cobra(c), "castigos APAGADOS: vuelve a cobrar en la próxima carrera, sin reabrir el juego")
        ok(antitrampa.accion_de("modulo_prohibido") == "registrar", "y la acción vigente de la regla es «registrar»")
        ok(antitrampa.accion_de("dll_desconocida") == "avisar", "revés: lo que sólo avisa sigue avisando")
    finally:
        antitrampa.CASTIGOS = True
    ok(not cobra(c), "revés: prendidos otra vez, vuelve a no cobrar (la detección no se perdió)")


# ═══ 2 · una regla sola ═════════════════════════════════════════════════════════════════════════════════════════
def probar_una_regla():
    print("§2 una regla sola a «registrar» suelta sólo a los que frenó esa regla:")
    a, b = jugador("tool2"), jugador("bot2")
    antitrampa.anotar(a, "modulo_prohibido", "tiene cargado toolbit.dll", {}, firma="toolbit.dll")
    antitrampa.anotar(b, "juego_automatico", "el juego toca solo", {})
    ok(not cobra(a) and not cobra(b), "control: los dos frenados")
    viejo = antitrampa.ANTITRAMPA_REGLAS["modulo_prohibido"]
    antitrampa.ANTITRAMPA_REGLAS["modulo_prohibido"] = "registrar"
    try:
        ok(cobra(a), "ToolBit a «registrar»: el del ToolBit vuelve a cobrar")
        ok(not cobra(b), "revés: el del juego automático sigue sin cobrar")
        d = jugador("tool2b")
        antitrampa.anotar(d, "modulo_prohibido", "tiene cargado toolbit.dll", {}, firma="toolbit.dll")
        ok(cobra(d) and not pendientes_de("tool2b"), "y un ToolBit nuevo sólo se anota: cobra y no queda para la tanda")
    finally:
        antitrampa.ANTITRAMPA_REGLAS["modulo_prohibido"] = viejo
    ok(not cobra(a), "revés: la regla otra vez en «expulsar», el del ToolBit vuelve a no cobrar")


# ═══ 3 · lo sancionado ══════════════════════════════════════════════════════════════════════════════════════════
def probar_sancionado():
    print("§3 lo que un GM ya sancionó no lo suelta un interruptor:")
    c = jugador("sanc3")
    antitrampa.anotar(c, "juego_automatico", "el juego toca solo", {})
    lineas = antitrampa.sancionar_tanda("ana", ya=True, solo_cuenta="sanc3")
    ok(any("sanc3" in x or "EXPULSADO" in x for x in lineas), f"la tanda lo sancionó: {lineas[-1]}")
    antitrampa.CASTIGOS = False
    try:
        ok(not cobra(c), "castigos apagados: el SANCIONADO sigue sin cobrar el resto de la sesión")
    finally:
        antitrampa.CASTIGOS = True
    antitrampa.soltar_sancion("sanc3")
    ok(not cobra(c), "deshecha la sanción vuelve a «por decidir»: su detección (prendida) lo sigue frenando")
    antitrampa.CASTIGOS = False
    try:
        ok(cobra(c), "revés: ya no está SANCIONADO, así que apagar los castigos sí lo suelta")
    finally:
        antitrampa.CASTIGOS = True


# ═══ 4 · apagado, nada a la tanda ═══════════════════════════════════════════════════════════════════════════════
def probar_sin_tanda():
    print("§4 con los castigos apagados lo nuevo no queda pendiente:")
    antitrampa.CASTIGOS = False
    try:
        c = jugador("apag4")
        accion = antitrampa.anotar(c, "farmeo", "señales: misma_cancion, carreras_sin_hablar", {})
        ok(accion == "registrar" and not pendientes_de("apag4") and not c.conn.cerrado,
           "apagado: farmeo sólo se anota (ni pendiente ni expulsión)")
        ok(evs(cuenta="apag4", regla="farmeo"), "pero queda en la lista de eventos")
    finally:
        antitrampa.CASTIGOS = True
    c = jugador("pren4")
    antitrampa.anotar(c, "farmeo", "señales: misma_cancion, carreras_sin_hablar", {})
    ok(not pendientes_de("pren4"), "prendido, el farmeo tampoco deja pendiente: se cumple en partidas (17-dic, probar_penalizacion_farmeo.py)")
    antitrampa.anotar(c, "juego_automatico", "gancho del juego automático", {})
    ok(pendientes_de("pren4"), "revés: prendido, una trampa sí queda pendiente para la tanda")


# ═══ 5 · la zona de memoria ═════════════════════════════════════════════════════════════════════════════════════
def probar_zona():
    print("§5 permitir la ZONA de memoria (4 KB) de una dirección:")
    ok(eventos.zona_de("0x005010E5") == "zona:0x00501000", "0x005010E5 está en la zona 0x00501000")
    ok(eventos.zona_de("toolbit.dll") is None and eventos.zona_de("") is None, "revés: un md5 o nada no tiene zona")
    a = jugador("mem5")
    antitrampa.anotar(a, "codigo_modificado", "1 página tocada en 0x005010E5", {}, firma="0x005010E5")
    e = evs(cuenta="mem5", regla="codigo_modificado")[0]
    bien, msj, info = eventos.permitir("ana", e["evento"], zona=True)
    ok(bien and info["firma"] == "zona:0x00501000", f"permitir la zona: {msj}")
    ok(eventos.es_permitido("codigo_modificado", "0x00501F00"), "otra dirección de la MISMA zona: permitida")
    ok(not eventos.es_permitido("codigo_modificado", "0x00502000"), "revés: la zona de al lado, no")
    ok(not eventos.es_permitido("trampa_conocida", "0x005010E5"), "revés: una trampa CONOCIDA en esa zona sigue avisando")
    b = jugador("mem5b")
    antitrampa.anotar(b, "codigo_modificado", "1 página tocada en 0x00501A00", {}, firma="0x00501A00")
    ok(evs(cuenta="mem5b", regla="codigo_modificado")[0]["estado"] == "permitido", "lo nuevo de esa zona entra permitido")
    antitrampa.anotar(b, "codigo_modificado", "1 página tocada en 0x00630010", {}, firma="0x00630010")
    ok(any(x["estado"] == "nuevo" for x in evs(cuenta="mem5b", regla="codigo_modificado")),
       "revés: lo de otra zona entra como nuevo")
    c = jugador("mem5c")
    antitrampa.anotar(c, "modulo_prohibido", "tiene cargado lento.dll", {}, firma="lento.dll")
    e = evs(cuenta="mem5c", regla="modulo_prohibido")[0]
    bien, _m, info = eventos.permitir("ana", e["evento"], zona=True)
    ok(not bien and info is None, "revés: un evento sin dirección no se permite por zona")


# ═══ 6 · deshacer un permiso ════════════════════════════════════════════════════════════════════════════════════
def probar_deshacer_permiso():
    print("§6 deshacer un permiso: todo vuelve a como estaba:")
    a = jugador("des6")
    antitrampa.anotar(a, "modulo_prohibido", "tiene cargado raro6.dll", {}, firma="raro6.dll")
    e = evs(cuenta="des6", regla="modulo_prohibido")[0]
    eventos.revisar("ana", e["evento"], "revisado")
    ok(pendientes_de("des6"), "control: estaba pendiente para la tanda")
    bien, _m, info = eventos.permitir("ana", e["evento"])
    ok(bien and evs(cuenta="des6", regla="modulo_prohibido")[0]["estado"] == "permitido" and not pendientes_de("des6"),
       "permitido: el evento pasa a permitido y el pendiente se perdona")
    ok(info["antes"] == {e["evento"]: "revisado"} and len(info["pendientes_ids"]) == 1,
       "y devuelve lo necesario para deshacerlo (estado de antes y pendientes)")
    eventos.quitar_permiso("ana", info["regla"], info["firma"])
    n, p = eventos.volver_atras("ana", info["antes"], info["pendientes_ids"], "permitir raro6")
    ok(n == 1 and p == 1, f"deshacer: {n} evento y {p} pendiente")
    ok(evs(cuenta="des6", regla="modulo_prohibido")[0]["estado"] == "revisado", "el evento vuelve a «revisado»")
    ok(len(pendientes_de("des6")) == 1, "y el pendiente vuelve a la tanda")
    ok(eventos.volver_atras("ana", {}, info["pendientes_ids"], "otra vez")[1] == 0,
       "revés: reabrir lo que ya está pendiente no cambia nada")


# ═══ 7 · deshacer una falta ═════════════════════════════════════════════════════════════════════════════════════
def probar_deshacer_falta():
    print("§7 deshacer una falta (escalera local):")
    usn = cuenta("falta7")
    almacen.antitrampa_sumar_falta(usn, "farmeo")
    almacen.antitrampa_sumar_falta(usn, "farmeo")
    ok(almacen.antitrampa_faltas("falta7") == 2, "control: lleva 2 faltas")
    almacen.banear_cuenta("falta7")
    r = antitrampa.deshacer_falta("falta7", desbanear=True)
    ok(r["faltas"] == 1 and r["desbaneada"] and r["enenos_id"] is None, f"una falta menos y desbaneada: {r}")
    ok(not almacen.ev_resumen_cuenta("falta7")["baneada"], "el login ya no la rechaza")
    r = antitrampa.deshacer_falta("falta7")
    r = antitrampa.deshacer_falta("falta7")
    ok(r["faltas"] == 0 and not r["desbaneada"], "revés: nunca baja de 0, y sin `desbanear` no desbanea nada")


# ═══ 8 · codigo_previo con firma ════════════════════════════════════════════════════════════════════════════════
def probar_previo():
    print("§8 «ya tocado al abrir el juego» trae su dirección:")
    c = Conn(cuenta("previo8"))
    antitrampa.al_ff59(c, f"USN:{c.usn}\nR2AT v=1 exe={EXE_BUENO} previo=1 previo_va=0x00433210 lat=60")
    e = evs(cuenta="previo8", regla="codigo_previo")
    ok(e and e[0]["firma"] == "0x00433210", "el evento trae la dirección como firma (se puede permitir o su zona)")
    d = Conn(cuenta("previo8b"))
    antitrampa.al_ff59(d, f"USN:{d.usn}\nR2AT v=1 exe={EXE_BUENO} previo=0 lat=60")
    ok(not evs(cuenta="previo8b", regla="codigo_previo"), "revés: con previo=0 no hay evento")


def main():
    try:
        probar_general()
        probar_una_regla()
        probar_sancionado()
        probar_sin_tanda()
        probar_zona()
        probar_deshacer_permiso()
        probar_deshacer_falta()
        probar_previo()
    finally:
        eventos.esperar()
        shutil.rmtree(TMP, ignore_errors=True)
    print()
    if FALLAS:
        print(f"ROJO · {len(FALLAS)} mal:")
        for f in FALLAS:
            print("   -", f)
        sys.exit(1)
    print("VERDE")


if __name__ == "__main__":
    main()
