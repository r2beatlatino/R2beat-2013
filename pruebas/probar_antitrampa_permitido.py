#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_antitrampa_permitido — LO PERMITIDO del antitrampa (28-nov-2026).

    python pruebas/probar_antitrampa_permitido.py

Eñeños: «una pastilla "Permitido" para marcar X y mandarlo a la sección "Permitido"». Un ADMIN da por buena UNA cosa
(regla + firma: la dll con ese md5, el módulo…) para todos: lo abierto pasa a `permitido`, lo que se detecte después
entra ya como `permitido` y SIN castigo. Sin el juego: la base va a una carpeta temporal. Cada cosa con su revés.
"""
import json
import os
import shutil
import sqlite3
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix="r2b_at_permitido_")
os.environ.update(R2_BASE=os.path.join(TMP, "datos.db"), R2_CHARS_DB=os.path.join(TMP, "chars_db.json"),
                  R2_CUENTAS=os.path.join(TMP, "cuentas.json"), R2_SESIONES=os.path.join(TMP, "sesiones.json"),
                  R2_LOG=os.path.join(TMP, "servidor.log"), R2_STATUS=os.path.join(TMP, "status.json"),
                  R2_ANTITRAMPA=os.path.join(TMP, "antitrampa.jsonl"), R2_LOG_CONSOLA="0", PYTHONIOENCODING="utf-8")
sys.path.insert(0, RAIZ)

from servidor import almacen, antitrampa, antitrampa_eventos as eventos, basedatos   # noqa: E402

EXE_BUENO = next(iter(antitrampa.ANTITRAMPA_EXE_MD5))
DLL_RARA = "a1b2c3d4e5f6"           # INVENTADA: ⛔ no usar un md5 real (el 2df15a9f del pedido ES la dll de develop
#                                     #    desde el #31, y en el CI cuenta como nuestra: no hay evento y la prueba no prueba nada)
DLL_OTRA = "999999999999"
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


def evs(**f):
    eventos.esperar()
    return almacen.ev_listar(f, 500)


def hola(c, dll):
    antitrampa.al_ff59(c, f"USN:{c.usn}\nR2AT v=1 exe={EXE_BUENO} previo=0 dll={dll} lat=60")


# ═══ 1 · la columna nueva entra en una base vieja ═════════════════════════════════════════════════════════════════
def probar_migracion():
    print("una base de ANTES (sin la columna firma):")
    c = sqlite3.connect(os.path.join(TMP, "vieja.db"))
    c.executescript("CREATE TABLE antitrampa_eventos (id INTEGER PRIMARY KEY, evento TEXT, regla TEXT, evidencia TEXT);"
                    "CREATE TABLE users (uid INTEGER PRIMARY KEY);")
    cols = lambda: {r[1] for r in c.execute("PRAGMA table_info(antitrampa_eventos)")}   # noqa: E731
    ok("firma" not in cols(), "revés: la base vieja no tiene la columna")
    almacen._migrar_esquema(c)
    ok("firma" in cols(), "la migración la agrega sin tocar lo demás")
    almacen._migrar_esquema(c)
    ok("firma" in cols(), "y correrla dos veces no falla")
    c.close()


# ═══ 2 · permitir una dll ═════════════════════════════════════════════════════════════════════════════════════════
def probar_permitir():
    print("permitir la dll rara (la cosa de UN evento, para todos):")
    ok(DLL_RARA not in antitrampa._dlls_nuestras() and DLL_OTRA not in antitrampa._dlls_nuestras(),
       "control: las dos dll «raras» de la prueba no son ninguna de las nuestras (si no, no hay evento)")
    a, b = Conn(cuenta("miyuki")), Conn(cuenta("otro"))
    hola(a, DLL_RARA)
    antitrampa.al_ff59(a, "R2AT modulo=speedhack.dll s=2")
    hola(b, DLL_OTRA)
    e = evs(cuenta="miyuki", regla="dll_desconocida")
    ok(len(e) == 1 and e[0]["estado"] == "nuevo" and e[0]["firma"] == DLL_RARA,
       "revés: antes de permitir, la dll rara entra como NUEVO y con su firma (el md5)")
    ok(not eventos.es_permitido("dll_desconocida", DLL_RARA), "revés: todavía no está permitida")
    bien, msj, info = eventos.permitir("ana", e[0]["evento"], "es el ReShade de Miyuki")
    ok(bien and info["regla"] == "dll_desconocida" and info["firma"] == DLL_RARA and info["eventos"] == 1, f"permitir: {msj}")
    e = evs(cuenta="miyuki", regla="dll_desconocida")[0]
    ok(e["estado"] == "permitido" and e["revisado_por"] == "ana", "el evento pasa a la sección «permitido», con quién")
    ok(evs(cuenta="miyuki", regla="modulo_prohibido")[0]["estado"] == "nuevo",
       "revés: el OTRO evento de la misma cuenta (otra regla) sigue sin revisar")
    ok(evs(cuenta="otro", regla="dll_desconocida")[0]["estado"] == "nuevo",
       "revés: la OTRA dll rara (otro md5) sigue sin revisar")
    hola(a, DLL_RARA)                                                # el juego reabierto: sesión nueva
    e = evs(cuenta="miyuki", regla="dll_desconocida")
    ok(len(e) == 2 and e[0]["estado"] == "permitido" and e[0]["accion"] == "permitido",
       "la próxima vez entra YA como permitido (no aparece en «Sin revisar»)")
    c = Conn(cuenta("tercero"))
    hola(c, DLL_RARA)
    ok(evs(cuenta="tercero", regla="dll_desconocida")[0]["estado"] == "permitido", "y vale para TODAS las cuentas")
    hola(c, DLL_OTRA)
    ok(evs(cuenta="tercero", regla="dll_desconocida")[0]["estado"] == "nuevo",
       "revés: en esa misma cuenta, otro md5 entra como nuevo")
    acc = almacen.at_acciones(20)
    ok(any(x["accion"] == "permitir" and DLL_RARA in (x["detalle"] or "") for x in acc), "queda en las acciones, con qué")


# ═══ 3 · lo permitido no castiga ══════════════════════════════════════════════════════════════════════════════════
def probar_sin_castigo():
    print("lo permitido no castiga (no retiene, no avisa, no expulsa, no va a la tanda):")
    c = Conn(cuenta("castigo"))
    hola(c, DLL_RARA)
    accion = antitrampa.anotar(c, "modulo_prohibido", "tiene cargado lentohack.dll", {}, firma="lentohack.dll")
    ok(accion not in ("registrar", None), f"revés: sin permiso, la regla hace lo suyo ({accion})")
    e = evs(cuenta="castigo", regla="modulo_prohibido")[0]
    bien, _m, info = eventos.permitir("ana", e["evento"])
    ok(bien and info["firma"] == "lentohack.dll", "se permite ese módulo")
    d = Conn(cuenta("castigo2"))
    hola(d, DLL_RARA)
    accion = antitrampa.anotar(d, "modulo_prohibido", "tiene cargado lentohack.dll", {}, firma="lentohack.dll")
    ok(accion == "registrar" and not d.conn.cerrado, "permitido: sólo anota (sin expulsar)")
    ok("modulo_prohibido" not in antitrampa._sesion(d.usn)["reglas"], "y no cuenta para la correlación")
    ok(not evs(cuenta="castigo2", regla="modulo_prohibido")[0].get("pendiente"), "ni queda para la tanda")
    accion = antitrampa.anotar(d, "modulo_prohibido", "tiene cargado otrohack.dll", {}, firma="otrohack.dll")
    ok(accion != "registrar", f"revés: OTRO módulo sí hace lo suyo ({accion})")


def probar_regla_entera():
    print("un evento SIN firma no apaga la regla entera por un clic:")
    c = Conn(cuenta("rapido"))
    hola(c, DLL_RARA)
    accion = antitrampa.anotar(c, "llegada_imposible", "llegó en 12 s a una canción de 90", {})
    ok(accion not in ("registrar", None), f"revés: sin permiso, la regla hace lo suyo ({accion})")
    e = evs(cuenta="rapido", regla="llegada_imposible")[0]
    ok(eventos.firma_de(e) == "", "control: este evento no dice QUÉ se detectó (sin firma)")
    bien, msj, info = eventos.permitir("ana", e["evento"])
    ok(not bien and info is None, f"⛔ permitirlo así se NIEGA: {msj}")
    ok(not eventos.es_permitido("llegada_imposible"), "y la regla sigue activa para todos")
    ok(evs(cuenta="rapido", regla="llegada_imposible")[0]["estado"] == "nuevo", "y el evento sigue abierto")
    d = Conn(cuenta("rapido2"))
    hola(d, DLL_RARA)
    accion = antitrampa.anotar(d, "llegada_imposible", "llegó en 10 s a una canción de 90", {})
    ok(accion not in ("registrar", None), f"revés: al próximo la regla lo sigue frenando ({accion})")
    bien, _m, info = eventos.permitir("ana", e["evento"], regla_entera=True)
    ok(bien and info["firma"] == "", "pedido A PROPÓSITO (regla_entera=True), sí se permite la regla entera")
    ok(eventos.es_permitido("llegada_imposible", "cualquier-cosa"), "y entonces vale para todo lo de esa regla")
    bien, _m = eventos.quitar_permiso("ana", "llegada_imposible", "")
    ok(bien and not eventos.es_permitido("llegada_imposible"), "quitarle el permiso la vuelve a prender")


# ═══ 4 · los eventos de antes de la columna ═══════════════════════════════════════════════════════════════════════
def probar_viejos():
    print("los eventos de ANTES de la columna (la firma está en su evidencia):")
    x, y = Conn(cuenta("viejo1")), Conn(cuenta("viejo2"))
    hola(x, "aaaabbbbcccc")
    hola(y, "ddddeeeeffff")
    eventos.esperar()
    with almacen._lock:
        c = almacen.conectar()
        c.execute("UPDATE antitrampa_eventos SET firma = NULL WHERE cuenta IN ('viejo1', 'viejo2')")
        c.commit()
    z = Conn(cuenta("nuevo3"))
    hola(z, "aaaabbbbcccc")
    e = evs(cuenta="nuevo3", regla="dll_desconocida")[0]
    _b, _m, info = eventos.permitir("ana", e["evento"])
    ok(info["eventos"] == 2, f"el viejo con esa dll también pasa a permitido ({info['eventos']} eventos)")
    ok(evs(cuenta="viejo1", regla="dll_desconocida")[0]["estado"] == "permitido", "el viejo1 (misma dll) quedó permitido")
    ok(evs(cuenta="viejo2", regla="dll_desconocida")[0]["estado"] == "nuevo", "revés: el viejo2 (otra dll) no")
    v2 = evs(cuenta="viejo2", regla="dll_desconocida")[0]
    ok(eventos.firma_de(v2) == "ddddeeeeffff", "firma_de lee la evidencia de un evento viejo")


# ═══ 5 · quitar el permiso y el arranque ══════════════════════════════════════════════════════════════════════════
def probar_quitar():
    print("quitar el permiso (y que sobreviva a un reinicio):")
    eventos._permitidos = None                                       # como un server recién arrancado
    ok(eventos.es_permitido("dll_desconocida", DLL_RARA), "tras reiniciar, lo permitido se lee de la base")
    lista = eventos.permitidos()
    ok(any(p["regla"] == "dll_desconocida" and p["firma"] == DLL_RARA and p["por"] == "ana" for p in lista),
       "la lista de lo permitido dice qué y quién")
    bien, msj = eventos.quitar_permiso("ana", "dll_desconocida", DLL_RARA)
    ok(bien and not eventos.es_permitido("dll_desconocida", DLL_RARA), f"quitar: {msj}")
    c = Conn(cuenta("despues"))
    hola(c, DLL_RARA)
    ok(evs(cuenta="despues", regla="dll_desconocida")[0]["estado"] == "nuevo", "lo próximo vuelve a entrar como nuevo")
    ok(evs(cuenta="miyuki", regla="dll_desconocida")[-1]["estado"] == "permitido", "revés: lo ya anotado no se reabre")
    bien, _m = eventos.quitar_permiso("ana", "dll_desconocida", DLL_RARA)
    ok(not bien, "revés: quitar lo que no está permitido dice que no")
    bien, _m, _i = eventos.permitir("ana", "f" * 32)
    ok(not bien, "revés: un evento que no existe no permite nada")


def main():
    try:
        probar_migracion()
        probar_permitir()
        probar_sin_castigo()
        probar_regla_entera()
        probar_viejos()
        probar_quitar()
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
