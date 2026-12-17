#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_toolbit_abierto — ToolBit castiga al USARLO, no por tenerlo abierto (17-dic-2026).

    python pruebas/probar_toolbit_abierto.py

Eñeños: «que el castigo de toolbit sólo esté activo al usar toolbit». Cada cosa con su revés.

§1 abierto, cargado y con las funciones permitidas (teclado doble, cámara…): cobra y no queda nada pendiente
§2 usando una trampa (automático, auto listo, auto relevo, resultado falso): no cobra y queda pendiente
§3 lo demás no se ablanda: Cheat Engine + código tocado sigue siendo manipulación; un módulo de otra trampa, también castiga
§4 al arrancar se descartan los pendientes viejos por tenerlo abierto, y sólo ésos
"""
import os
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix="r2b_toolbit_")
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

from servidor import almacen, antitrampa as AT, notas              # noqa: E402

EXE = next(iter(AT.ANTITRAMPA_EXE_MD5))
FALLAS, _N = [], [8000]


def ok(cond, que):
    print(("  ok  " if cond else "  MAL ") + que)
    if not cond:
        FALLAS.append(que)


class Jugador:
    def __init__(self, nombre):
        _N[0] += 1
        self.usn, self.nombre, self.cerrado, self.n = _N[0], nombre, False, 0
        c = almacen.conectar()
        c.execute("INSERT INTO users (uid, username, pass_hash) VALUES (?, ?, 'x')", (self.usn, nombre))
        c.execute("INSERT INTO chars (uid, nickname, gender, char_id, exp, coin) VALUES (?, ?, 0, 130900, 0, 0)", (self.usn, nombre))
        c.commit()
        self.dice(f"v=1 exe={EXE} previo=0")

    def send_ff55(self, *_a, **_k):
        pass

    def dice(self, *renglones):
        for r in renglones:
            AT.al_ff59(self, "R2AT " + r)
        return self

    def cobra(self):
        self.n += 1
        return not AT.juzgar_cartel(self, 9000 + self.n, 100 + self.n, 90, 50, 700 + self.n)

    def pendientes(self):
        return [p["regla"] for p in almacen.antitrampa_pendientes(0) if p["cuenta"] == self.nombre]

    def reglas(self):
        return {e["regla"] for e in almacen.ev_listar({}, 2000) if e["cuenta"] == self.nombre}


def main():
    notas.combo_total_de = lambda cancion: 5000
    notas.nivel_de = lambda cancion, por_defecto=None: 5
    notas.duracion_minima_de = lambda cancion: None
    AT._avisar_gms = lambda _t: None

    print("§1 · tenerlo abierto no castiga")
    a = Jugador("abierto").dice("proceso=toolbit.exe", "proceso=toolbit_(1).exe", "modulo=toolbitdll.dll",
                                  "manija=toolbit.exe acceso=0x1FFFFF")
    ok(a.cobra() and not a.pendientes() and "toolbit_abierto" in a.reglas(), "ToolBit abierto, cargado y con permiso de escribir: cobra, y queda anotado")
    a.dice("codigo=0x00494E76 paginas=1 bytes=E9_85_B1_72_00_00_6A_1D", "codigo=0x00495009 paginas=1 bytes=E9_00_00_00_00_90_90_90",
           "codigo=0x004FE3A0 paginas=1 bytes=C3_90_90_90_90_8B_0D_00")
    ok(a.cobra() and not a.pendientes() and not a.reglas() & {"codigo_modificado", "manipulacion_correlacionada"},
       "★ y con el teclado doble y la cámara fija (permitidos): cobra, ya no sale como manipulación")

    print("§2 · usarlo, sí")
    for que, renglon, regla in (
            ("juego automático", "gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A", "juego_automatico"),
            ("auto listo", "gancho=sala va=0x005AEDD4 bytes=E9_27_12_78_03_90_6A_07", "sala_automatica"),
            ("auto relevo", "gancho=relevo va=0x00505340 bytes=E9_27_12_78_03_90_6A_07", "relevo_automatico"),
            ("resultado falso", "gancho=resultado va=0x00501458 bytes=E9_A3_EB_83_00_90_8A_97", "resultado_alterado")):
        j = Jugador("usa " + que).dice("proceso=toolbit.exe")
        antes = j.cobra()
        j.dice(renglon)
        ok(antes and not j.cobra() and regla in j.pendientes(), f"{que}: cobraba con ToolBit abierto y deja de cobrar al usarlo")

    print("§3 · lo demás sigue igual")
    c = Jugador("candy").dice("proceso=cheatengine-x86_64.exe", "codigo=0x00412000 paginas=1 bytes=90_90_90_90_90_90_90_90")
    ok(not c.cobra() and "manipulacion_correlacionada" in c.pendientes(), "Cheat Engine + código tocado: manipulación")
    s = Jugador("speed").dice("modulo=speedhack-i386.dll")
    ok(not s.cobra() and "modulo_prohibido" in s.pendientes(), "el acelerador de Cheat Engine cargado en el juego: castiga")
    r = Jugador("renombrado").dice("proceso=toolbit.exe firma=producto_candy")
    ok("proceso_prohibido" in r.reglas(), "otra trampa que se hace llamar toolbit.exe no se cuela (la delata la firma)")

    print("§4 · los pendientes viejos")
    v = {n: Jugador(n) for n in ("viejo1", "viejo2", "viejo3", "viejo4", "viejo5", "viejo6", "viejo7")}
    pon = lambda n, regla, det: almacen.antitrampa_dejar_pendiente(v[n].usn, regla, detalle=det, nick=n)[0]
    pon("viejo1", "proceso_prohibido", "tiene abierto toolbit_(1).exe")
    pon("viejo2", "proceso_prohibido", "tiene abierto cheatengine77.exe")
    pon("viejo3", "juego_automatico", "gancho «automatico» en 0x005080B5")
    correl = "herramienta (proceso_prohibido) y alteración del juego (codigo_modificado) en la misma sesión"
    for n, va, prog, con_firma in (("viejo4", "0x00494E76", "toolbit.exe", True), ("viejo5", "0x00412000", "toolbit.exe", True),
                                   ("viejo6", "0x00494E76", "toolbit.exe", False), ("viejo7", "0x00494E76", "cheatengine77.exe", False)):
        from servidor import antitrampa_eventos as EV
        ses = "ses" + n
        EV.registrar("proceso_prohibido", f"tiene abierto {prog}", usn=v[n].usn, cuenta=n, sesion=ses, firma=prog if con_firma else "")
        EV.registrar("codigo_modificado", f"1 página(s) del exe tocadas por fuera, la primera en {va}: E9 85", usn=v[n].usn, cuenta=n,
                     sesion=ses, firma=va if con_firma else "")
        e, _ = EV.registrar("manipulacion_correlacionada", correl, usn=v[n].usn, cuenta=n, sesion=ses)
        EV.poner_pendiente(e, pon(n, "manipulacion_correlacionada", correl))
        EV.esperar()
    with AT._cuentas_lock:
        AT._retener(AT._sesion(v["viejo1"].usn), "modulo_prohibido")
    ok(not v["viejo1"].cobra(), "antes: el que sólo lo tenía abierto no cobraba")
    n = AT.limpiar_toolbit_abierto("prueba")
    ok(n == 3 and not any(v[x].pendientes() for x in ("viejo1", "viejo4", "viejo6")),
       f"se descartan 3: «abierto toolbit» y las dos manipulaciones que eran el teclado doble, también la de antes del 28-nov ({n})")
    ok(v["viejo1"].cobra(), "y vuelve a cobrar")
    ok(all(v[x].pendientes() for x in ("viejo2", "viejo3", "viejo5", "viejo7")),
       "revés: Cheat Engine, el automático y el código que nadie reconoce siguen pendientes")
    ok(AT.limpiar_toolbit_abierto("prueba") == 0, "correrla otra vez no hace nada")

    print(f"\n{'⛔ ' + str(len(FALLAS)) + ' mal' if FALLAS else '✅ todo bien'}")
    return 1 if FALLAS else 0


if __name__ == "__main__":
    sys.exit(main())
