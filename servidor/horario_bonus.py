# -*- coding: utf-8 -*-
"""horario_bonus — el «BONUS TIME» semanal: EXP x2 y RCoin x2 solos, por horario.

★ 03-dic, anonimo03: «un horario automático para toda la semana de eventos x2 de exp y de rcoin», con su planilla
  `Horario_Bonus_Nenos_Bit_final.xlsx` (39 h de EXP x2, 39 h de RCoin x2, 51 h con algún evento). El horario DE FÁBRICA
  está en `ajustes.py` (`HORARIO_BONUS`), en hora de Perú (`HORARIO_BONUS_UTC` = −5, sin horario de verano).
★ 03-dic, anonimo03: «que se cree una ventana para modificar los eventos» → la pestaña «Eventos x2» del tablero
  (`tablero_antitrampa.py`). Lo que se guarda ahí va a la base (tabla `horario_bonus`, una fila) y MANDA sobre el de
  fábrica; «Volver al de fábrica» borra la fila.

CÓMO ANDA
  · Mueve LAS MISMAS perillas que `.rate exp` / `.rate coin` (`ajustes.poner_rate`): nada nuevo en el cobro. Por eso el
    x2 de una sala se sigue multiplicando encima (evento x2 × sala x2 = x4), como con el `.rate` a mano.
  · Un reloj (cada `CADA_SEG`) mira qué franja toca. Sólo toca una perilla cuando LO DEL HORARIO cambia para esa
    perilla: así, un GM que pone `.rate exp 3` en medio de una franja manda hasta que el horario cambie la EXP.
  · Al arrancar el server pone lo que toca en ese momento: un reinicio en medio de una franja sigue con el bonus.
  · Cuando algo cambia, se avisa a todos por el chat («Bonus Time: EXP y RCoin x2» / «Evento EXP x2» / «Terminó…»).
    ★ 05-dic, anonimo03: «Bonus Time» es SÓLO con los dos x2; con uno solo es «evento EXP x2» / «evento RCoin x2»
    (`nombre`, `titulo`), cada uno con su aviso.
  · Apagado (`activo` = False, desde la ventana o `HORARIO_BONUS_ACTIVO`): el horario dice x1 todo el tiempo.
★ 05-dic, anonimo03: «que el servidor dé aviso cuando empiece el x2». La línea gris del chat se perdía. Ahora:
  · al EMPEZAR (o subir) un x2: el CARTEL DE SISTEMA del server («SERVIDOR», no un megáfono del juego), a todos
    (`HORARIO_BONUS_CARTEL`),
    y la línea del chat en color (`HORARIO_BONUS_COLOR`), las dos con hasta qué hora dura;
  · al cambiar o terminar: sólo la línea en color;
  · al ENTRAR al juego con un x2 andando: una línea sólo para ése («Bonus Time en curso…»).
★ 05-dic, anonimo03 eligió de la lista: el aviso ANTES (`HORARIO_BONUS_AVISO_ANTES_MIN`, «En 10 minutos empieza…»),
  la línea al terminar la carrera con lo ganado DE MÁS (`linea_de_carrera`) y `.bonus` para cualquier jugador
  (`para_jugador`: ahora, el próximo y el de hoy).
"""
import json
import threading
import time
from datetime import datetime, timedelta, timezone

from . import almacen
from .registro import log

CADA_SEG = 20
DIAS = ("lunes", "martes", "miercoles", "jueves", "viernes", "sabado", "domingo")
_QUE = {"exp": ("exp",), "rcoin": ("coin",), "coin": ("coin",), "ambos": ("exp", "coin")}
_ULTIMO = {"exp": None, "coin": None}          # lo que el HORARIO puso la última vez (no lo que hay: el GM lo mueve)
_CERROJO = threading.Lock()
_CACHE = {}                                    # "h": el horario vigente ya leído de la base (o de ajustes)
_PREVIO = {"ts": None}                         # el comienzo que ya se avisó «en 10 minutos» (una vez cada uno)
_RECORDAR = {"ts": None}                       # cuándo se dijo por última vez que hay x2 (para el recordatorio)
_hilo = {"vivo": False}

TABLA = """CREATE TABLE IF NOT EXISTS horario_bonus (
    id INTEGER PRIMARY KEY CHECK (id = 1), datos TEXT NOT NULL, por TEXT, cuando TEXT)"""


def _minutos(h):
    """12 → 720 · "12:30" → 750 · 24 / "24:00" → 1440 (la medianoche del final del día)."""
    if isinstance(h, str):
        hh, _, mm = h.partition(":")
        return int(hh) * 60 + int(mm or 0)
    return int(round(float(h) * 60))


def hora_peru(ahora=None):
    from .ajustes import HORARIO_BONUS_UTC
    return datetime.fromtimestamp(time.time() if ahora is None else ahora, tz=timezone.utc) + timedelta(hours=HORARIO_BONUS_UTC)


# ── el horario: el de fábrica (ajustes) o el de la ventana (la base) ──────────────────────────────────────────────────

def de_fabrica():
    from .ajustes import HORARIO_BONUS, HORARIO_BONUS_ACTIVO, HORARIO_BONUS_X
    return {"activo": bool(HORARIO_BONUS_ACTIVO), "x": float(HORARIO_BONUS_X),
            "dias": {d: [list(f[:3]) for f in fs] for d, fs in HORARIO_BONUS.items()}}


def validar(h):
    """Revisa un horario {activo, x, dias}. -> (horario limpio, None) o (None, "qué está mal")."""
    from .ajustes import RATE_MAX
    if not isinstance(h, dict):
        return None, "el horario no es un objeto"
    try:
        x = float(h.get("x", 2.0))
    except (TypeError, ValueError):
        return None, "el multiplicador no es un número"
    if not 1.0 <= x <= RATE_MAX:
        return None, f"el multiplicador va de x1 a x{RATE_MAX:g}"
    dias = h.get("dias")
    if not isinstance(dias, dict):
        return None, "faltan los días"
    limpio = {}
    for dia, franjas in dias.items():
        if dia not in DIAS:
            return None, f"día desconocido {dia!r} (van sin tilde: {', '.join(DIAS)})"
        if not isinstance(franjas, (list, tuple)):
            return None, f"{dia}: las franjas no son una lista"
        fs = []
        for f in franjas:
            if not isinstance(f, (list, tuple)) or len(f) < 3:
                return None, f"{dia}: una franja es (desde, hasta, qué)"
            try:
                a, b = _minutos(f[0]), _minutos(f[1])
            except (TypeError, ValueError):
                return None, f"{dia}: hora inválida en {list(f)!r}"
            if not 0 <= a < b <= 1440:
                return None, f"{dia}: la franja {f[0]}–{f[1]} no va de 0 a 24 o termina antes de empezar"
            if f[2] not in ("exp", "rcoin", "ambos"):
                return None, f"{dia}: {f[2]!r} no es exp / rcoin / ambos"
            fs.append((a, b, f[2], [f[0], f[1], f[2]]))
        fs.sort()
        for p, q in zip(fs, fs[1:]):
            if q[0] < p[1]:
                return None, f"{dia}: las franjas {p[3][0]}–{p[3][1]} y {q[3][0]}–{q[3][1]} se pisan"
        limpio[dia] = [f[3] for f in fs]
    for d in DIAS:
        limpio.setdefault(d, [])
    return {"activo": bool(h.get("activo", True)), "x": x, "dias": limpio}, None


def _leer_base():
    with almacen._lock:
        c = almacen.conectar()
        c.execute(TABLA)
        f = c.execute("SELECT datos, por, cuando FROM horario_bonus WHERE id = 1").fetchone()
    if not f:
        return None
    try:
        h, err = validar(json.loads(f["datos"]))
    except ValueError:
        h, err = None, "JSON roto"
    if err:
        log("LOBBY", f"  ⚠ horario bonus: el de la base no vale ({err}): uso el de fábrica")
        return None
    return {**h, "por": f["por"], "cuando": f["cuando"]}


def horario():
    """El horario vigente: {activo, x, dias, de_fabrica, por, cuando}."""
    h = _CACHE.get("h")
    if h is None:
        b = _leer_base()
        h = b if b else {**de_fabrica(), "por": None, "cuando": None}
        h["de_fabrica"] = not b
        _CACHE["h"] = h
    return h


def guardar(datos, admin):
    """Lo que manda la ventana. -> (ok, mensaje). Guarda, lo anota en las acciones del tablero y lo aplica YA."""
    h, err = validar(datos)
    if err:
        return False, err
    with almacen._lock:
        c = almacen.conectar()
        c.execute(TABLA)
        c.execute("INSERT OR REPLACE INTO horario_bonus (id, datos, por, cuando) "
                  "VALUES (1, ?, ?, datetime('now', 'localtime'))", (json.dumps(h, ensure_ascii=False), str(admin)))
        c.commit()
    _CACHE.clear()
    e, co, a = horas_semanales()
    resumen_txt = (f"{'activo' if h['activo'] else 'APAGADO'} · x{h['x']:g} · EXP {e:g} h · RCoin {co:g} h · "
                   f"con evento {a:g} h por semana")
    almacen.at_accion(admin, "horario_bonus", detalle=resumen_txt)
    log("LOBBY", f"  🎉 HORARIO BONUS guardado por {admin}: {resumen_txt}")
    vuelta()
    return True, "guardado: " + resumen_txt


def restablecer(admin):
    """«Volver al de fábrica»: borra lo de la ventana."""
    with almacen._lock:
        c = almacen.conectar()
        c.execute(TABLA)
        c.execute("DELETE FROM horario_bonus WHERE id = 1")
        c.commit()
    _CACHE.clear()
    almacen.at_accion(admin, "horario_bonus", detalle="volvió al horario de fábrica (ajustes.py)")
    log("LOBBY", f"  🎉 HORARIO BONUS: {admin} volvió al de fábrica")
    vuelta()
    return True, "volvió al horario de fábrica"


# ── el reloj ──────────────────────────────────────────────────────────────────────────────────────────────────────────

class Toca(dict):
    """{"exp": x, "coin": x} y, si es un evento POR FECHA (`HORARIO_ESPECIALES`), cuál (`.especial` = su entrada).
    ⚠ Dos `Toca` son iguales sólo si también es el mismo especial: así el reloj ve el cambio aunque el x sea igual."""
    especial = None

    def __eq__(self, otro):
        return dict.__eq__(self, otro) and getattr(self, "especial", None) == getattr(otro, "especial", None)

    def __ne__(self, otro):
        return not self.__eq__(otro)

    __hash__ = None


_ESP_CACHE = {}
_ESP_AHORA = {"e": None}                       # el especial que puso el reloj la última vez (lo lee el cartel del resultado)


def especial_vigente():
    """El evento por fecha que el reloj PUSO en las perillas (no el del reloj de pared): el cartel del resultado dice lo
    mismo que se está cobrando. None si no hay."""
    return _ESP_AHORA["e"]


def especiales():
    """`ajustes.HORARIO_ESPECIALES` con las fechas ya leídas: [(desde, hasta, entrada), …] (hora de Perú, sin zona)."""
    from .ajustes import HORARIO_ESPECIALES
    clave = id(HORARIO_ESPECIALES), len(HORARIO_ESPECIALES)
    if _ESP_CACHE.get("clave") != clave:
        _ESP_CACHE["clave"] = clave
        _ESP_CACHE["lista"] = [(datetime.strptime(e["desde"], "%Y-%m-%d %H:%M"),
                                datetime.strptime(e["hasta"], "%Y-%m-%d %H:%M"), e) for e in HORARIO_ESPECIALES]
    return _ESP_CACHE["lista"]


def especial_en(ahora=None):
    """La entrada de `HORARIO_ESPECIALES` que manda ahora, o None. (★ 05-dic, anonimo03: el Bono Navidad.)"""
    t = hora_peru(ahora).replace(tzinfo=None)
    for desde, hasta_, e in especiales():
        if desde <= t < hasta_:
            return e
    return None


def que_toca(ahora=None):
    """{"exp": x, "coin": x} según el horario, en este momento (1.0 = normal).
    ★ 05-dic: un evento POR FECHA (`HORARIO_ESPECIALES`, el Bono Navidad) MANDA sobre el semanal mientras dura (no se
      multiplican) y anda aunque el semanal esté apagado."""
    r = Toca(exp=1.0, coin=1.0)
    e = especial_en(ahora)
    if e:
        for k in _QUE[e["que"]]:
            r[k] = float(e["x"])
        r.especial = e
        return r
    h = horario()
    if not h["activo"]:
        return r
    t = hora_peru(ahora)
    m = t.hour * 60 + t.minute
    for desde, hasta, que in h["dias"].get(DIAS[t.weekday()], ()):
        if _minutos(desde) <= m < _minutos(hasta):
            for k in _QUE[que]:
                r[k] = float(h["x"])
    return r


def nombre(r):
    """★ 05-dic, anonimo03 (con su planilla): «bonus time todo x2 exp y rcoin x2 · exp: que es exp x2 · rcoin: que es Rcoins
    x2 · cada uno tiene que tener su aviso». ⇒ «Bonus Time» SÓLO con los dos; con uno solo, «evento EXP x2» /
    «evento RCoin x2». None si no hay ninguno arriba de x1. Un evento por fecha, su nombre («Bono Navidad»)."""
    esp = getattr(r, "especial", None)
    if esp:
        return esp["nombre"]
    e, c = r["exp"] > 1.0, r["coin"] > 1.0
    if e and c:
        return "Bonus Time"
    if e:
        return f"evento EXP x{r['exp']:g}"
    if c:
        return f"evento RCoin x{r['coin']:g}"
    return None


def en_cartel(r):
    """★ 05-dic, anonimo03: «en el baner seria bono exp x2 activa». El nombre CORTO del cartel «SERVIDOR»:
    «Bonus Time» (los dos) · «Bono EXP x2» · «Bono RCoin x2»."""
    n = nombre(r)
    if n == "Bonus Time" or getattr(r, "especial", None):
        return n
    if n:
        return "Bono " + n[len("evento "):]
    return "Bono " + lo_que_hay(r)


def titulo(r):
    """«Bonus Time: EXP y RCoin x2» · «Evento EXP x2» · «Evento RCoin x2»."""
    n = nombre(r)
    if n == "Bonus Time" or getattr(r, "especial", None):
        return f"{n}: {lo_que_hay(r)}"
    if n:
        return n[0].upper() + n[1:]
    return "Evento: " + " · ".join(f"{n} x{r[k]:g}" if r[k] != 1.0 else f"{n} normal"     # (un .rate < 1 a mano)
                                   for k, n in (("exp", "EXP"), ("coin", "RCoin")))


def texto(r, antes=None):
    """La línea del chat para lo que toca (`antes`: lo que había, para decir qué terminó)."""
    na = nombre(antes) if antes else None
    if r["exp"] == 1.0 and r["coin"] == 1.0:
        return f"Terminó el {na or 'evento x2'}: EXP y RCoin vuelven a lo normal"
    if na and na != nombre(r):
        return f"Terminó el {na} · ahora: {titulo(r)}"
    return titulo(r)


def proximo_cambio(ahora=None, max_min=2 * 1440):
    """(timestamp, lo que toca desde ahí) del próximo cambio en `max_min` minutos, o (None, None)."""
    t0 = time.time() if ahora is None else ahora
    r = que_toca(t0)
    base = t0 - (t0 % 60)          # ★ 05-dic: al minuto JUSTO. Con `- .second` quedaban los decimales de time.time() y
    #   el «próximo cambio» daba otro número en cada vuelta ⇒ el «En 10 minutos empieza…» salía cada 20 s.
    for m in range(1, int(max_min) + 1):
        n = que_toca(base + 60 * m)
        if n != r:
            return base + 60 * m, n
    return None, None


def _cuando(ts, desde=None):
    """«12:00», o «12:00 del 25/12» si es OTRO día (salvo la medianoche justa: «hasta las 00:00» se entiende)."""
    t, t0 = hora_peru(ts), hora_peru(desde)
    if t.date() != t0.date() and (t.hour, t.minute) != (0, 0):
        return f"{t:%H:%M} del {t:%d/%m}"
    return f"{t:%H:%M}"


def hasta(ahora=None):
    """«HH:MM» (Perú) en que cambia lo que toca ahora (con el día si es otro), o None si no cambia en 2 días."""
    ts, _n = proximo_cambio(ahora)
    return _cuando(ts, ahora) if ts else None


def _aviso_previo(t0, r):
    """«En 10 minutos empieza…»: una vez por cada comienzo (o subida) que viene."""
    from .ajustes import HORARIO_BONUS_AVISO_ANTES_MIN, HORARIO_BONUS_CARTEL
    antes = int(HORARIO_BONUS_AVISO_ANTES_MIN or 0)
    if antes <= 0:
        return None
    ts, n = proximo_cambio(t0, antes)
    if not ts or not any(n[k] > r[k] for k in r) or _PREVIO["ts"] == ts:
        return None
    _PREVIO["ts"] = ts
    mins = max(1, int(round((ts - t0) / 60)))
    fin = hasta(ts)
    que = (f"el {nombre(n)}: {lo_que_hay(n)}" if nombre(n) == "Bonus Time" or getattr(n, "especial", None)
           else f"el {nombre(n) or lo_que_hay(n)}")
    txt = (f"En {mins} minuto{'s' if mins != 1 else ''} empieza {que} "
           f"(de {hora_peru(ts):%H:%M}" + (f" a {fin})" if fin else ")"))
    log("LOBBY", f"  🎉 HORARIO BONUS, aviso previo: {txt}")
    _difundir(txt, f"¡{en_cartel(n)} en {mins} minuto{'s' if mins != 1 else ''}!" if HORARIO_BONUS_CARTEL else None)
    return txt


def lo_que_hay(r):
    """Sólo lo que está en x: «EXP y RCoin x2» · «RCoin x2» · «EXP x3 y RCoin x2»."""
    act = [(n, r[k]) for k, n in (("exp", "EXP"), ("coin", "RCoin")) if r[k] != 1.0]
    if len(act) == 2 and act[0][1] == act[1][1]:
        return f"EXP y RCoin x{act[0][1]:g}"
    return " y ".join(f"{n} x{v:g}" for n, v in act)


def linea(r, ahora=None, antes=None):
    """La línea del chat: `texto` y, si hay bonus, hasta cuándo."""
    h = hasta(ahora) if (r["exp"] != 1.0 or r["coin"] != 1.0) else None
    return texto(r, antes) + (f" (hasta las {h})" if h else "")


def _difundir(texto_chat, cartel=None, color=None):
    """La línea en color (`color`, o `HORARIO_BONUS_COLOR`) a todos y, si `cartel`, el cartel de sistema del server. -> a cuántos llegó."""
    from .ajustes import HORARIO_BONUS_CARTEL_ITEM, HORARIO_BONUS_CARTEL_TITULO, HORARIO_BONUS_COLOR
    from .salas import CONEXIONES, avisar_a_uno
    pk = None
    if cartel:
        from .lobby_social import _s2c_cartel_megafono
        pk = _s2c_cartel_megafono(HORARIO_BONUS_CARTEL_ITEM, HORARIO_BONUS_CARTEL_TITULO, cartel)   # mismo molde
    n = 0
    for c in list(CONEXIONES.values()):
        if c is None or getattr(c, "cerrado", False):
            continue
        n += bool(avisar_a_uno(c, texto_chat, color=HORARIO_BONUS_COLOR if color is None else color))
        if pk is not None:
            try:
                c.send_ff55(0x40, pk, name=f"FF40/0x12 cartel de sistema (Bonus Time): {cartel[:40]!r}")
            except Exception as e:                                         # noqa: BLE001
                log("LOBBY", f"  ⚠ horario bonus, cartel: {e!r}")
    return n


def vuelta(ahora=None, avisar=True):
    """Una mirada del reloj. Devuelve las perillas que movió ({} si nada cambió)."""
    from .ajustes import HORARIO_BONUS_CARTEL, poner_rate
    r = que_toca(ahora)
    with _CERROJO:
        _esp_antes = _ESP_AHORA["e"]
        _ESP_AHORA["e"] = r.especial
        antes = Toca({k: (1.0 if v is None else v) for k, v in _ULTIMO.items()})
        antes.especial = _esp_antes
        movidas = {k: v for k, v in r.items() if _ULTIMO[k] != v}
        primera = all(v is None for v in _ULTIMO.values())
        for k, v in movidas.items():
            poner_rate(k, v)
            _ULTIMO[k] = v
    if movidas or (r.especial or None) is not (_esp_antes or None):   # (un especial con el mismo x también se avisa)
        log("LOBBY", f"  🎉 HORARIO BONUS: {texto(r, antes)}  ({hora_peru(ahora):%a %H:%M} Perú)")
        # al arrancar sin bonus no se dice nada: «terminó» sin haber empezado confunde
        if avisar and not (primera and r["exp"] == 1.0 and r["coin"] == 1.0):
            sube = any(r[k] > antes[k] for k in r)                         # empieza (o sube) un x2: el cartel
            cartel = None
            if sube and HORARIO_BONUS_CARTEL:
                cartel = f"¡{en_cartel(r)} activo!"                    # ★ «bono exp x2 activa» (la hora va en el chat)
            _difundir(linea(r, ahora, antes), cartel)
            _RECORDAR["ts"] = time.time() if ahora is None else ahora
    if avisar:
        t0 = time.time() if ahora is None else ahora
        _aviso_previo(t0, r)
        _recordatorio(t0, r, ahora)
    return movidas


def _falta(seg):
    """«50 min», «1 h», «1 h 50 min» (al minuto más cercano)."""
    m = max(1, int(round(seg / 60)))
    h, m = divmod(m, 60)
    return f"{m} min" if not h else f"{h} h" + (f" {m} min" if m else "")


def _recordatorio(t0, r, ahora=None):
    """Mientras dura un x2, cada `HORARIO_BONUS_RECORDAR_MIN` minutos: «¡Seguimos en evento x2! … · faltan 50 min para que termine (23:00)».
    Cuenta desde el último anuncio (el de empezar, cambiar o el recordatorio anterior). Sin x2, nada."""
    from .ajustes import HORARIO_BONUS_RECORDAR_CARTEL, HORARIO_BONUS_RECORDAR_COLOR, HORARIO_BONUS_RECORDAR_MIN
    cada = int(HORARIO_BONUS_RECORDAR_MIN or 0)
    if cada <= 0 or not any(v > 1.0 for v in r.values()):
        _RECORDAR["ts"] = None
        return False
    if _RECORDAR["ts"] is None:                     # x2 ya andando sin anuncio (p. ej. el GM): cuenta desde ahora
        _RECORDAR["ts"] = t0
        return False
    if t0 - _RECORDAR["ts"] < cada * 60:
        return False
    _RECORDAR["ts"] = t0
    n = nombre(r)
    txt = (f"¡Seguimos en el {n}! {lo_que_hay(r)}" if n == "Bonus Time" or getattr(r, "especial", None)
           else f"¡Seguimos en el {n}!" if n else f"¡Seguimos en evento x2! {lo_que_hay(r)}")
    ts, n = proximo_cambio(t0)
    if ts:                                          # ★ anonimo03: «falta 60 min o 50 min para acabar el evento x2»
        h, falta = _cuando(ts, t0), _falta(ts - t0)
        if all(v <= 1.0 for v in n.values()):
            txt += f" · faltan {falta} para que termine ({h})"
        else:
            txt += f" · faltan {falta} para el cambio de las {h}"
    _difundir(txt, txt if HORARIO_BONUS_RECORDAR_CARTEL else None, color=HORARIO_BONUS_RECORDAR_COLOR)
    return True


def _miles(n):
    return f"{int(n):,}".replace(",", ".")


def linea_de_carrera(fila, circulo=None):
    """La línea del chat al terminar la carrera: lo que dio DE MÁS el evento (`fila["bonus_ev"]`, lo anota
    `lobby_carrera.aplicar_rates_de_evento`) y la EXP que sumó al círculo. None si no hay nada que decir."""
    partes = []
    ev = fila.get("bonus_ev") or {}
    de_mas = [f"+{_miles(ev[k])} {n}" for k, n in (("exp", "EXP"), ("coin", "RCoin")) if int(ev.get(k) or 0) > 0]
    if de_mas:
        n = ev.get("especial") or nombre({"exp": float(ev.get("x_exp") or 1.0), "coin": float(ev.get("x_coin") or 1.0)})
        partes.append(("Bonus Time" if n == "Bonus Time" else (n[0].upper() + n[1:]) if n else "Evento x2")
                      + ": " + " · ".join(de_mas) + " de más")
    from .bonos_azar import NOMBRE as _NOM_AZAR
    for k, v in fila.get("bonos_azar") or []:               # ★ 05-dic: «Bono Soplón» / «Bono Sapo»
        partes.append(f"¡{_NOM_AZAR[k]}! +{_miles(v)} EXP")
    from .bonos_fecha import linea_de_carrera as _lin_fecha
    partes += _lin_fecha(fila)                              # ★ 14-dic: «¡Bono Año Nuevo! +1.234 EXP · +250 RCoin»
    if circulo and circulo[1] > 0:
        partes.append(f"tu círculo {circulo[0]} +{_miles(circulo[1])} EXP")
    return " · ".join(partes) if partes else None


_DIAS_NOM = ("lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo")


def para_jugador(ahora=None):
    """`.bonus` (cualquier jugador): si hay x2 ahora, el próximo y el horario de hoy."""
    h = horario()
    t0 = time.time() if ahora is None else ahora
    if not h["activo"] and not especial_en(t0):
        out = ["El Bonus Time automático está apagado."]
        try:                                                               # ★ 14-dic: el bono por fecha anda igual
            from . import bonos_fecha
            out += bonos_fecha.para_jugador(t0)
        except Exception as e:                                             # noqa: BLE001
            log("LOBBY", f"  ⚠ bono por fecha (.bonus): {e!r}")
        return out
    r = que_toca(t0)
    out = []
    if r["exp"] != 1.0 or r["coin"] != 1.0:
        fin = hasta(t0)
        n = nombre(r)
        out.append((f"{n} AHORA: {lo_que_hay(r)}" if n == "Bonus Time" or r.especial else f"{titulo(r)} AHORA")
                   + (f" hasta las {fin}" if fin else ""))
    else:
        out.append("Ahora no hay ningún evento x2.")
    # el próximo comienzo (o subida), hasta 7 días adelante
    t, act = t0, r
    for _ in range(40):
        ts, n = proximo_cambio(t, 7 * 1440)
        if not ts:
            break
        if any(n[k] > act[k] for k in n):
            dt, hoy = hora_peru(ts), hora_peru(t0)
            cuando = ("hoy" if dt.date() == hoy.date() else "mañana" if (dt.date() - hoy.date()).days == 1
                      else f"el {_DIAS_NOM[dt.weekday()]}")
            fin = hasta(ts)
            out.append(f"Próximo: {cuando} a las {dt:%H:%M}" + (f" (hasta las {fin})" if fin else "")
                       + f": {titulo(n)}")
            break
        t, act = ts, n
    try:                                                                   # ★ 14-dic: el Bono Año Nuevo
        from . import bonos_fecha
        out += bonos_fecha.para_jugador(t0)
    except Exception as e:                                                 # noqa: BLE001
        log("LOBBY", f"  ⚠ bono por fecha (.bonus): {e!r}")
    hoy = hora_peru(t0)
    fs = h["dias"].get(DIAS[hoy.weekday()], [])
    nom = {"exp": "EXP", "rcoin": "RCoin", "ambos": "EXP y RCoin"}
    if fs:
        out.append(f"Hoy (x{h['x']:g}): " + " · ".join(
            f"{_minutos(a) // 60:02d}-{_minutos(b) // 60:02d} {nom[q]}" for a, b, q in fs))
    return out


def al_entrar(st, ahora=None):
    """Al entrar al juego (`FF03`) con un x2 andando: se lo dice sólo a ése."""
    from .ajustes import HORARIO_BONUS_COLOR
    from .salas import avisar_a_uno
    r = que_toca(ahora)
    if r["exp"] == 1.0 and r["coin"] == 1.0:
        return False
    h = hasta(ahora)
    n = nombre(r)
    txt = (f"{n} en curso: {lo_que_hay(r)}" if n == "Bonus Time" or r.especial else f"{titulo(r)} en curso")
    return avisar_a_uno(st, txt + (f" (hasta las {h})" if h else ""), color=HORARIO_BONUS_COLOR)


def resumen(ahora=None):
    """Para `.rate`: qué dice el horario ahora."""
    if not horario()["activo"]:
        return "horario bonus: apagado"
    r = que_toca(ahora)
    return f"horario bonus ({hora_peru(ahora):%H:%M} Peru): EXP x{r['exp']:g} · RCoin x{r['coin']:g}"


def horas_semanales(h=None):
    """(horas de EXP, horas de RCoin, horas con algo) por semana: para revisar la tabla contra la planilla."""
    h = h or horario()
    exp = coin = algo = 0
    if h["x"] == 1.0:
        return 0, 0, 0
    for dia in DIAS:
        for m in range(0, 1440, 15):
            ks = set()
            for desde, hasta, que in h["dias"].get(dia, ()):
                if _minutos(desde) <= m < _minutos(hasta):
                    ks.update(_QUE[que])
            exp += "exp" in ks
            coin += "coin" in ks
            algo += bool(ks)
    return exp / 4, coin / 4, algo / 4


def estado(ahora=None):
    """Lo que muestra la ventana."""
    h = horario()
    t = hora_peru(ahora)
    e, c, a = horas_semanales(h)
    return {"activo": h["activo"], "x": h["x"], "dias": h["dias"], "de_fabrica": h["de_fabrica"],
            "por": h["por"], "cuando": h["cuando"], "ahora": que_toca(ahora),
            "hora": f"{DIAS[t.weekday()]} {t:%H:%M}", "horas": {"exp": e, "rcoin": c, "evento": a}}


def arrancar():
    from .ajustes import HORARIO_BONUS_UTC
    _h, err = validar(de_fabrica())                                       # un error de tipeo se ve al arrancar
    assert not err, f"HORARIO_BONUS (ajustes.py): {err}"
    vuelta()
    try:
        from . import bonos_azar
        bonos_azar.vuelta()
    except Exception as e:                                                 # noqa: BLE001
        log("LOBBY", f"  ⚠ bonos al azar: {e!r}")
    try:                                                                   # ★ 14-dic: el Bono Año Nuevo
        from . import bonos_fecha
        for _d, _h, _e in bonos_fecha.lista():                             # un error de tipeo se ve al arrancar
            log("MAIN", f"bono por fecha: {_e['nombre']} {_d:%d-%m-%Y %H:%M} a {_h:%d-%m-%Y %H:%M} (Perú) · "
                        f"{bonos_fecha.lo_que_da(_e)} a cada uno que llega")
        bonos_fecha.vuelta()
    except Exception as e:                                                 # noqa: BLE001
        log("LOBBY", f"  ⚠ bono por fecha: {e!r}")
    if not _hilo["vivo"]:
        _hilo["vivo"] = True

        def _bucle():
            while True:
                time.sleep(CADA_SEG)
                try:
                    vuelta()
                except Exception as e:                                     # noqa: BLE001
                    log("LOBBY", f"  ⚠ horario bonus: {e!r}")
                try:                                                       # ★ 05-dic: Bono Soplón / Bono Sapo
                    from . import bonos_azar
                    bonos_azar.vuelta()
                except Exception as e:                                     # noqa: BLE001
                    log("LOBBY", f"  ⚠ bonos al azar: {e!r}")
                try:                                                       # ★ 14-dic: el Bono Año Nuevo
                    from . import bonos_fecha
                    bonos_fecha.vuelta()
                except Exception as e:                                     # noqa: BLE001
                    log("LOBBY", f"  ⚠ bono por fecha: {e!r}")

        threading.Thread(target=_bucle, daemon=True, name="horario-bonus").start()
    h = horario()
    e, c, a = horas_semanales(h)
    log("MAIN", f"horario bonus: {'activo' if h['activo'] else 'APAGADO'}{' (de fábrica)' if h['de_fabrica'] else ''} · "
                f"UTC{HORARIO_BONUS_UTC:+d} · por semana EXP {e:g} h · RCoin {c:g} h · con evento {a:g} h")
