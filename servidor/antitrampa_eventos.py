# -*- coding: utf-8 -*-
"""antitrampa_eventos — EL REGISTRO CENTRAL del antitrampa (26-nov-2026).

Toda detección, venga de donde venga, pasa por acá y queda como UN evento en `antitrampa_eventos`:

    dll (R2AT por FF59) ─┐
    cartel (FF28) ───────┼─► antitrampa.anotar ─► registrar() ─► cola ─► hilo escritor ─► antitrampa_eventos ─► tablero
    farmeo / servidor ───┘                                                                (y antitrampa.jsonl, como antes)

Cada evento lleva: id único, usn, cuenta, apodo, sesión del juego, partida, fecha, categoría, regla, módulo que lo vio,
origen (servidor = comprobado por el server; cliente = lo declara la dll), descripción, evidencia (JSON), riesgo,
confianza, reincidencias (eventos anteriores de esa regla en esa cuenta), repeticiones (la misma detección en la misma
sesión NO crea otra fila), versiones del cliente y del antitrampa, lo que hizo el server y el estado de revisión.

⚡ Nada de esto frena el juego: `registrar` sólo arma el dict y lo mete en una cola; la base la escribe un hilo aparte.
⛔ No se guarda nada personal que no haga falta: ni la IP, ni la MAC, ni nombres de archivos del usuario fuera de los
   del propio juego. La evidencia es lo que mandó la dll (claves R2AT) y lo que midió el server.

Las ACCIONES de los administradores (tablero o chat) también viven acá: revisar, confirmar, descartar (falso positivo),
advertir, suspender, banear y deshacer. Cada una queda en `antitrampa_acciones` con quién la hizo.
"""
import datetime
import json
import queue
import re
import threading
import time
import uuid

from .ajustes import ANTITRAMPA_CATEGORIAS, ANTITRAMPA_CLASIFICACION
from .registro import log

RIESGOS = ("informativo", "bajo", "medio", "alto", "critico")
ESTADOS = ("nuevo", "revisado", "confirmado", "descartado", "sancionado", "permitido")
_SIN_CLASIFICAR = ("conducta_anormal", "bajo", 30, "servidor")

_cola = queue.Queue(maxsize=20000)
_hilo = None
_hilo_lock = threading.Lock()
_perdidos = 0                       # eventos que no entraron en la cola (llena): se dice en el tablero
_vistos = {}                        # (sesión, regla, firma) -> (evento, cuando): la misma detección = repetición
_vistos_lock = threading.Lock()
_VISTOS_MAX = 20000
_suscriptores = []                  # funciones a avisar con cada evento NUEVO (el tablero, para el tiempo real)
_permitidos = None                  # ★ 28-nov: {(regla, firma)} de `antitrampa_permitidos` (None = sin leer todavía)
_permitidos_lock = threading.Lock()
# ★ 28-nov: los eventos anotados ANTES de la columna `firma` la tienen en su evidencia (sólo estas reglas la ponían ahí)
FIRMA_EN_EVIDENCIA = {"dll_desconocida": "dll", "exe_desconocido": "exe"}


def clasificar(regla):
    """-> (categoría, riesgo, confianza, origen) de la regla (ajustes.ANTITRAMPA_CLASIFICACION)."""
    return ANTITRAMPA_CLASIFICACION.get(regla, _SIN_CLASIFICAR)


def ahora_txt():
    return datetime.datetime.now().isoformat(sep=" ", timespec="seconds")


def registrar(regla, descripcion, *, usn=None, cuenta=None, nick="", sesion=None, partida=None, modulo="servidor",
              accion="registrar", evidencia=None, version_cliente=None, version_antitrampa=None, firma="",
              estado="nuevo"):
    """Un evento del antitrampa. Barato (no toca la base). -> (id único del evento, es_nuevo).
    `estado`: «permitido» si esa cosa ya la dio por buena un ADMIN (`es_permitido`; lo decide `antitrampa.anotar`).

    `firma` distingue detecciones de la misma regla que NO son la misma cosa (p. ej. dos programas distintos); la misma
    (sesión, regla, firma) otra vez es una REPETICIÓN del evento anterior, no uno nuevo."""
    clave = (sesion or f"usn:{usn}", regla, str(firma)[:120])
    t = ahora_txt()
    with _vistos_lock:
        previo = _vistos.get(clave)
        if previo is not None:
            _vistos[clave] = (previo[0], time.monotonic())
            evento = previo[0]
        else:
            evento = uuid.uuid4().hex
            _vistos[clave] = (evento, time.monotonic())
            if len(_vistos) > _VISTOS_MAX:                     # los más viejos afuera (una sesión vieja ya no repite)
                for k, _v in sorted(_vistos.items(), key=lambda kv: kv[1][1])[:_VISTOS_MAX // 4]:
                    _vistos.pop(k, None)
    if previo is not None:
        _meter(("repetir", evento, t))
        return evento, False
    categoria, riesgo, confianza, origen = clasificar(regla)
    try:                                              # ★ 28-nov: «qué está usando», para cualquier panel
        from .antitrampa_firmas import usa_de
        u = usa_de(regla, evidencia)
        if u:
            evidencia = {**(evidencia or {}), "usa": u[0], "usa_tipo": u[1]}
    except Exception:                                 # noqa: BLE001 — la etiqueta nunca impide registrar
        pass
    ev = {"evento": evento, "cuando": t, "ultimo": t, "usn": int(usn) if usn else None, "cuenta": cuenta,
          "nick": nick or "", "sesion": sesion, "partida": partida, "categoria": categoria, "regla": regla,
          "modulo": modulo, "origen": origen, "descripcion": str(descripcion)[:1000],
          "evidencia": json.dumps(evidencia or {}, ensure_ascii=False, default=str)[:8000],
          "riesgo": riesgo, "confianza": int(confianza), "version_cliente": version_cliente,
          "version_antitrampa": version_antitrampa, "accion": accion,
          "estado": estado if estado in ESTADOS else "nuevo", "firma": str(firma or "")[:120]}
    _meter(("insertar", ev))
    return evento, True


def poner_pendiente(evento, pendiente_id, accion="pendiente"):
    """El evento quedó para la tanda (`antitrampa_pendientes.id`)."""
    if evento and pendiente_id:
        _meter(("pendiente", evento, int(pendiente_id), accion))


def suscribir(f):
    """`f(evento_dict)` con cada evento NUEVO, ya guardado (en el hilo escritor: que sea rápida)."""
    _suscriptores.append(f)


def _meter(op):
    global _perdidos
    _arrancar()
    try:
        _cola.put_nowait(op)
    except queue.Full:
        _perdidos += 1


def _arrancar():
    global _hilo
    if _hilo is not None and _hilo.is_alive():
        return
    with _hilo_lock:
        if _hilo is None or not _hilo.is_alive():
            _hilo = threading.Thread(target=_escritor, daemon=True, name="antitrampa-eventos")
            _hilo.start()


def _escritor():
    from . import almacen
    while True:
        op = _cola.get()
        try:
            if op[0] == "insertar":
                ev = dict(op[1])
                ev["id"] = almacen.ev_insertar(ev)
                for f in list(_suscriptores):
                    try:
                        f(ev)
                    except Exception as e:                       # noqa: BLE001
                        log("TRAMP", f"  ⚠ suscriptor del registro: {e!r}")
            elif op[0] == "repetir":
                almacen.ev_repetir(op[1], op[2])
            elif op[0] == "pendiente":
                almacen.ev_poner_pendiente(op[1], op[2])
        except Exception as e:                                   # noqa: BLE001 — el hilo no se puede morir
            log("TRAMP", f"  ⚠ registro central: no pude guardar {op[0]}: {e!r}")
        finally:
            _cola.task_done()


def esperar(timeout=5.0):
    """Hasta que el hilo escritor vació la cola (pruebas y tablero). True si quedó vacía."""
    fin = time.monotonic() + timeout
    while time.monotonic() < fin:
        if _cola.unfinished_tasks == 0:
            return True
        time.sleep(0.01)
    return _cola.unfinished_tasks == 0


def estado_registro():
    return {"en_cola": _cola.qsize(), "perdidos": _perdidos, "vivo": bool(_hilo and _hilo.is_alive())}


# ═══ LAS ACCIONES DE LOS ADMINISTRADORES ═══════════════════════════════════════════════════════════════════════════
#   Todas: (admin, …) -> (ok, mensaje). Cada una queda en `antitrampa_acciones`. ⛔ Ninguna le muestra al jugador
#   detalles técnicos de la detección (qué regla, qué dirección, qué programa).
AVISO_AL_JUGADOR = ("Aviso del equipo de moderación: detectamos actividad irregular en tu cuenta. "
                    "Si continúa, la cuenta puede ser sancionada.")


def _conexiones_de_cuenta(cuenta):
    """Las conexiones vivas de los personajes de esa cuenta."""
    from . import almacen
    from .salas import CONEXIONES
    out = []
    for usn, c in list(CONEXIONES.items()):
        if c is None or getattr(c, "cerrado", False):
            continue
        try:
            if almacen.cuenta_de_uid(usn)[0] == cuenta:
                out.append(c)
        except Exception:                                        # noqa: BLE001
            pass
    return out


def _cuenta_de_evento(evento):
    from . import almacen
    fs = almacen.ev_listar({"evento": evento}, 1)
    return fs[0] if fs else None


def revisar(admin, evento, estado="revisado", nota=None):
    """Marca un evento como revisado / confirmado (lo vio un humano)."""
    from . import almacen
    if estado not in ("revisado", "confirmado", "nuevo"):
        return False, f"estado inválido: {estado}"
    ev = _cuenta_de_evento(evento)
    if not ev:
        return False, "no existe ese evento"
    n = almacen.ev_marcar(eventos=[evento], estado=estado, por=admin, nota=nota)
    almacen.at_accion(admin, estado, ev.get("cuenta"), ev.get("usn"), evento, nota or "")
    return bool(n), f"evento {estado}" if n else "ya estaba descartado o sancionado"


# ═══ ★ 28-nov · LO PERMITIDO (Eñeños: «una pastilla "Permitido" para marcar X y mandarlo a la sección "Permitido"») ══
#   Un ADMIN da por buena UNA COSA para todos: (regla, firma) — la dll con ese md5, el exe con ese md5, el módulo… (firma
#   '' = la regla entera, cuando el evento no dice qué cosa fue). Lo abierto de esa cosa pasa a `permitido` (y sus
#   pendientes de la tanda se perdonan); lo que se detecte después entra YA como `permitido` y sin castigo
#   (`antitrampa.anotar`). Quitar el permiso no reabre nada: lo próximo vuelve a entrar como `nuevo`.
def _cargar_permitidos(forzar=False):
    global _permitidos
    with _permitidos_lock:
        if _permitidos is None or forzar:
            from . import almacen
            try:
                _permitidos = {(f["regla"], f["firma"] or "") for f in almacen.permitidos_todos()}
            except Exception as e:                                           # noqa: BLE001 — sin la lista, nada permitido
                log("TRAMP", f"  ⚠ no pude leer lo permitido: {e!r}")
                return set()
        return _permitidos


# ★ 29-nov · PERMITIR POR ZONA DE MEMORIA (Eñeños: «las alertas salen con sección de memoria, ¿podríamos permitir por
#   sección?»). Las alertas de memoria (`codigo_modificado`, `codigo_previo`, `n2hock_permitido`…) traen como firma la
#   DIRECCIÓN del primer byte tocado; la dll manda un renglón por cada página de 4 KB (antitrampa.c, 28-nov). Permitir
#   la ZONA = esa página entera, para esa regla: «zona:0x00501000». ⚠ Una trampa en esos mismos 4 KB tampoco avisaría:
#   por eso el panel ofrece primero la dirección exacta. Las «trampas conocidas» son otra regla: no las cubre.
_DIRECCION = re.compile(r"^0x[0-9a-fA-F]{1,8}$")
ZONA_BYTES = 0x1000


def zona_de(firma):
    """La zona (página de 4 KB) de una firma que es una dirección («0x005010E5» -> «zona:0x00501000»), o None."""
    f = str(firma or "")
    if not _DIRECCION.match(f):
        return None
    return f"zona:0x{int(f, 16) & ~(ZONA_BYTES - 1):08X}"


def es_permitido(regla, firma=""):
    """¿Un ADMIN dio por buena esta cosa, su zona de memoria o la regla entera? Barato: la lista vive en memoria."""
    s = _cargar_permitidos()
    if (regla, "") in s or (regla, str(firma or "")[:120]) in s:
        return True
    z = zona_de(firma)
    return bool(z) and (regla, z) in s


def firma_de(ev):
    """QUÉ se detectó en un evento guardado: su `firma`, o (si es de antes de la columna) la de su evidencia."""
    if ev.get("firma") is not None:
        return str(ev["firma"])
    campo = FIRMA_EN_EVIDENCIA.get(ev.get("regla"))
    if campo:
        try:
            return str(json.loads(ev.get("evidencia") or "{}").get(campo) or "")[:120]
        except ValueError:
            pass
    return ""


def permitir(admin, evento, nota=None, regla_entera=False, zona=False):
    """La cosa de ese evento queda permitida PARA TODOS. -> (ok, mensaje, {regla, firma, eventos, pendientes}).
    ⛔ Si el evento NO dice qué se detectó (sin firma), permitirlo apagaría la REGLA ENTERA para todos los jugadores
    (p. ej. `llegada_imposible`): eso sólo con `regla_entera=True`, pedido a propósito. Sin eso, se niega."""
    from . import almacen
    ev = _cuenta_de_evento(evento)
    if not ev:
        return False, "no existe ese evento", None
    regla, firma = ev["regla"], firma_de(ev)
    if not firma and not regla_entera:
        return False, (f"este evento de {regla} no dice QUÉ se detectó: permitirlo apagaría la regla entera para "
                       f"todos (eso se pide a propósito, con regla_entera)"), None
    if zona:                                           # ★ 29-nov: la página de 4 KB de esa dirección
        z = zona_de(firma)
        if not z:
            return False, f"este evento de {regla} no trae una dirección de memoria: no tiene zona", None
        firma = z
    almacen.permitido_poner(regla, firma, admin, nota, evento)
    _cargar_permitidos(forzar=True)
    if zona:
        abiertos = [(e["evento"], e.get("pendiente")) for e in almacen.ev_listar({"regla": regla}, 2000)
                    if e["estado"] not in almacen.EV_CERRADOS and zona_de(firma_de(e)) == firma]
    else:
        abiertos = almacen.ev_abiertos_de(regla, firma, FIRMA_EN_EVIDENCIA.get(regla))
    evs = {e for e, _p in abiertos}
    pendientes = {p for _e, p in abiertos if p}
    if ev["estado"] not in almacen.EV_CERRADOS:
        evs.add(evento)
        if ev.get("pendiente"):
            pendientes.add(ev["pendiente"])
    antes = almacen.ev_estados(sorted(evs))            # ★ 29-nov: para poder deshacerlo (`volver_atras`)
    pend_vivos = {f["id"] for f in almacen.antitrampa_pendientes(0)} & {int(p) for p in pendientes}
    n = almacen.ev_marcar(eventos=sorted(evs), estado="permitido", por=admin, nota=nota) if evs else 0
    p = almacen.antitrampa_resolver(sorted(pendientes), "perdonada", admin) if pendientes else 0
    que = f"{regla} · {firma}" if firma else f"{regla} (la regla entera)"
    almacen.at_accion(admin, "permitir", ev.get("cuenta"), ev.get("usn"), evento,
                      f"{que}: {n} evento(s), {p} pendiente(s) perdonado(s). {nota or ''}")
    log("TRAMP", f"  ✓ PERMITIDO por {admin}: {que} — {n} evento(s) pasaron a permitido, {p} pendiente(s) perdonado(s)")
    return True, f"permitido: {que} · {n} evento(s), {p} pendiente(s) perdonado(s)", \
        {"regla": regla, "firma": firma, "eventos": n, "pendientes": p, "antes": antes,
         "pendientes_ids": sorted(pend_vivos)}


def volver_atras(admin, antes, pendientes=(), que=""):
    """★ 29-nov · el «Deshacer» del panel: esos eventos vuelven al estado que tenían (`antes` = {evento: estado}) y esas
    detecciones vuelven a quedar pendientes de la tanda. -> (eventos, pendientes) que cambió."""
    from . import almacen
    por_estado = {}
    for e, est in (antes or {}).items():
        if est in ESTADOS:
            por_estado.setdefault(est, []).append(e)
    n = sum(almacen.ev_marcar(eventos=evs, estado=est, por=admin, solo_abiertos=False)
            for est, evs in por_estado.items())
    p = almacen.antitrampa_reabrir(list(pendientes or ()))
    almacen.at_accion(admin, "deshacer", None, None, None, f"{que}: {n} evento(s), {p} pendiente(s) reabierto(s)")
    log("TRAMP", f"  ↩ {admin} deshizo «{que}»: {n} evento(s) a su estado anterior, {p} pendiente(s) reabierto(s)")
    return n, p


def quitar_permiso(admin, regla, firma=""):
    """Lo próximo que se detecte de esa cosa vuelve a entrar como `nuevo`. -> (ok, mensaje)."""
    from . import almacen
    n = almacen.permitido_quitar(str(regla), str(firma or ""))
    _cargar_permitidos(forzar=True)
    que = f"{regla} · {firma}" if firma else f"{regla} (la regla entera)"
    if not n:
        return False, f"{que} no estaba permitido"
    almacen.at_accion(admin, "quitar_permiso", None, None, None, que)
    log("TRAMP", f"  ✗ {admin} le QUITÓ el permiso a {que}")
    return True, f"ya no está permitido: {que}"


def permitidos():
    from . import almacen
    return almacen.permitidos_todos()


def descartar(admin, evento=None, cuenta=None, nota=None):
    """Falso positivo: el evento (o TODO lo abierto de la cuenta) queda descartado y sus pendientes de la tanda se
    perdonan (no suman falta)."""
    from . import almacen
    if evento:
        ev = _cuenta_de_evento(evento)
        if not ev:
            return False, "no existe ese evento"
        cuenta = ev.get("cuenta")
        evs = [evento]
        pendientes = [ev["pendiente"]] if ev.get("pendiente") else []
    elif cuenta:
        abiertos = [e for e in almacen.ev_listar({"cuenta": cuenta}, 2000) if e["estado"] in ("nuevo", "revisado", "confirmado")]
        evs = [e["evento"] for e in abiertos]
        pendientes = [e["pendiente"] for e in abiertos if e.get("pendiente")]
        pendientes += [f["id"] for f in almacen.antitrampa_pendientes(0) if f.get("cuenta") == cuenta]
    else:
        return False, "falta el evento o la cuenta"
    n = almacen.ev_marcar(eventos=evs, estado="descartado", por=admin, nota=nota) if evs else 0
    p = almacen.antitrampa_resolver(sorted(set(pendientes)), "perdonada", admin) if pendientes else 0
    almacen.at_accion(admin, "descartar", cuenta, None, evento, f"{n} evento(s), {p} pendiente(s) perdonado(s). {nota or ''}")
    return True, f"descartado: {n} evento(s), {p} pendiente(s) de la tanda perdonado(s)"


def advertir(admin, cuenta, texto=None, evento=None):
    """Un aviso al jugador (si está conectado) y queda anotado. Texto genérico: sin detalles técnicos."""
    from . import almacen
    from .salas import avisar_a_uno
    texto = (texto or AVISO_AL_JUGADOR).strip()[:200]
    conns = _conexiones_de_cuenta(cuenta)
    for c in conns:
        try:
            avisar_a_uno(c, texto)
        except Exception as e:                                   # noqa: BLE001
            log("TRAMP", f"  ⚠ no pude advertir a {cuenta!r}: {e!r}")
    almacen.at_accion(admin, "advertir", cuenta, None, evento, f"{texto} (conectado: {bool(conns)})")
    if evento:
        almacen.ev_marcar(eventos=[evento], estado="confirmado", por=admin, nota="advertido")
    return True, "advertencia enviada" if conns else "advertencia anotada (no está conectado: la verá en el registro)"


def _echar(cuenta, motivo):
    from . import antitrampa
    for c in _conexiones_de_cuenta(cuenta):
        antitrampa.cerrar_conexion(c, motivo)


def suspender(admin, cuenta, horas, motivo="", evento=None):
    from . import almacen
    try:
        horas = float(horas)
    except (TypeError, ValueError):
        return False, "horas inválidas"
    if not (0 < horas <= 24 * 365):
        return False, "entre 1 hora y un año"
    if not almacen.cuenta_estado(cuenta):
        return False, f"no existe la cuenta {cuenta!r}"
    hasta = almacen.suspender_cuenta(cuenta, horas, motivo, admin)
    _echar(cuenta, f"suspendida hasta {hasta}")
    almacen.at_accion(admin, "suspender", cuenta, None, evento, f"{horas:g} h, hasta {hasta}. {motivo}")
    if evento:
        almacen.ev_marcar(eventos=[evento], estado="sancionado", por=admin, nota=f"suspendida {horas:g} h")
    return True, f"suspendida hasta {hasta}"


def levantar(admin, cuenta):
    from . import almacen
    ok = almacen.levantar_suspension(cuenta)
    almacen.at_accion(admin, "levantar_suspension", cuenta, None, None, "")
    return ok, "suspensión levantada" if ok else "no estaba suspendida"


def banear(admin, cuenta, motivo="", evento=None):
    """Baneo MANUAL permanente (`BANNED:`, el mismo de siempre: todo login lo rechaza)."""
    from . import almacen
    if not almacen.cuenta_estado(cuenta):
        return False, f"no existe la cuenta {cuenta!r}"
    cambio = almacen.banear_cuenta(cuenta)
    _echar(cuenta, "baneada")
    almacen.at_accion(admin, "banear", cuenta, None, evento, motivo)
    if evento:
        almacen.ev_marcar(eventos=[evento], estado="sancionado", por=admin, nota="baneada")
    return True, "cuenta baneada" if cambio else "ya estaba baneada"


def desbanear(admin, cuenta):
    from . import almacen
    ok = almacen.desbanear_cuenta(cuenta)
    almacen.at_accion(admin, "desbanear", cuenta, None, None, "")
    return ok, "baneo levantado" if ok else "no estaba baneada"


def categorias():
    return dict(ANTITRAMPA_CATEGORIAS)
