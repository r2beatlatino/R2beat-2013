#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_antitrampa — las reglas de `servidor/antitrampa.py` y que el cartel no pague lo retenido.

    python pruebas/probar_antitrampa.py

Sin el juego ni la red: la base, el log y el archivo de marcas van a una carpeta temporal.
★ Con sus reveses: cada regla se prueba con un reporte que la rompe Y con uno limpio que no.
"""
import json
import os
import shutil
import struct
import sys
import tempfile
import time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TMP = tempfile.mkdtemp(prefix="r2b_antitrampa_")
os.environ.update(R2_BASE=os.path.join(TMP, "datos.db"), R2_CHARS_DB=os.path.join(TMP, "chars_db.json"),
                  R2_CUENTAS=os.path.join(TMP, "cuentas.json"), R2_SESIONES=os.path.join(TMP, "sesiones.json"),
                  R2_LOG=os.path.join(TMP, "servidor.log"), R2_STATUS=os.path.join(TMP, "status.json"),
                  R2_ANTITRAMPA=os.path.join(TMP, "antitrampa.jsonl"), R2_LOG_CONSOLA="0",
                  PYTHONIOENCODING="utf-8")
sys.path.insert(0, RAIZ)

from servidor import antitrampa, notas          # noqa: E402

FALLAS = []
# ★ 25-nov: el suelo del chart (llegada_imposible) se prueba aparte, en `probar_suelo_chart`. Acá queda APAGADO: los
#   charts no están en el repo (en el CI no hay ninguno) y en una PC con charts las canciones de las pruebas de
#   siempre (77+i, 4242…) tendrían suelo y darían distinto que en el CI.
notas.duracion_minima_de = lambda cancion: None
# ★ 24-nov: el server viene en modo SILENCIOSO (sanciona en tanda). Las pruebas de siempre son del modo de antes
#   (expulsión al instante); el silencioso tiene la suya, `probar_silencioso`.
antitrampa.ANTITRAMPA_SILENCIOSO = False
EXE_BUENO = next(iter(antitrampa.ANTITRAMPA_EXE_MD5))


def ok(cond, que):
    print(("  ok  " if cond else "  MAL ") + que)
    if not cond:
        FALLAS.append(que)


def reglas(marcas):
    return sorted(r for r, _d in marcas)


class Conn:
    usn = 4242
    room_id = None
    room_mode = 0
    room_colab = False

    def __init__(self):
        self.enviados = []

    def send_ff55(self, cmd, body, name=""):
        self.enviados.append((cmd, name))


def marcas_guardadas():
    if not os.path.isfile(antitrampa.ANTITRAMPA_ARCHIVO):
        return []
    with open(antitrampa.ANTITRAMPA_ARCHIVO, encoding="utf-8") as f:
        return [json.loads(x) for x in f if x.strip()]


def probar_dll_del_repo():
    """★ 16-dic: la `exe/d3d9.dll` que reparte develop tiene que estar en ANTITRAMPA_DLL_MD5. El server la suma sola sólo si
    tiene `exe/` al lado, y el contenedor NO lo tiene: con la del #91 quedaron marcados «dll_desconocida» los que la bajaron."""
    import hashlib
    from servidor.ajustes import ANTITRAMPA_DLL_MD5
    with open(os.path.join(RAIZ, "exe", "d3d9.dll"), "rb") as f:
        datos = f.read()
    md5 = hashlib.md5(datos).hexdigest()[:12]
    ok(md5 in ANTITRAMPA_DLL_MD5, f"la exe/d3d9.dll del repo ({md5}) está anotada en ajustes.ANTITRAMPA_DLL_MD5")
    ok(hashlib.md5(datos + b"x").hexdigest()[:12] not in ANTITRAMPA_DLL_MD5, "control: la misma con un byte de más, no")


def probar_reglas():
    print("reglas puras (marcas_del_cartel):")
    m = antitrampa.marcas_del_cartel
    ok(m(7200, 500, 95, 80, 600, 121.0) == [], "carrera limpia: 120 s de juego en 121 s, combo 500/600")
    ok(reglas(m(7200, 601, 95, 80, 600, 121.0)) == ["combo_imposible"], "combo 601 sobre 600 notas")
    ok(m(7200, 600, 95, 80, 600, 121.0) == [], "revés: combo exacto al total no marca")
    ok(m(7200, 900, 95, 80, None, 121.0) == [], "sin total conocido no se juzga el combo")
    ok(reglas(m(7200, 500, 101, 80, 600, 121.0)) == ["porcentaje_imposible"], "pd 101")
    ok(reglas(m(7200, 500, 95, 200, 600, 121.0)) == ["porcentaje_imposible"], "star 200")
    ok(reglas(m(7200, 500, 95, 80, 600, 96.0)) == ["reloj_rapido"], "120 s de juego en 96 s (125 %)")
    ok(m(7200, 500, 95, 80, 600, 112.0) == [], "revés: 120 s en 112 s cae dentro de la tolerancia")
    ok(reglas(m(7200, 500, 95, 80, 600, 200.0)) == ["reloj_lento"], "120 s de juego en 200 s (60 %)")
    ok(m(7200, 500, 95, 80, 600, 200.0, relevo=True) == [], "relevo: el reloj lento no se juzga")
    ok(m(7200, 900, 95, 80, 600, 50.0, coop=True) == [], "cooperativo: ni combo ni reloj")
    ok(m(0xFFFFFFFF, 500, 95, 80, 600, 10.0) == [], "frame sin meta (relevo cerrado) no juzga el reloj")
    ok(m(7200, 500, 95, 80, 600, None) == [], "sin GO conocido no juzga el reloj")
    # ★ 24-nov · lo del laboratorio
    ok(reglas(m(7200, 500, 100, 80, 600, 121.0, milesimas=5)) == ["precision_imposible"], "100.005 % es imposible")
    ok(reglas(m(7200, 500, 95, 80, 600, 121.0, milesimas=1000)) == ["precision_imposible"], "milésimas 1000")
    ok(m(7200, 500, 100, 80, 600, 121.0, milesimas=0) == [], "revés: 100.000 exacto no marca")
    ok(m(7200, 500, 99, 80, 600, 121.0, milesimas=999) == [], "revés: 99.999 no marca")
    ok(reglas(m(7200, 500, 101, 80, 600, 121.0, milesimas=5)) == ["porcentaje_imposible"],
       "pd 101: una sola marca (porcentaje), no dos")
    normales = [7200, 7300, 7150, 7400, 7250]
    ok(reglas(m(3000, 200, 95, 80, 600, 51.0, llegadas=normales)) == ["llegada_anticipada"],
       "llegó en 50 s una canción que tarda 121 s (simular llegada)")
    ok(m(6600, 500, 95, 80, 600, 111.0, llegadas=normales) == [], "revés: 110 s sobre 121 s es una carrera rápida, no marca")
    ok(m(3000, 200, 95, 80, 600, 51.0, llegadas=normales[:4]) == [], "con menos de 5 llegadas guardadas no se juzga")
    ok(m(3000, 200, 95, 80, 600, 51.0, llegadas=normales, relevo=True) == [], "relevo: la llegada no se juzga")
    ok(m(0xFFFFFFFF, 200, 95, 80, 600, 51.0, llegadas=normales) == [], "sin meta (no llegó) no es llegada anticipada")


def probar_juzgar():
    print("juzgar_cartel (acciones, archivo, reintentos):")
    avisos = []
    antitrampa._avisar_gms = avisos.append
    notas.combo_total_de = lambda cancion: 600
    c = Conn()
    antitrampa.al_ff59(c, f"USN:{c.usn} TIME:x SERVER:y\nR2AT v=1 exe={EXE_BUENO} previo=0")
    ok(marcas_guardadas() == [] and avisos == [], "un «hola» con el exe de la receta no marca nada")
    antitrampa.marcar_salida(c, ahora=1000.0)
    ok(antitrampa.juzgar_cartel(c, 7200, 601, 95, 80, 77, ahora=1121.0) is True, "combo imposible -> retener")
    ok(len(marcas_guardadas()) == 1 and marcas_guardadas()[0]["regla"] == "combo_imposible",
       "la marca queda en el archivo")
    ok(len(avisos) == 1 and "premio retenido" in avisos[0], "los GM reciben el aviso")
    ok(antitrampa.juzgar_cartel(c, 7200, 601, 95, 80, 77, ahora=1130.0) is True and len(marcas_guardadas()) == 1,
       "el reintento del mismo FF28 no vuelve a marcar y sigue retenido")
    c2 = Conn()
    antitrampa.marcar_salida(c2, ahora=1000.0)
    ok(antitrampa.juzgar_cartel(c2, 7200, 500, 95, 80, 77, ahora=1200.0) is False, "reloj lento -> sólo avisar")
    ok(marcas_guardadas()[-1]["regla"] == "reloj_lento", "…pero queda anotado")
    c3 = Conn()
    antitrampa.marcar_salida(c3, ahora=1000.0)
    ok(antitrampa.juzgar_cartel(c3, 7200, 500, 95, 80, 77, ahora=1121.0) is False, "revés: carrera limpia")
    ok(antitrampa.juzgar_cartel(c3, 7300, 500, 95, 80, 77, ahora=5000.0) is False,
       "un FF28 sin GO nuevo no se compara con el GO viejo")


def probar_ff3d():
    print("FF3D(0) repetido:")
    antitrampa._avisar_gms = lambda texto: None
    c = Conn()
    antes = len(marcas_guardadas())
    for _ in range(antitrampa.ANTITRAMPA_FF3D0_MIN - 1):
        antitrampa.al_ff3d(c, b"\x00")
    antitrampa.al_ff3d(c, b"\x01")
    ok(len(marcas_guardadas()) == antes, "revés: un cambio de canal (00 y 01) no marca")
    for _ in range(5):
        antitrampa.al_ff3d(c, b"\x00")
    nuevas = marcas_guardadas()[antes:]
    ok(len(nuevas) == 1 and nuevas[0]["regla"] == "animaciones_tocadas", "una sola marca por sesión")


def probar_cliente():
    print("lo que informa la dll (FF59 «R2AT …»):")
    avisos = []
    antitrampa._avisar_gms = avisos.append
    notas.combo_total_de = lambda cancion: 600

    class Otro(Conn):
        usn = 5151

    c = Otro()

    def nuevas(desde):
        return [m["regla"] for m in marcas_guardadas()[desde:]]

    ok(antitrampa.al_ff59(c, "USN:5151\nc2DImage::LoadImage - rnr_bg/x.tga") is False,
       "revés: un FF59 normal no es del antitrampa")
    n0 = len(marcas_guardadas())
    ok(antitrampa.juzgar_cartel(c, 60, 10, 90, 50, 77) is False, "★ sin «hola», dentro de la gracia, la carrera se paga…")
    ok(nuevas(n0) == [], "…y todavía no se anota (se espera el latido)")
    with antitrampa._cuentas_lock:
        antitrampa._sesion(5151)["desde"] -= antitrampa.ANTITRAMPA_SIN_DLL_GRACIA_S + 1
    c.at_ultimo = None
    ok(antitrampa.juzgar_cartel(c, 120, 11, 90, 50, 77) is True, "★ pasada la gracia sin «hola» ni latido: NO cobra")
    c.at_ultimo = None
    antitrampa.juzgar_cartel(c, 130, 12, 90, 50, 77)
    ok(nuevas(n0) == ["sin_antitrampa"], "…y se anota UNA vez")
    n0 = len(marcas_guardadas())
    antitrampa.al_ff59(c, "USN:5151\nR2AT v=1 exe=0123456789abcdef0123456789abcdef previo=2 previo_va=0x00501000")
    ok(nuevas(n0) == ["exe_desconocido", "codigo_previo"], "«hola» con otro exe y el exe ya tocado")
    n0, a0 = len(marcas_guardadas()), len(avisos)
    antitrampa.al_ff59(c, "USN:5151\nR2AT codigo=0x00505600 paginas=1 bytes=E9_11_22_33_44_00_00_00")
    ok(nuevas(n0) == ["codigo_modificado"] and "E9 11 22 33 44" in avisos[a0], "código tocado: el GM ve los bytes")
    ok(antitrampa.juzgar_cartel(c, 180, 12, 90, 50, 77) is False, "«codigo_modificado» sólo avisa: se paga")
    antitrampa.al_ff59(c, "USN:5151\nR2AT modulo=speedhack-i386.dll")
    ok(marcas_guardadas()[-1]["regla"] == "modulo_prohibido", "un módulo de trampas queda anotado")
    ok(antitrampa.juzgar_cartel(c, 240, 13, 90, 50, 77) is True, "…y retiene la carrera siguiente aunque esté limpia")
    ok(antitrampa.juzgar_cartel(Conn(), 240, 13, 90, 50, 77) is False, "revés: a otra cuenta no la toca")
    antitrampa.al_ff59(c, f"USN:5151\nR2AT v=1 exe={EXE_BUENO} previo=0")
    ok(antitrampa.juzgar_cartel(c, 300, 14, 90, 50, 77) is False,
       "★ 19-nov sin bloqueo por tiempo: reabrir el juego limpio vuelve a cobrar")
    antitrampa._BLOQUEADOS[5151] = time.monotonic() + 600                  # con ANTITRAMPA_BLOQUEO_S puesto, como antes
    ok(antitrampa.juzgar_cartel(c, 360, 15, 90, 50, 77) is True, "con bloqueo por tiempo, aunque reabra, no cobra")
    antitrampa._BLOQUEADOS[5151] = 0
    ok(antitrampa.juzgar_cartel(c, 420, 16, 90, 50, 77) is False, "pasado el bloqueo, y con el juego limpio, cobra")


class Socket:
    def __init__(self):
        self.cerrado = False

    def shutdown(self, como):
        self.cerrado = True


def jugador(usn):
    c = Conn()
    c.usn = usn
    c.conn = Socket()
    antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0")
    return c


def correr_carreras(c, n, cancion=lambda i: 77 + i, combo=lambda i: 300 + i, pd=lambda i: 90,
                    reaccion=lambda i: 3.0 + (i * 7919 % 13), antes=lambda i: None, t0=10_000.0):
    """n carreras con su «listo» antes de cada una (salvo la primera). Devuelve lo que dijo juzgar_cartel."""
    t, retenidas = t0, []
    for i in range(n):
        antes(i)
        if i:
            t += reaccion(i)
            antitrampa.al_listo(c, ahora=t)
        t += 120
        retenidas.append(antitrampa.juzgar_cartel(c, 7000 + i, combo(i), pd(i), 50, cancion(i), ahora=t))
    return retenidas


def reglas_de(usn):
    return [m["regla"] for m in marcas_guardadas() if m["usn"] == usn]


def probar_farmeo():
    print("señales de farmeo:")
    avisos, cerrados = [], []
    antitrampa._avisar_gms = avisos.append
    notas.combo_total_de = lambda cancion: 2000
    niveles = {}
    notas.nivel_de = lambda cancion, por_defecto=None: niveles.get(cancion, por_defecto)

    c = jugador(6001)
    correr_carreras(c, 12, reaccion=lambda i: 2.0 + (0.05 if i % 2 else -0.05))
    ok("listo_automatico" in reglas_de(6001), "«listo» siempre a los 2,0 s ± 0,05 = listo automático")
    c = jugador(6002)
    correr_carreras(c, 12)
    ok("listo_automatico" not in reglas_de(6002), "revés: una persona tarda distinto cada vez")

    c = jugador(6003)
    correr_carreras(c, antitrampa.ANTITRAMPA_SIN_HABLAR)
    ok("carreras_sin_hablar" in reglas_de(6003), f"{antitrampa.ANTITRAMPA_SIN_HABLAR} carreras sin chat")
    c = jugador(6004)
    correr_carreras(c, antitrampa.ANTITRAMPA_SIN_HABLAR, antes=lambda i: i % 10 == 5 and antitrampa.al_hablar(c))
    ok("carreras_sin_hablar" not in reglas_de(6004), "revés: escribe en el chat de vez en cuando")

    c = jugador(6005)
    correr_carreras(c, antitrampa.ANTITRAMPA_MISMA_CANCION, cancion=lambda i: 500)
    ok("misma_cancion" in reglas_de(6005), "la misma canción muchas veces seguidas")

    c = jugador(6006)
    correr_carreras(c, 8, antes=lambda i: antitrampa.al_campana(c))
    ok("campanas_automaticas" in reglas_de(6006), "campana en cada ronda")
    c = jugador(6007)
    correr_carreras(c, 8, antes=lambda i: i % 3 == 0 and antitrampa.al_campana(c))
    ok("campanas_automaticas" not in reglas_de(6007), "revés: campana de vez en cuando")

    c = jugador(6008)
    correr_carreras(c, 5, combo=lambda i: 450)
    ok("combo_repetido" in reglas_de(6008), "combo 450 exacto en canciones distintas (fallar al llegar a N)")
    c = jugador(6009)
    correr_carreras(c, 5, combo=lambda i: 450, cancion=lambda i: 900)
    ok("combo_repetido" not in reglas_de(6009), "revés: el mismo combo repitiendo LA MISMA canción es normal")

    niveles.update({1000 + i: 2 + i for i in range(12)})
    c = jugador(6010)
    correr_carreras(c, 10, cancion=lambda i: 1000 + i, pd=lambda i: 97)
    ok("precision_constante" in reglas_de(6010), "97 % igual del nivel 2 al 11 = automático calibrado")
    c = jugador(6011)
    correr_carreras(c, 10, cancion=lambda i: 1000 + i, pd=lambda i: 99 - 2 * i)
    ok("precision_constante" not in reglas_de(6011), "revés: una persona baja en las difíciles")

    for i in range(antitrampa.ANTITRAMPA_EXPULSIONES):
        antitrampa.al_expulsar_espectador(c, ahora=50_000.0 + i)
    ok("expulsa_espectadores" in reglas_de(6011), "espectadores echados en serie (sólo se registra)")

    c = jugador(6014)
    antitrampa.al_ff59(c, "R2AT teclas=300 inyectadas=280")
    antitrampa.al_ff59(c, "R2AT hilo=0x00D90000")
    ok(reglas_de(6014)[-2:] == ["teclas_inyectadas", "hilo_ajeno"] and not antitrampa.fue_expulsado(c),
       "teclas inyectadas y un hilo ajeno avisan, sin expulsar")

    print("farmeo (dos señales) = penalización por partidas, sin echarlo; la trampa = expulsión:")
    from servidor import salas

    class TimerYa:
        def __init__(self, s, f, args):
            self.f, self.args, self.daemon = f, args, True

        def start(self):
            cerrados.append(self.args[1])
            self.f(*self.args)

    antitrampa.threading.Timer = TimerYa
    c = jugador(6012)
    otro = jugador(6099)
    salas.CONEXIONES.update({6012: c, 6099: otro})
    try:
        retenidas = correr_carreras(c, 15, cancion=lambda i: 500, reaccion=lambda i: 2.0)
        # ★ 17-dic: el farmeo ya no echa a nadie (probar_penalizacion_farmeo.py); la expulsión se prueba con una trampa
        sin_echar = not (getattr(c.conn, "cerrado", False) or getattr(c, "cerrado", False) or antitrampa.fue_expulsado(c))
        avisado = any("PENALIZADO por farmear" in n for _cmd, n in c.enviados)
        antitrampa.anotar(c, "juego_automatico", "gancho del juego automático", {})
    finally:
        salas.CONEXIONES.pop(6012, None)
        salas.CONEXIONES.pop(6099, None)
    r = reglas_de(6012)
    ok("farmeo" in r and r.index("farmeo") > r.index("listo_automatico"), "listo automático + otra señal = farmeo")
    ok(any(retenidas) and retenidas[-1] is True, "la carrera del farmeo no cobra")
    ok(sin_echar and avisado, "el farmeo no lo echa: lo penaliza y se lo dice")
    ok("juego_automatico" in r, "y después, el juego automático (una trampa de verdad):")
    ok(c.conn.cerrado and c.cerrado, "se le cierra la conexión")
    ok(any("detectado por usar trampas" in n for _cmd, n in otro.enviados), "los demás ven el anuncio público")
    ok(any("expulsado" in n for _cmd, n in c.enviados), "él ve por qué lo expulsaron")
    ok(antitrampa.fue_expulsado(c), "y queda anotado como expulsado")
    ok(not antitrampa.fue_expulsado(jugador(6013)), "revés: otra cuenta no queda expulsada")
    ok(antitrampa.juzgar_cartel(c, 99_999, 10, 90, 50, 77) is True, "si vuelve a reportar estando bloqueado, no cobra")

    c = jugador(6015)
    correr_carreras(c, 9, reaccion=lambda i: 2.0)
    antitrampa.al_ff59(c, "R2AT teclas=500 inyectadas=480")
    ok(reglas_de(6015)[-1] == "farmeo" and not antitrampa.fue_expulsado(c),
       "listo automático + teclas inyectadas = farmeo (penalizado, sin expulsión)")
    # ★ 26-nov: tener Cheat Engine ABIERTO no prueba que se use: sólo avisa. Lo que va a la escalera es la
    #   CORRELACIÓN: la herramienta y una alteración del juego en la misma sesión.
    c = jugador(6016)
    antitrampa.al_ff59(c, "R2AT proceso=cheatengine-i386.exe")
    ok(reglas_de(6016)[-1] == "proceso_prohibido" and not antitrampa.fue_expulsado(c),
       "Cheat Engine abierto, solo, avisa pero NO expulsa")
    antitrampa.al_ff59(c, "R2AT codigo=0x00412000 paginas=1 bytes=90_90_90_90_90_90_90_90")
    ok(reglas_de(6016)[-1] == "manipulacion_correlacionada" and antitrampa.fue_expulsado(c),
       "Cheat Engine + código del juego tocado en la misma sesión = manipulación correlacionada y expulsión")

    print("el gancho del juego automático (Ñ2Hock, R2Beat.exe+0x1080B5):")
    c = jugador(6017)
    antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
    ok(reglas_de(6017)[-1] == "juego_automatico" and antitrampa.fue_expulsado(c), "«gancho=automatico» = expulsión")
    c = jugador(6018)
    antitrampa.al_ff59(c, "R2AT codigo=0x005080B5 paginas=4 bytes=E9_46_81_B2_31_90_90_6A")
    ok(reglas_de(6018)[-1] == "juego_automatico" and antitrampa.fue_expulsado(c),
       "una dll vieja que lo manda como «codigo=0x005080B5» también expulsa")
    c = jugador(6019)
    antitrampa.al_ff59(c, "R2AT codigo=0x00494E76 paginas=17 bytes=E9_85_B1_BC_03_00_6A_1D")
    ok(reglas_de(6019)[-1] == "n2hock_permitido" and not antitrampa.fue_expulsado(c),
       "revés: los otros parches de Ñ2Hock (far, teclado…) sólo se anotan")
    c = jugador(6023)
    antitrampa.al_ff59(c, "R2AT modulo=toolbitpracticeengine_0123456789ab.dll")
    ok(reglas_de(6023)[-1] == "modulo_permitido" and not antitrampa.fue_expulsado(c),
       "revés: el motor de práctica de Ñ2Hock (ToolBitPracticeEngine) no expulsa")
    antitrampa.al_ff59(c, "R2AT modulo=toolbitdll.dll")
    ok(reglas_de(6023)[-1] == "toolbit_abierto" and not antitrampa.fue_expulsado(c),
       "★ 17-dic: ToolBit cargado, sin usar sus trampas, tampoco (probar_toolbit_abierto.py)")
    antitrampa.al_ff59(c, "R2AT modulo=speedhack-i386.dll")
    ok(reglas_de(6023)[-1] == "modulo_prohibido", "…pero el acelerador de Cheat Engine sí")
    c = jugador(6020)
    antitrampa.al_ff59(c, "R2AT gancho=sala va=0x005AEDD4 bytes=E9_27_12_78_03_90_6A_07")
    ok(reglas_de(6020)[-1] == "sala_automatica" and antitrampa.fue_expulsado(c),
       "Auto Listo / Anfitrión al azar / Misma canción («gancho=sala») = expulsión")
    c = jugador(6021)
    antitrampa.al_ff59(c, "R2AT codigo=0x005AEDD4 paginas=1 bytes=E9_27_12_6F_03_90_6A_07")
    ok(reglas_de(6021)[-1] == "sala_automatica" and antitrampa.fue_expulsado(c),
       "la dll vieja lo manda como «codigo=0x005AEDD4» (medido 19-nov) y también expulsa")
    c = jugador(6022)
    antitrampa.al_ff59(c, "R2AT gancho=relevo va=0x00505340 bytes=E9_00_00_00_00_90_90_90")
    ok(reglas_de(6022)[-1] == "relevo_automatico" and antitrampa.fue_expulsado(c), "pisar el gancho del relevo = expulsión")

    print("la escalera (por cuenta): 1.ª fuera · 2.ª advertencia · 3.ª baneo permanente:")
    from servidor import almacen, basedatos
    usn, motivo = basedatos.cuenta_crear("tramposo", "A" * 64)
    ok(usn is not None, f"creo la cuenta de prueba ({motivo or 'ok'})")
    ok(not antitrampa.esta_bloqueado(jugador(usn)), "revés: sin faltas, nada")
    textos = []
    for vez in range(1, 4):
        c = jugador(usn)
        salas.CONEXIONES[usn] = c
        try:
            antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
        finally:
            salas.CONEXIONES.pop(usn, None)
        textos.append(" ".join(n for _cmd, n in c.enviados))
        ok(c.conn.cerrado, f"{vez}.ª: lo saca del juego")
        ok(not antitrampa.esta_bloqueado(c), f"{vez}.ª: sin bloqueo de 10 min")
        ph = almacen.conectar().execute("SELECT pass_hash FROM users WHERE username='tramposo'").fetchone()["pass_hash"]
        ok(ph.startswith("BANNED:") == (vez == 3), f"{vez}.ª: {'BANEADA' if vez == 3 else 'la cuenta sigue activa'}")
    ok("expulsado" in textos[0] and "ADVERTENCIA" not in textos[0] and "BANEADA" not in textos[0],
       "1.ª: sólo «fuiste expulsado»")
    ok("ADVERTENCIA" in textos[1] and "baneada para siempre" in textos[1], "2.ª: con la advertencia")
    ok("BANEADA PERMANENTEMENTE" in textos[2], "3.ª: le dice que quedó baneada")
    ok(almacen.conectar().execute("SELECT faltas FROM antitrampa_faltas WHERE username='tramposo'").fetchone()[0] == 3,
       "las faltas quedan en la base (sobreviven a reiniciar el server)")
    ok(almacen.conectar().execute("SELECT COUNT(*) FROM antitrampa_faltas WHERE username<>'tramposo'").fetchone()[0]
       == 0, "revés: los jugadores sin cuenta en la base no suman faltas a nadie")
    usn2, _m = basedatos.cuenta_crear("doble", "B" * 64)
    c = jugador(usn2)
    antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_C0_00_90_90_6A")
    antitrampa.al_ff59(c, "R2AT gancho=sala va=0x005AEDD4 bytes=E9_27_12_B4_00_90_6A_07")
    ok(almacen.conectar().execute("SELECT faltas FROM antitrampa_faltas WHERE username='doble'").fetchone()[0] == 1,
       "dos funciones prendidas en la MISMA sesión (medido 19-nov) = UNA sola falta")
    c = jugador(usn2)                                                       # reabre el juego: otra sesión
    antitrampa.al_ff59(c, "R2AT gancho=sala va=0x005AEDD4 bytes=E9_27_12_B4_00_90_6A_07")
    ok(almacen.conectar().execute("SELECT faltas FROM antitrampa_faltas WHERE username='doble'").fetchone()[0] == 2,
       "al reabrir el juego y volver a hacerlo, sí suma la segunda")


def probar_cartel():
    print("el cartel (h_21_ff28) no paga lo retenido:")
    from servidor import lobby_carrera
    pagos = []
    lobby_carrera.db_add_exp = lambda usn, n: pagos.append(("exp", usn, n)) or 0
    lobby_carrera.db_add_rcoin = lambda usn, n: pagos.append(("rcoin", usn, n)) or 0
    antitrampa._avisar_gms = lambda texto: None
    notas.combo_total_de = lambda cancion: 600

    # ★ 16-dic: lo que DICE la fila de cada uno (el cliente suma en pantalla `coin + basecoin + bonos`)
    filas, armar = [], lobby_carrera.build_ff28_fila

    def espia(frame, combo, pd, star, coin, exp, *a, **k):
        filas.append({"coin": coin, "exp": exp, "basecoin": k.get("basecoin"), "bonus": list(k.get("bonus") or ())})
        return armar(frame, combo, pd, star, coin, exp, *a, **k)
    lobby_carrera.build_ff28_fila = espia

    def correr(combo, frame):
        c = Conn()
        c.room_song = 77
        antitrampa.marcar_salida(c)
        pagos.clear()
        lobby_carrera.h_21_ff28(c, 0x28, struct.pack("<IHBBHH", frame, combo, 95, 80, 10, 0) + b"0" * 32)
        return c

    c = correr(combo=601, frame=60)
    ok(pagos == [], "combo imposible: ni exp ni Rcoin")
    ok(any(cmd == 0x28 for cmd, _n in c.enviados), "…y el cartel igual sale (el cliente no queda colgado)")
    ok(filas and filas[-1] == {"coin": 0, "exp": 0, "basecoin": 0, "bonus": []},
       "…y su fila va en 0: ni el Rcoin base ni bonos (si no, al llegar el saldo dice «Ha recibido -400 Rcoin»)")
    correr(combo=500, frame=60)
    ok(any(k == "exp" for k, _u, _n in pagos) and any(k == "rcoin" for k, _u, _n in pagos),
       "revés: un reporte limpio cobra")
    ok(filas[-1]["basecoin"] is None and filas[-1]["exp"] > 0, "revés: la fila del que cobra lleva su EXP y el Rcoin base")

    def ff59(texto):
        cuerpo = f"USN:{Conn.usn} TIME:x SERVER:y\n{texto}".encode("cp1252")
        lobby_carrera.h_24_ff59(Conn(), 0x59, struct.pack("<H", len(cuerpo)) + cuerpo)

    ff59("R2AT modulo=r2mods.dll")
    correr(combo=500, frame=61)
    ok(pagos == [], "con R2Mods informado por el FF59, la carrera limpia tampoco cobra")
    ff59(f"R2AT v=1 exe={EXE_BUENO} previo=0")
    antitrampa._BLOQUEADOS[Conn.usn] = 0
    correr(combo=500, frame=62)
    ok(any(k == "exp" for k, _u, _n in pagos), "revés: pasado el bloqueo y con el juego limpio, vuelve a cobrar")


def probar_catalogo():
    print("el catálogo del panel (servidor/antitrampa_catalogo.json) sigue al código:")
    with open(os.path.join(RAIZ, "servidor", "antitrampa_catalogo.json"), encoding="utf-8") as f:
        cat = json.load(f)
    ids = {r["id"]: r for r in cat["reglas"]}
    ok(set(ids) == set(antitrampa.ANTITRAMPA_REGLAS),
       f"las mismas reglas (sobran {sorted(set(ids) - set(antitrampa.ANTITRAMPA_REGLAS))}, "
       f"faltan {sorted(set(antitrampa.ANTITRAMPA_REGLAS) - set(ids))})")
    ok(all(ids[r]["accion"] == a for r, a in antitrampa.ANTITRAMPA_REGLAS.items() if r in ids),
       "con la misma acción por defecto")
    ok({int(g["va"], 16): g["id"] for g in cat["ganchos"]} == antitrampa.ANTITRAMPA_GANCHOS, "y los mismos ganchos")
    ok(len(cat["escalera"]) == antitrampa.ANTITRAMPA_BANEO_EN, "y la escalera llega al baneo")


def probar_coordinador():
    print("con pases y Coordinador (el server avisa; el Coordinador cuenta y banea):")
    import urllib.error
    from servidor import almacen, basedatos, pase, salas

    class TimerYa:
        def __init__(self, s, f, args):
            self.f, self.args, self.daemon = f, args, True

        def start(self):
            self.f(*self.args)

    class FakeResp:
        def __init__(self, status, data):
            self.status = status
            self._raw = json.dumps(data, ensure_ascii=False).encode("utf-8")

        def read(self):
            return self._raw

        def __enter__(self):
            return self

        def __exit__(self, *a):
            return False

    antitrampa._avisar_gms = lambda texto: None
    antitrampa.threading.Timer = TimerYa
    urlopen_orig = pase.urllib.request.urlopen
    claves_env = ("R2_LOGIN", "R2_CUENTAS_URL", "R2_CUENTAS_FICHA_INTERNA", "R2_PASE_JUEGO")
    env_prev = {k: os.environ.get(k) for k in claves_env}
    pedidos = []
    modo_http = {"caido": False, "faltas": {}}

    def fake_urlopen(req, timeout=None):
        cuerpo = json.loads((req.data or b"{}").decode("utf-8"))
        cabs = {k.lower(): v for k, v in req.header_items()}
        pedidos.append({"url": req.full_url, "metodo": req.get_method(), "cabs": cabs,
                        "cuerpo": cuerpo, "timeout": timeout})
        if modo_http["caido"]:
            raise urllib.error.URLError("coordinador caído")
        clave = (cuerpo["enenos_id"], cuerpo["juego"])
        n = modo_http["faltas"].get(clave, 0) + 1
        modo_http["faltas"][clave] = n
        esc = "baneo" if n >= 3 else ("advertencia" if n == 2 else "expulsado")
        return FakeResp(200, {"ok": True, "faltas": n, "escalon": esc, "baneada": n >= 3})

    try:
        pase.urllib.request.urlopen = fake_urlopen
        # Creamos una cuenta vieja sin enenos_id antes de activar R2_LOGIN=pase
        os.environ.pop("R2_LOGIN", None)
        usn_vieja, _ = basedatos.cuenta_crear("vieja_sin_eid", "C" * 64)
        usn_sin_pase, _ = basedatos.cuenta_crear("uid_10001368", "D" * 64)

        os.environ.update(
            R2_LOGIN="pase",
            R2_CUENTAS_URL="http://coordinador.prueba",
            R2_CUENTAS_FICHA_INTERNA="ficha-prueba-at",
            R2_PASE_JUEGO="r2beat2013-prueba",
        )
        usn_pase, nombre_pase = almacen.asegurar_cuenta_uid(10001366)
        basedatos.db_save_uno(usn_pase, {"char_id": 130900, "nick": "PaseNick", "gender": 0, "parts": []})
        ok(usn_pase is not None and nombre_pase == "uid_10001366", "creo cuenta de pase (uid_10001366)")

        textos, anuncios_pub = [], []
        for vez in range(1, 4):
            c = jugador(usn_pase)
            otro = jugador(6199)
            salas.CONEXIONES.update({usn_pase: c, 6199: otro})
            try:
                antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
            finally:
                salas.CONEXIONES.pop(usn_pase, None)
                salas.CONEXIONES.pop(6199, None)
            textos.append(" ".join(n for _cmd, n in c.enviados))
            anuncios_pub.append(" ".join(n for _cmd, n in otro.enviados))
            ok(c.conn.cerrado, f"con pase ({vez}.ª): sigue echando de la partida")
            ph = almacen.conectar().execute("SELECT pass_hash FROM users WHERE username=?",
                                            (nombre_pase,)).fetchone()["pass_hash"]
            ok(not str(ph or "").startswith("BANNED:"),
               f"con pase ({vez}.ª): NO escribe BANNED: en users.pass_hash local")
            f_loc = almacen.conectar().execute("SELECT faltas FROM antitrampa_faltas WHERE username=?",
                                               (nombre_pase,)).fetchone()
            ok(f_loc is None, f"con pase ({vez}.ª): NO suma en antitrampa_faltas local")

        ok(len(pedidos) == 3 and all(p["metodo"] == "POST" and p["url"].endswith("/interno/antitrampa")
                                     and p["cabs"].get("x-r2") == "1"
                                     and p["cabs"].get("x-ficha-interna") == "ficha-prueba-at"
                                     and p["timeout"] == 3.0
                                     and p["cuerpo"]["enenos_id"] == 10001366
                                     and p["cuerpo"]["juego"] == "r2beat2013-prueba"
                                     and p["cuerpo"]["regla"] == "juego_automatico"
                                     and p["cuerpo"]["nick"] == "PaseNick"
                                     and p["cuerpo"]["detalle"]
                                     for p in pedidos),
           "mandó 3 POST internos con ficha, timeout 3 s, enenos_id, juego, regla, detalle y nick")
        ok("expulsado" in textos[0] and "ADVERTENCIA" not in textos[0] and "BANEADA" not in textos[0],
           "con pase (1.ª): aviso de expulsión")
        ok("ADVERTENCIA" in textos[1] and "baneada para siempre" in textos[1],
           "con pase (2.ª): aviso de advertencia")
        ok("BANEADA PERMANENTEMENTE" in textos[2] and "baneado permanentemente" in anuncios_pub[2],
           "con pase (3.ª): respuesta «baneada» del Coordinador arma el aviso y anuncio de baneo")

        # Coordinador caído: sólo expulsar, nunca banear localmente ni sumar en base local
        modo_http["caido"] = True
        usn_caido, nombre_caido = almacen.asegurar_cuenta_uid(10001367)
        textos_c = []
        for vez in range(1, 4):
            c = jugador(usn_caido)
            salas.CONEXIONES[usn_caido] = c
            try:
                antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
            finally:
                salas.CONEXIONES.pop(usn_caido, None)
            textos_c.append(" ".join(n for _cmd, n in c.enviados))
            ph = almacen.conectar().execute("SELECT pass_hash FROM users WHERE username=?",
                                            (nombre_caido,)).fetchone()["pass_hash"]
            ok(c.conn.cerrado and not str(ph or "").startswith("BANNED:"),
               f"Coordinador caído ({vez}.ª): expulsa pero NUNCA escribe BANNED: localmente")
        ok(all("expulsado" in t and "ADVERTENCIA" not in t and "BANEADA" not in t for t in textos_c),
           "Coordinador caído: trata cada falta como 1.ª (sólo expulsar)")
        ok(almacen.conectar().execute("SELECT 1 FROM antitrampa_faltas WHERE username=?",
                                      (nombre_caido,)).fetchone() is None,
           "Coordinador caído: tampoco suma en antitrampa_faltas local")

        # Revés 1: cuenta vieja sin uid_ ni enenos_id en modo pase -> mantiene baneo local
        modo_http["caido"] = False
        n_ped_antes = len(pedidos)
        for _ in range(3):
            c = jugador(usn_vieja)
            antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
        ph_v = almacen.conectar().execute("SELECT pass_hash FROM users WHERE username='vieja_sin_eid'").fetchone()["pass_hash"]
        ok(len(pedidos) == n_ped_antes and ph_v.startswith("BANNED:"),
           "revés: cuenta vieja sin uid_/enenos_id sigue con el baneo local (sin avisar al Coordinador)")

        # Revés 2: sin pases (R2_LOGIN vacío) -> baneo local de siempre (BANNED:), sin HTTP
        os.environ["R2_LOGIN"] = ""
        n_ped_antes = len(pedidos)
        for _ in range(3):
            c = jugador(usn_sin_pase)
            antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
        ph_l = almacen.conectar().execute("SELECT pass_hash FROM users WHERE username='uid_10001368'").fetchone()["pass_hash"]
        f_l = almacen.conectar().execute("SELECT faltas FROM antitrampa_faltas WHERE username='uid_10001368'").fetchone()
        ok(len(pedidos) == n_ped_antes and ph_l.startswith("BANNED:") and f_l and int(f_l["faltas"]) == 3,
           "revés: sin pases (R2_LOGIN vacío) mantiene el baneo local (BANNED:) y no manda HTTP")
    finally:
        pase.urllib.request.urlopen = urlopen_orig
        for k, v in env_prev.items():
            if v is None:
                os.environ.pop(k, None)
            else:
                os.environ[k] = v


def probar_silencioso():
    print("el modo SILENCIOSO (24-nov): detecta, retiene en silencio y sanciona en tanda:")
    from servidor import almacen, basedatos, salas

    def pendientes(cuenta):
        return almacen.conectar().execute("SELECT COUNT(*) FROM antitrampa_pendientes WHERE cuenta=? "
                                          "AND estado='pendiente'", (cuenta,)).fetchone()[0]

    def faltas(cuenta):
        f = almacen.conectar().execute("SELECT faltas FROM antitrampa_faltas WHERE username=?", (cuenta,)).fetchone()
        return f[0] if f else 0

    antitrampa.ANTITRAMPA_SILENCIOSO = True
    try:
        usn, _m = basedatos.cuenta_crear("callado", "C" * 64)
        c, otro = jugador(usn), jugador(6299)
        salas.CONEXIONES.update({usn: c, 6299: otro})
        try:
            antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
            ok(reglas_de(usn)[-1] == "juego_automatico", "la detección queda anotada")
            ok(not c.conn.cerrado and not getattr(c, "cerrado", False), "no se le cierra la conexión")
            ok(not c.enviados, "él no recibe ningún aviso")
            ok(not otro.enviados, "los demás no ven ningún anuncio")
            ok(antitrampa.juzgar_cartel(c, 7200, 300, 90, 50, 77) is True, "pero sus carreras ya no cobran")
            ok(faltas("callado") == 0 and pendientes("callado") == 1, "no suma falta: queda UNA detección pendiente")
            antitrampa.al_ff59(c, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
            ok(pendientes("callado") == 1, "la misma regla otra vez en la sesión no se repite")
            antitrampa.al_ff59(c, "R2AT gancho=sala va=0x005AEDD4 bytes=E9_27_12_B4_00_90_6A_07")
            ok(pendientes("callado") == 2, "otra regla en la misma sesión sí se anota (más evidencia)")
            r = " ".join(antitrampa.resumen_pendientes())
            ok("callado" in r and "juego_automatico" in r and "espera" in r, "`.sanciones` la lista, esperando la demora")
            antitrampa.sancionar_tanda("prueba")
            ok(pendientes("callado") == 2 and faltas("callado") == 0 and not c.conn.cerrado,
               "revés: la tanda no sanciona lo de hace un rato")
            almacen.conectar().execute("UPDATE antitrampa_pendientes SET cuando=datetime('now','localtime','-13 hours')")
            almacen.conectar().commit()
            lineas = antitrampa.sancionar_tanda("prueba")
            ok(any("callado" in x or str(usn) in x for x in lineas), "con la demora cumplida entra en la tanda")
            ok(faltas("callado") == 1, "dos detecciones en una tanda = UNA falta de la escalera")
            ok(pendientes("callado") == 0, "y quedan como sancionadas")
            ok(c.conn.cerrado, "si está conectado, ahí sí se lo saca")
            ok(any("expulsado" in n for _cmd, n in c.enviados), "y ahí sí se le dice")
            ok(any("detectado por usar trampas" in n for _cmd, n in otro.enviados), "y sale el anuncio público")
        finally:
            salas.CONEXIONES.pop(usn, None)
            salas.CONEXIONES.pop(6299, None)
        usn2, _m = basedatos.cuenta_crear("inocente", "D" * 64)
        j2 = jugador(usn2)
        antitrampa.al_ff59(j2, "R2AT proceso=cheatengine-i386.exe")
        ok(pendientes("inocente") == 0, "Cheat Engine abierto, solo, NO deja nada para la tanda")
        antitrampa.al_ff59(j2, "R2AT memoria=0x1A2B0000 regiones=1")
        ok(pendientes("inocente") == 0, "★ 28-nov: la memoria ajena (la tiene cualquier juego limpio) NO correlaciona")
        antitrampa.al_ff59(j2, "R2AT codigo=0x00412000 paginas=1 bytes=90_90_90_90_90_90_90_90")
        ok(pendientes("inocente") == 1, "con el código del juego tocado en la misma sesión, sí: detección pendiente")
        ok("descartada" in " ".join(antitrampa.perdonar_pendientes(str(usn2), "prueba")), "`.sanciones perdonar` la descarta")
        antitrampa.sancionar_tanda("prueba", ya=True)
        ok(pendientes("inocente") == 0 and faltas("inocente") == 0, "revés: lo perdonado no se sanciona")
        lineas = antitrampa.sancionar_tanda("prueba", ya=True)
        ok("no hay detecciones" in lineas[0], "sin pendientes, la tanda no hace nada")
        probar_limpio_con_launcher(pendientes)
    finally:
        antitrampa.ANTITRAMPA_SILENCIOSO = False


def probar_limpio_con_launcher(pendientes):
    print("★ 28-nov · el jugador LIMPIO (launcher, Discord, memoria ajena) cobra:")
    from servidor import almacen, basedatos
    usn, _m = basedatos.cuenta_crear("limpito", "E" * 64)
    j = jugador(usn)
    antitrampa.al_ff59(j, f"R2AT v=1 exe={EXE_BUENO} previo=0")
    for linea in ("R2AT manija=n2launcher.exe acceso=0x1FFFFF", "R2AT manija=discord.exe acceso=0x1FFFFF",
                  "R2AT manija=steam.exe acceso=0x1FFFFF", "R2AT memoria=0x12E70000 regiones=5"):
        antitrampa.al_ff59(j, linea)
    r = reglas_de(usn)
    ok("manija_conocida" in r and "manija_escritura" not in r, "el launcher y las superposiciones son manija_conocida")
    ok("manipulacion_correlacionada" not in r, "launcher + memoria ajena NO es manipulación correlacionada")
    ok(pendientes("limpito") == 0, "no queda nada pendiente para la tanda")
    j.at_ultimo = None
    ok(antitrampa.juzgar_cartel(j, 7200, 300, 90, 50, 78) is False, "y su carrera cobra exp y Rcoin")
    ok(antitrampa.manija_conocida("N2Launcher.exe") and not antitrampa.manija_conocida("candy0503.exe")
       and not antitrampa.manija_conocida("cheatengine-x86_64.exe") and not antitrampa.manija_conocida("?"),
       "revés: Candy y Cheat Engine no son conocidos")
    ok(all(antitrampa.manija_conocida(n) for n in ("Ñ2Hock.exe", "ñ2hock.exe", "?2hock.exe", "�2hock.exe")),
       "★ Ñ2Hock.exe (todo lo de Ñ2Hock está permitido) es conocido, llegue como llegue la Ñ")
    usn5, _m = basedatos.cuenta_crear("conmodulo", "N" * 64)
    m5 = jugador(usn5)
    antitrampa.al_ff59(m5, "R2AT modulo=n2hock_overlay.dll")
    ok(reglas_de(usn5)[-1] == "modulo_permitido", "un módulo de Ñ2Hock: modulo_permitido (no retiene)")
    m5.at_ultimo = None
    ok(antitrampa.juzgar_cartel(m5, 7200, 300, 90, 50, 84) is False, "y cobra")
    # Revés: una herramienta de verdad con un gancho sigue correlacionando
    usn2, _m = basedatos.cuenta_crear("tramposo2", "F" * 64)
    t = jugador(usn2)
    antitrampa.al_ff59(t, "R2AT manija=candy0503.exe acceso=0x1FFFFF")
    antitrampa.al_ff59(t, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
    ok("manipulacion_correlacionada" in reglas_de(usn2), "revés: Candy + automático sí correlaciona")
    t.at_ultimo = None
    ok(antitrampa.juzgar_cartel(t, 7200, 300, 90, 50, 79) is True, "revés: y el tramposo no cobra")

    print("★ 28-nov · los retenidos por la regla vieja se perdonan solos al arrancar:")
    usn3, _m = basedatos.cuenta_crear("retenido", "G" * 64)
    r3 = jugador(usn3)
    antitrampa.al_ff59(r3, f"R2AT v=1 exe={EXE_BUENO} previo=0")
    almacen.antitrampa_dejar_pendiente(usn3, "manipulacion_correlacionada", nick="retenido",
                                       detalle="herramienta (manija_escritura) y alteración del juego (memoria_ajena) "
                                               "en la misma sesión")
    almacen.antitrampa_dejar_pendiente(usn2, "manipulacion_correlacionada", nick="tramposo2",
                                       detalle="herramienta (manija_escritura) y alteración del juego "
                                               "(juego_automatico, memoria_ajena) en la misma sesión")
    with antitrampa._cuentas_lock:
        antitrampa._sesion(usn3)["retener"] = True
    r3.at_ultimo = None
    ok(antitrampa.juzgar_cartel(r3, 7200, 300, 90, 50, 80) is True, "antes: el retenido no cobra")
    antes_t = pendientes("tramposo2")
    n = antitrampa.limpiar_correlaciones_falsas("prueba")
    ok(n == 1 and pendientes("retenido") == 0, "se perdona la que sólo tenía memoria ajena")
    ok(pendientes("tramposo2") == antes_t, "revés: la que además tenía el automático sigue pendiente")
    r3.at_ultimo = None
    ok(antitrampa.juzgar_cartel(r3, 7300, 301, 90, 50, 81) is False, "y vuelve a cobrar en la misma sesión")
    ok(antitrampa.limpiar_correlaciones_falsas("prueba") == 0, "correrla otra vez no hace nada")

    print("★ 28-nov · `.sanciones perdonar` levanta la retención ya, sin reabrir el juego:")
    usn4, _m = basedatos.cuenta_crear("perdonable", "H" * 64)
    p4 = jugador(usn4)
    antitrampa.al_ff59(p4, "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
    p4.at_ultimo = None
    ok(antitrampa.juzgar_cartel(p4, 7200, 300, 90, 50, 82) is True, "detectado: no cobra")
    antitrampa.perdonar_pendientes("perdonable", "prueba")
    p4.at_ultimo = None
    ok(antitrampa.juzgar_cartel(p4, 7300, 301, 90, 50, 83) is False, "perdonado: cobra la próxima carrera")


def probar_firmas():
    print("★ 28-nov · el panel dice QUÉ está usando según la dirección tocada (antitrampa_firmas.py):")
    from servidor import antitrampa_firmas as firmas, basedatos

    def ultima(usn):
        m = [x for x in marcas_guardadas() if x.get("usn") == usn]
        return m[-1] if m else {}

    antitrampa.ANTITRAMPA_SILENCIOSO = True
    try:
        usn, _m = basedatos.cuenta_crear("piedrero", "J" * 64)
        c = jugador(usn)
        antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0")
        antitrampa.al_ff59(c, "R2AT codigo=0x0054F31A paginas=1 bytes=90_90_90_90_90_90_8B_46")
        u = ultima(usn)
        ok(u.get("regla") == "n2hock_permitido" and "Sin piedra" in u.get("detalle", "")
           and "Ñ2Hock" in u.get("detalle", ""), "Sin piedra de Ñ2Hock: permitido, y el panel dice cuál")
        c.at_ultimo = None
        ok(antitrampa.juzgar_cartel(c, 7200, 300, 90, 50, 90) is False, "todo lo de Ñ2Hock está permitido: cobra")
        antitrampa.al_ff59(c, "R2AT manija=candy0503.exe acceso=0x1FFFFF")
        ok("manipulacion_correlacionada" not in reglas_de(usn), "revés: Ñ2Hock + otra herramienta no correlaciona")
        antitrampa.al_ff59(c, "R2AT codigo=0x0050A170 paginas=1 bytes=E9_00_00_00_00_90_90_90")
        r = reglas_de(usn)
        ok("juego_automatico" in r and "manipulacion_correlacionada" in r,
           "revés: el automático (ya no es de Ñ2Hock) sigue siendo juego_automatico, y con Candy correlaciona")
        c.at_ultimo = None
        ok(antitrampa.juzgar_cartel(c, 7300, 301, 90, 50, 92) is True, "revés: y con el automático no cobra")

        usn, _m = basedatos.cuenta_crear("camarografo", "K" * 64)
        c = jugador(usn)
        antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0")
        antitrampa.al_ff59(c, "R2AT codigo=0x004FE3A0 paginas=1 bytes=C3_90_90_90_90_8B_0D_00")
        u = ultima(usn)
        ok(u.get("regla") == "n2hock_permitido" and "Cámara fija" in u.get("detalle", ""),
           "cámara fija de Ñ2Hock: n2hock_permitido (sólo se registra)")
        c.at_ultimo = None
        ok(antitrampa.juzgar_cartel(c, 7200, 300, 90, 50, 91) is False, "y cobra")
        antitrampa.al_ff59(c, "R2AT codigo=0x007532F6 paginas=1 bytes=D3_F2_00_00_E9_78_FE_FF")
        ok(ultima(usn).get("regla") == "arranque_restaurado", "el punto de entrada ya de fábrica: arranque_restaurado")
        antitrampa.al_ff59(c, "R2AT codigo=0x007532F6 paginas=1 bytes=11_22_33_44_E9_78_FE_FF")
        ok(ultima(usn).get("regla") == "codigo_modificado", "revés: el punto de entrada distinto sigue siendo código tocado")
        antitrampa.al_ff59(c, "R2AT codigo=0x00412000 paginas=1 bytes=90_90_90_90_90_90_90_90")
        u = ultima(usn)
        ok(u.get("regla") == "codigo_modificado" and "usa:" not in u.get("detalle", ""),
           "una dirección que no está en el catálogo: codigo_modificado, sin inventar el programa")

        usn, _m = basedatos.cuenta_crear("labnuevo", "L" * 64)
        c = jugador(usn)
        antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0")
        antitrampa.al_ff59(c, "R2AT gancho=resultado_b va=0x00501451 bytes=E9_AA_EB_55_00_90_90_8A")
        u = ultima(usn)
        ok(u.get("regla") == "resultado_alterado" and "R2AutoRouteLab" in u.get("detalle", ""),
           "el resultado del lab «Release-next» (+0x101451): resultado_alterado, y dice que es R2AutoRouteLab")
        usn, _m = basedatos.cuenta_crear("labviejo", "M" * 64)
        c = jugador(usn)
        antitrampa.al_ff59(c, "R2AT codigo=0x00501451 paginas=1 bytes=E9_AA_EB_55_00_90_90_8A")
        ok(ultima(usn).get("regla") == "resultado_alterado", "con una dll sin «resultado_b», por la dirección también")
    finally:
        antitrampa.ANTITRAMPA_SILENCIOSO = False

    ok(firmas.identificar(0x00501458).funcion.startswith("Resultado") and firmas.identificar(0x0050145A) is not None,
       "el resultado viejo (+0x101458) y su margen")
    ok(firmas.identificar(0x00400000) is None and firmas.identificar("x") is None, "revés: fuera del catálogo, nada")
    solapadas = [hex(a.rva) for a, b in zip(sorted(firmas.FIRMAS), sorted(firmas.FIRMAS)[1:]) if a.rva + a.largo > b.rva]
    ok(not solapadas, f"las firmas no se pisan entre sí {solapadas or ''}")
    ok({f.clase for f in firmas.FIRMAS} <= {"trampa", "permitida", "arranque"}, "cada firma tiene una clase conocida")
    ok(all((f.clase == "trampa") == (f.programa != firmas.N2HOCK) for f in firmas.FIRMAS if f.clase != "arranque"),
       "lo de Ñ2Hock es permitido; lo de R2AutoRouteLab y el automático viejo, trampa")


def probar_llegadas():
    print("la duración de cada canción se aprende de las llegadas limpias:")
    notas.combo_total_de = lambda cancion: 600
    c = Conn()
    antitrampa.al_ff59(c, f"USN:{c.usn} TIME:x SERVER:y\nR2AT v=1 exe={EXE_BUENO} previo=0")
    antes = len(marcas_guardadas())
    for i, fr in enumerate((7200, 7300, 7150, 7400, 7250)):
        c.at_ultimo = None
        antitrampa.marcar_salida(c, ahora=5000.0 + i * 1000)
        antitrampa.juzgar_cartel(c, fr, 500, 95, 80, 4242, ahora=5000.0 + i * 1000 + fr / 60 + 1)
    ok(len(marcas_guardadas()) == antes, "cinco llegadas limpias no marcan nada")
    from servidor import almacen
    ok(len(almacen.antitrampa_llegadas(4242, 30)) == 5, "y quedan guardadas para esa canción")
    c.at_ultimo = None
    antitrampa.marcar_salida(c, ahora=20000.0)
    antitrampa.juzgar_cartel(c, 3000, 200, 95, 80, 4242, ahora=20051.0)
    ok(marcas_guardadas()[-1]["regla"] == "llegada_anticipada", "la sexta, en 50 s, es llegada anticipada")
    ok(len(almacen.antitrampa_llegadas(4242, 30)) == 5, "y una llegada marcada no se guarda como normal")
    antitrampa.al_ff59(c, f"USN:{c.usn} TIME:x SERVER:y\nR2AT gancho=resultado va=0x00501458 bytes=E9_00_00_00_00_90_90_90")
    ok(marcas_guardadas()[-1]["regla"] == "resultado_alterado", "el gancho «resultado» del lab es resultado_alterado")
    antitrampa.al_ff59(c, f"USN:{c.usn} TIME:x SERVER:y\nR2AT codigo=0x005060B5 paginas=1 bytes=90_90_90_90_90_90")
    ok(marcas_guardadas()[-1]["regla"] == "juego_automatico", "una dll vieja: la dirección de las largas A es juego_automatico")
    antitrampa.al_ff59(c, f"USN:{c.usn} TIME:x SERVER:y\nR2AT manija=candy0503.exe acceso=0x1FFFFF")
    ultimas = [m["regla"] for m in marcas_guardadas()[-2:]]
    ok(ultimas == ["manija_escritura", "manipulacion_correlacionada"],
       "Candy con el juego abierto para escribir: manija_escritura (y, con ganchos en la sesión, la correlación)")
    antitrampa.al_ff59(c, f"USN:{c.usn} TIME:x SERVER:y\nR2AT proceso=notas.exe firma=producto_candy")
    ok(marcas_guardadas()[-1]["regla"] == "proceso_prohibido" and "producto_candy" in marcas_guardadas()[-1]["detalle"],
       "Candy renombrado lo caza la firma: proceso_prohibido")


def probar_mediana_envenenable():
    print("la mediana de llegadas no se envenena con las carreras del propio jugador:")
    import statistics
    from servidor import almacen
    notas.combo_total_de = lambda cancion: 2000
    CANCION = 5555
    honesto_usn, honesto = almacen.asegurar_cuenta_uid(20000001)
    tramposo_usn, tramposo = almacen.asegurar_cuenta_uid(20000002)
    _otro_usn, otro = almacen.asegurar_cuenta_uid(20000003)
    # dos jugadores honestos dejan 5 llegadas limpias de ~120 s (7200 frames): la vara sale de 2 cuentas distintas
    for f in (7200, 7250, 7180):
        almacen.antitrampa_anotar_llegada(CANCION, f, cuenta=honesto)
    for f in (7300, 7220):
        almacen.antitrampa_anotar_llegada(CANCION, f, cuenta=otro)
    # el tramposo siembra 20 «llegadas» rápidas (3500) bajo SU cuenta para bajar la vara
    for _ in range(20):
        almacen.antitrampa_anotar_llegada(CANCION, 3500, cuenta=tramposo)
    ok(statistics.median(almacen.antitrampa_llegadas(CANCION, 30)) < 4000,
       "contando las suyas la mediana queda envenenada (<40 s) — así se colaba antes")
    suyas = almacen.antitrampa_llegadas(CANCION, 30, excluir=tramposo)
    ok(len(suyas) == 5 and all(f >= 7000 for f in suyas), "al tramposo se le juzga solo con las 5 de los honestos")
    m = antitrampa.marcas_del_cartel(3600, 500, 90, 0, 2000, 60.0, llegadas=suyas)
    ok([r for r, _ in m] == ["llegada_anticipada"], "su llegada de 60 s se caza pese a las 20 que sembró")
    # end to end por juzgar_cartel: saca la cuenta del usn y excluye las del propio tramposo
    c = jugador(tramposo_usn)
    antes = len(marcas_guardadas())
    c.at_ultimo = None
    antitrampa.marcar_salida(c, ahora=30000.0)
    antitrampa.juzgar_cartel(c, 3600, 500, 90, 0, CANCION, ahora=30061.0)
    ok(len(marcas_guardadas()) == antes + 1 and marcas_guardadas()[-1]["regla"] == "llegada_anticipada",
       "y por juzgar_cartel (cuenta sacada del usn) también se caza")
    # revés: una carrera normal del honesto no se retiene
    c2 = jugador(honesto_usn)
    c2.at_ultimo = None
    antitrampa.marcar_salida(c2, ahora=40000.0)
    retener = antitrampa.juzgar_cartel(c2, 7100, 500, 90, 0, CANCION, ahora=40000.0 + 7100 / 60 + 1)
    ok(not retener, "revés: una carrera normal del honesto sí cobra")
    # la llegada del honesto quedó guardada bajo SU cuenta (no la del tramposo)
    con = almacen.conectar()
    n_honesto = con.execute("SELECT COUNT(*) FROM antitrampa_llegadas WHERE cancion=? AND cuenta=?",
                            (CANCION, honesto)).fetchone()[0]
    ok(n_honesto == 4, "la llegada nueva se guardó con la cuenta del honesto")

    print("la vara sólo es de fiar si la pusieron varias cuentas distintas:")
    v = antitrampa.vara_de_fiar
    ok(v([(7200, "alt")] * 6) == [], "un alt solo, aunque deje 6 llegadas, no pone la vara")
    ok(v([(7200, "a")] * 3 + [(7300, "b")] * 2) == [7200, 7200, 7200, 7300, 7300], "dos cuentas distintas sí")
    ok(v([(7200, None)] * 5) == [7200] * 5, "sólo llegadas viejas sin cuenta: como antes")
    ok(v([(7200, None)] * 4 + [(3500, "alt")]) == [], "un alt no se esconde detrás de las viejas")
    # end to end: canción que sólo jugó UNA cuenta → no se juzga con esa vara (podría ser un alt del tramposo)
    for f in (7200, 7250, 7180, 7300, 7220):
        almacen.antitrampa_anotar_llegada(6666, f, cuenta=otro)
    c3 = jugador(tramposo_usn)
    antes = len(marcas_guardadas())
    c3.at_ultimo = None
    antitrampa.marcar_salida(c3, ahora=50000.0)
    antitrampa.juzgar_cartel(c3, 3600, 500, 90, 0, 6666, ahora=50061.0)
    ok(len(marcas_guardadas()) == antes, "con la vara de una sola cuenta no marca (el suelo del chart cubrirá esto)")


def probar_suelo_chart():
    print("el suelo del chart caza la llegada imposible aunque la canción no tenga historia:")
    import zlib
    from servidor import almacen

    def chart(bpms, coords):
        cab = struct.pack("<i", len(bpms)) + b"".join(struct.pack("<if", marca, bpm) for marca, bpm in bpms)
        return cab + zlib.compress(b"".join(struct.pack("<HBBH", c, 1, 1, 0) for c in coords))

    d = notas.duracion_minima_chart
    ok(d(chart([(0, 120.0)], [12, 1440, 2880])) == 120.0, "2880 doceavos a 120 BPM = 240 pulsos = 120 s")
    ok(d(chart([(0, 120.0), (100, 240.0)], [2880])) == 60.0, "con varios BPM se usa el más rápido (lo más corto)")
    ok(d(b"\x00\x01") is None and d(chart([(0, 120.0)], [])) is None, "un chart roto o sin notas no da suelo")
    m = antitrampa.marcas_del_cartel
    ok(reglas(m(600, 200, 95, 80, 600, 10.0, duracion_min=120.0)) == ["llegada_imposible"],
       "llegar en 10 s a una canción de 120 s es imposible (simular llegada)")
    ok(reglas(m(600, 200, 95, 80, 600, 10.0, llegadas=[7200] * 5, duracion_min=120.0)) == ["llegada_imposible"],
       "si es imposible no se suma también la anticipada (una sola marca)")
    ok(m(4200, 500, 95, 80, 600, 70.0, duracion_min=120.0) == [], "revés: 70 s sobre 120 s es rápida, no imposible")
    ok(m(600, 200, 95, 80, 600, 10.0, relevo=True, duracion_min=120.0) == [], "relevo: no se juzga")
    ok(m(600, 200, 95, 80, 600, 10.0, coop=True, duracion_min=120.0) == [], "cooperativo: no se juzga")
    ok(m(600, 200, 95, 80, 600, 10.0, duracion_min=None) == [], "sin chart conocido (ni historia) no hay suelo")
    ok(m(0xFFFFFFFF, 200, 95, 80, 600, 10.0, duracion_min=120.0) == [], "sin meta (no llegó) no es llegada imposible")
    # end to end: canción SIN historia, con suelo de 120 s
    antes_dur = notas.duracion_minima_de
    notas.duracion_minima_de = lambda cancion: 120.0 if cancion == 7777 else None
    try:
        usn, _cuenta = almacen.asegurar_cuenta_uid(20000009)
        c = jugador(usn)
        antes = len(marcas_guardadas())
        c.at_ultimo = None
        antitrampa.marcar_salida(c, ahora=60000.0)
        retener = antitrampa.juzgar_cartel(c, 600, 200, 95, 80, 7777, ahora=60011.0)
        ok(len(marcas_guardadas()) == antes + 1 and marcas_guardadas()[-1]["regla"] == "llegada_imposible",
           "por juzgar_cartel: llegada de 10 s en una canción nueva queda marcada")
        ok(retener is True, "★ 28-nov: y esa carrera NO cobra (llegada_imposible = retener)")
        ok(len(almacen.antitrampa_llegadas(7777, 30)) == 0, "y no se guarda como llegada normal")
        c.at_ultimo = None
        antitrampa.marcar_salida(c, ahora=70000.0)
        retener = antitrampa.juzgar_cartel(c, 6900, 500, 95, 80, 7777, ahora=70000.0 + 6900 / 60 + 1)
        ok(not retener and len(marcas_guardadas()) == antes + 1, "revés: una llegada normal de 115 s no marca")
        ok(len(almacen.antitrampa_llegadas(7777, 30)) == 1, "y esa sí se guarda")
    finally:
        notas.duracion_minima_de = antes_dur


def probar_mejoras_28nov():
    print("★ 28-nov · sin dll sin premio, la dll nuestra, auto perfect, el ruido fuera del panel, una línea por página:")
    from servidor import antitrampa_eventos as eventos, basedatos

    def en_panel(usn):
        eventos.esperar()
        from servidor import almacen
        return [x["regla"] for x in almacen.ev_listar({"usn": usn}, 100)]

    # sin dll: el latido alcanza (un reinicio del server no repite el «hola»)
    usn, _m = basedatos.cuenta_crear("conlatido", "P" * 64)
    c = Conn()
    c.usn, c.conn = usn, Socket()                    # sin el «hola» de jugador()
    antitrampa.al_ff59(c, "R2AT latido=7 perdidas=0 abiertas=0")
    with antitrampa._cuentas_lock:
        antitrampa._sesion(usn)["desde"] -= antitrampa.ANTITRAMPA_SIN_DLL_GRACIA_S + 1
    c.at_ultimo = None
    ok(antitrampa.juzgar_cartel(c, 7200, 300, 90, 50, 77) is False,
       "sin «hola» pero con latido (el server se reinició): la dll está, cobra")
    # sin dll: nada en la gracia
    usn, _m = basedatos.cuenta_crear("sindll", "Q" * 64)
    c = Conn()
    c.usn, c.conn = usn, Socket()                    # sin el «hola» de jugador()
    with antitrampa._cuentas_lock:
        antitrampa._sesion(usn)["desde"] -= antitrampa.ANTITRAMPA_SIN_DLL_GRACIA_S + 1
    c.at_ultimo = None
    ok(antitrampa.juzgar_cartel(c, 7200, 300, 90, 50, 77) is True, "sin nada de la dll pasada la gracia: no cobra")
    c.at_ultimo = None
    antitrampa.juzgar_cartel(c, 7300, 301, 90, 50, 78)
    dichos = [n for _cmd, n in c.enviados if "antitrampa" in str(n)]
    ok(len(dichos) == 1, "al jugador se le avisa UNA vez que no tiene el antitrampa")
    # la dll apagada en su ini
    usn, _m = basedatos.cuenta_crear("apagada", "R" * 64)
    c = jugador(usn)
    antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0")
    antitrampa.al_ff59(c, "R2AT apagado=1")
    c.at_ultimo = None
    ok(antitrampa.juzgar_cartel(c, 7200, 300, 90, 50, 77) is True, "con la dll apagada en su ini: no cobra")
    # nuestra dll
    usn, _m = basedatos.cuenta_crear("dllrara", "S" * 64)
    c = jugador(usn)
    antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0 dll=deadbeef0000 lat=60")
    ok("dll_desconocida" in reglas_de(usn), "una dll que no es nuestra: dll_desconocida")
    usn, _m = basedatos.cuenta_crear("dllnuestra", "T" * 64)
    c = jugador(usn)
    antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0 dll=916babe83573 lat=60")
    ok("dll_desconocida" not in reglas_de(usn), "revés: una de las nuestras no marca")
    # el ruido fuera del panel
    antitrampa.al_ff59(c, "R2AT memoria=0x12E70000 regiones=5")
    antitrampa.al_ff59(c, "R2AT manija=n2launcher.exe acceso=0x1FFFFF")
    antitrampa.al_ff59(c, "R2AT memoria=0x12E70000 regiones=6")
    p = en_panel(usn)
    ok("memoria_ajena" not in p and "manija_conocida" not in p, "la memoria ajena y el launcher no llegan al panel…")
    ok(reglas_de(usn).count("memoria_ajena") == 1 and "manija_conocida" in reglas_de(usn),
       "…pero quedan en el log una vez por sesión")
    # una línea por página: cada función con su nombre
    usn, _m = basedatos.cuenta_crear("paginas", "U" * 64)
    c = jugador(usn)
    antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0" + chr(10) + "R2AT codigo=0x0054F31A paginas=1 bytes=90_90_90_90_90_90_8B_46" + chr(10)
                          + "R2AT codigo=0x004FE3A0 paginas=1 bytes=C3_90_90_90_90_8B_0D_00")
    det = " ".join(m["detalle"] for m in marcas_guardadas() if m.get("usn") == usn)
    ok("Sin piedra" in det and "Cámara fija" in det, "dos páginas en la misma vuelta: el panel nombra las dos")
    # auto perfect
    antes = (notas.nivel_de, notas.combo_total_de)
    notas.nivel_de = lambda cancion, por_defecto=None: 16
    notas.combo_total_de = lambda cancion: 900
    try:
        usn, _m = basedatos.cuenta_crear("perfecto", "V" * 64)
        c = jugador(usn)
        for i in range(8):
            c.at_ultimo = None
            antitrampa.juzgar_cartel(c, 7200 + i, 900, 99, 90, 300 + i)
        ok("auto_perfecto" in reglas_de(usn), "combo completo y 99 % en 8 de 8 difíciles: auto_perfecto")
        usn, _m = basedatos.cuenta_crear("bueno", "W" * 64)
        c = jugador(usn)
        for i in range(8):
            c.at_ultimo = None
            antitrampa.juzgar_cartel(c, 7200 + i, 900 if i < 4 else 850, 99 if i < 4 else 93, 90, 300 + i)
        ok("auto_perfecto" not in reglas_de(usn), "revés: un buen jugador (4 de 8 perfectas) no marca")
    finally:
        notas.nivel_de, notas.combo_total_de = antes


def probar_mejoras_28nov_b():
    print("★ 28-nov · el reto de la dll, el ritmo de las teclas, el salto de precisión y «sancionar ya»:")
    import hashlib
    from servidor import basedatos
    # el reto
    falsa = bytes(range(256)) * 40
    md = hashlib.md5(falsa).hexdigest()[:12]
    antes_arch = antitrampa._archivos_dll()
    antitrampa._ARCHIVOS_DLL = {**antes_arch, md: falsa}
    try:
        usn, _m = basedatos.cuenta_crear("conreto", "X" * 64)
        c = Conn()
        c.usn, c.conn = usn, Socket()
        antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0 dll={md} lat=60 n=0000BEEF")
        for lat in (1, 2, 3):
            h = antitrampa.reto_esperado(falsa, 0xBEEF, lat)
            antitrampa.al_ff59(c, f"R2AT latido={lat} perdidas=0 abiertas=0 h={h}")
        ok("dll_falsa" not in reglas_de(usn), "la dll de verdad acierta el reto en cada latido")
        antitrampa.al_ff59(c, "R2AT latido=4 perdidas=0 abiertas=0 h=deadbeef")
        ok("dll_falsa" not in reglas_de(usn), "un reto mal solo no marca")
        antitrampa.al_ff59(c, "R2AT latido=5 perdidas=0 abiertas=0 h=00000000")
        ok("dll_falsa" in reglas_de(usn), "dos retos mal: dll_falsa")
        usn2, _m = basedatos.cuenta_crear("sinarchivo", "Y" * 64)
        c2 = Conn()
        c2.usn, c2.conn = usn2, Socket()
        antitrampa.al_ff59(c2, f"R2AT v=1 exe={EXE_BUENO} previo=0 dll=0123456789ab lat=60 n=0000BEEF")
        antitrampa.al_ff59(c2, "R2AT latido=1 perdidas=0 abiertas=0 h=00000000")
        antitrampa.al_ff59(c2, "R2AT latido=2 perdidas=0 abiertas=0 h=00000000")
        ok("dll_falsa" not in reglas_de(usn2), "revés: una dll que el server no tiene no se puede juzgar (no marca)")
        ok(antitrampa.reto_esperado(falsa, 0xBEEF, 1) != antitrampa.reto_esperado(falsa, 0xBEEF, 2),
           "cada latido pide otro pedazo")
    finally:
        antitrampa._ARCHIVOS_DLL = antes_arch
    # el ritmo
    usn, _m = basedatos.cuenta_crear("macrero", "Z" * 64)
    c = jugador(usn)
    antitrampa.al_ff59(c, "R2AT latido=1 perdidas=0 abiertas=0 h=- pulsos=120 med=50 sd=2")
    ok("teclas_robot" in reglas_de(usn), "120 teclas apretadas 50 ms con 2 ms de diferencia: teclas_robot")
    usn, _m = basedatos.cuenta_crear("humano", "W" * 64)
    c = jugador(usn)
    antitrampa.al_ff59(c, "R2AT latido=1 perdidas=0 abiertas=0 h=- pulsos=120 med=95 sd=28")
    ok("teclas_robot" not in reglas_de(usn), "revés: una persona (28 ms de diferencia) no marca")
    # el salto
    antes = notas.nivel_de
    notas.nivel_de = lambda cancion, por_defecto=None: 15
    try:
        for nombre, pds in (("saltador", [80] * 30 + [99] * 8), ("parejo", [95] * 30 + [99] * 8)):
            usn, _m = basedatos.cuenta_crear(nombre, nombre[0].upper() * 64)
            c = jugador(usn)
            for i, pd in enumerate(pds):
                antitrampa._salto_precision(c, 900 + i, pd, 0)
            if nombre == "saltador":
                ok("salto_precision" in reglas_de(usn), "de 80 % de siempre a 99 % en sus últimas 8 difíciles: salto")
            else:
                ok("salto_precision" not in reglas_de(usn), "revés: de 95 % a 99 % es mejorar, no un salto")
    finally:
        notas.nivel_de = antes
    # sancionar ya (sólo esa cuenta)
    from servidor import almacen
    antitrampa.ANTITRAMPA_SILENCIOSO = True
    try:
        ua, _m = basedatos.cuenta_crear("sancionable", "S" * 64)
        ub, _m = basedatos.cuenta_crear("esperando", "E" * 64)
        for u in (ua, ub):
            antitrampa.al_ff59(jugador(u), "R2AT gancho=automatico va=0x005080B5 bytes=E9_46_81_B2_31_90_90_6A")
        lineas = antitrampa.sancionar_tanda("prueba", ya=True, solo_cuenta="sancionable")
        pend = [f["cuenta"] for f in almacen.antitrampa_pendientes(0)]
        ok("sancionable" not in pend and "esperando" in pend, "«Sancionar ya» sanciona sólo esa cuenta: "
                                                              + lineas[0])
    finally:
        antitrampa.ANTITRAMPA_SILENCIOSO = False


def _pe_de_prueba(marca=True):
    """Un PE32 mínimo: una sección ejecutable con 2 direcciones absolutas (con su reubicación) y, si `marca`, el
    «R2AT reto2=» que dice que la dll sabe contestar el reto de memoria."""
    import struct
    base = 0x10000000
    codigo = bytearray(b"\x90" * 0x200)
    struct.pack_into("<I", codigo, 0x10, base + 0x1050)
    struct.pack_into("<I", codigo, 0x40, base + 0x1100)
    if marca:
        codigo[0x100:0x10B] = b"R2AT reto2="
    reloc = struct.pack("<IIHH", 0x1000, 12, 0x3000 | 0x10, 0x3000 | 0x40)
    reloc += b"\0" * (0x200 - len(reloc))
    hdr = bytearray(0x400)
    hdr[0:2] = b"MZ"
    struct.pack_into("<I", hdr, 0x3C, 0x40)
    hdr[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HH", hdr, 0x44, 0x14C, 2)
    struct.pack_into("<H", hdr, 0x40 + 20, 224)
    opt = 0x40 + 24
    struct.pack_into("<H", hdr, opt, 0x10B)
    struct.pack_into("<I", hdr, opt + 28, base)
    struct.pack_into("<II", hdr, opt + 96 + 5 * 8, 0x2000, 12)
    for i, (nombre, va, crudo, car) in enumerate(((b".text", 0x1000, 0x400, 0x60000020),
                                                  (b".reloc", 0x2000, 0x600, 0x42000040))):
        o = opt + 224 + 40 * i
        hdr[o:o + 8] = nombre.ljust(8, b"\0")
        struct.pack_into("<IIII", hdr, o + 8, 0x200, va, 0x200, crudo)
        struct.pack_into("<I", hdr, o + 36, car)
    return bytes(hdr) + bytes(codigo) + reloc, bytes(codigo)


def probar_reto_memoria():
    print("★ 03-dic · el reto de memoria (el código de la dll EN MEMORIA, con un número del server):")
    import hashlib
    import struct
    import time as _t
    from servidor import basedatos, cartel12
    pe, codigo = _pe_de_prueba()
    vieja, _ = _pe_de_prueba(marca=False)
    md, md_vieja = hashlib.md5(pe).hexdigest()[:12], hashlib.md5(vieja).hexdigest()[:12]
    # la cuenta del server, contra una hecha a mano (reubicada a 0x6A000000)
    a_mano = bytearray(codigo)
    for o in (0x10, 0x40):
        struct.pack_into("<I", a_mano, o, struct.unpack_from("<I", a_mano, o)[0] + 0x5A000000)
    esperado = hashlib.md5(struct.pack("<I", 0xBEEF) + bytes(a_mano)).hexdigest()
    ok(antitrampa.reto2_esperado(pe, 0xBEEF, 0x6A000000) == esperado, "la cuenta del server reubica como el cargador")
    ok(antitrampa.reto2_esperado(pe, 0xBEEF, 0x10000000) == hashlib.md5(struct.pack("<I", 0xBEEF) + codigo).hexdigest(),
       "y en su base no cambia nada")
    ok(antitrampa.reto2_esperado(pe, 0xBEF0, 0x6A000000) != esperado, "otro número, otra respuesta")
    ok(antitrampa.reto2_sabe(pe) and not antitrampa.reto2_sabe(vieja), "se sabe qué dll sabe contestarlo")
    # la cola del cartel: «RM» lo último, un número para cada uno
    paq = cartel12.cola(False, 0, 0, 0, 5, 3, 1, "t", [], combo_total=321, reto=0)
    d = cartel12.leer(cartel12.con_reto(paq, 0x12345678))
    ok(d is not None and d.get("reto") == 0x12345678 and d.get("combo_total") == 321,
       "la cola C2 lleva el reto detrás del combo total y se cambia por destinatario")
    antes_arch = antitrampa._archivos_dll()
    antitrampa._ARCHIVOS_DLL = {**antes_arch, md: pe, md_vieja: vieja}
    try:
        usn, _m = basedatos.cuenta_crear("retomem", "R" * 64)
        c = Conn()
        c.usn, c.conn = usn, Socket()
        antitrampa.al_ff59(c, f"R2AT v=1 exe={EXE_BUENO} previo=0 dll={md}")
        t = _t.monotonic()
        n = antitrampa.reto2_pedir(c, ahora=t)
        ok(n != 0, "a una dll que sabe, se le pide el reto")
        h = antitrampa.reto2_esperado(pe, n, 0x6A000000)
        antitrampa.al_ff59(c, f"R2AT reto2={n:08X} base=6A000000 h={h} dif=0 primera=00000000")
        ok("dll_parcheada" not in reglas_de(usn), "el código limpio pasa el reto de memoria")
        antitrampa.al_ff59(c, f"R2AT reto2={n:08X} base=6A000000 h={'0' * 32} dif=0 primera=00000000")
        ok("dll_parcheada" not in reglas_de(usn), "revés: una respuesta a un reto ya contestado no se juzga")
        n = antitrampa.reto2_pedir(c, ahora=t)
        antitrampa.al_ff59(c, f"R2AT reto2={n:08X} base=6A000000 h={'0' * 32} dif=5 primera=00001234")
        ok("dll_parcheada" in reglas_de(usn), "el código parcheado en memoria: dll_parcheada")
        antitrampa.revisar_latidos({usn: c}, ahora=t + 10_000)
        ok("reto_sin_respuesta" not in reglas_de(usn), "revés: los retos contestados no cuentan como sin respuesta")
        # sin respuesta
        usn2, _m = basedatos.cuenta_crear("retomudo", "M" * 64)
        c2 = Conn()
        c2.usn, c2.conn = usn2, Socket()
        antitrampa.al_ff59(c2, f"R2AT v=1 exe={EXE_BUENO} previo=0 dll={md}")
        antitrampa.reto2_pedir(c2, ahora=t)
        antitrampa.revisar_latidos({usn2: c2}, ahora=t + 30)
        ok("reto_sin_respuesta" not in reglas_de(usn2), "revés: dentro del plazo no se marca")
        antitrampa.revisar_latidos({usn2: c2}, ahora=t + 200)
        ok("reto_sin_respuesta" not in reglas_de(usn2), "revés: un reto sin contestar solo no marca")
        antitrampa.reto2_pedir(c2, ahora=t + 300)
        antitrampa.revisar_latidos({usn2: c2}, ahora=t + 500)
        ok("reto_sin_respuesta" in reglas_de(usn2), "dos retos seguidos sin contestar: reto_sin_respuesta")
        # las que no se juzgan
        usn3, _m = basedatos.cuenta_crear("retoviejo", "V" * 64)
        c3 = Conn()
        c3.usn, c3.conn = usn3, Socket()
        antitrampa.al_ff59(c3, f"R2AT v=1 exe={EXE_BUENO} previo=0 dll={md_vieja}")
        ok(antitrampa.reto2_pedir(c3, ahora=t) == 0, "revés: a una dll vieja (no sabe contestar) no se le pide")
        c4 = jugador(basedatos.cuenta_crear("retosindll", "S" * 64)[0])
        ok(antitrampa.reto2_pedir(c4, ahora=t) == 0, "revés: a una dll que el server no tiene no se le pide")
    finally:
        antitrampa._ARCHIVOS_DLL = antes_arch


def main():
    try:
        probar_catalogo()
        probar_dll_del_repo()
        probar_reglas()
        probar_juzgar()
        probar_ff3d()
        probar_cliente()
        probar_farmeo()
        probar_coordinador()
        probar_silencioso()
        probar_firmas()
        probar_cartel()
        probar_llegadas()
        probar_mediana_envenenable()
        probar_suelo_chart()
        probar_mejoras_28nov()
        probar_mejoras_28nov_b()
        probar_reto_memoria()
    finally:
        shutil.rmtree(TMP, ignore_errors=True)
    if FALLAS:
        print(f"\n{len(FALLAS)} prueba(s) MAL")
        return 1
    print("\ntodo bien")
    return 0


if __name__ == "__main__":
    sys.exit(main())
