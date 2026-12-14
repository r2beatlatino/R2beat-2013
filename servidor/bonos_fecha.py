# -*- coding: utf-8 -*-
"""bonos_fecha — bonos POR FECHA que le dan a TODOS los de la sala una EXP y un RCoin AL AZAR en cada carrera.

★ 14-dic, Hysteria (con la imagen «Bono Año Nuevo»): «para el 31 de diciembre … que empiece a las 4 p.m. y termine el
  1 de enero 2027 a las 12 de la noche … el bono da de 1mil a 3mil de exp a lo random y rcoin de 100 a 400 (random)
  … para todos los jugadores de una sala».

CÓMO ANDA
  · La lista está en `ajustes.BONOS_FECHA`: nombre, desde / hasta (hora de Perú, como el Bonus Time; `hasta` no entra),
    el rango de EXP y el de RCoin, y los dos renglones del cartel (`tipo_exp` / `tipo_rcoin`).
  · Al terminar cada carrera, a CADA jugador que llegó (los NPC no; el que no llegó tampoco) se le sortea su propia EXP y
    su propio RCoin dentro del rango (`repartir`). Se suma A LA FILA, la misma que se cobra (ver
    `lobby_carrera.aplicar_rates_de_evento`): pantalla y saldo iguales. Va DESPUÉS del x2: el bono es el que es, el
    Bonus Time no lo dobla.
  · En la misión cooperativa no se paga RCoin (es la regla del server para la misión): ahí sólo la EXP.
  · En el cartel del resultado sale aparte, con su propio renglón (`renglones`): 119 = columna EXP, 120 = columna RCoin
    (`bonus.xml`, Image 5 frame 2 = el recorte «Bono Pista» de `04_3_KR`, que ningún otro bono del server manda). El
    pak `rnr_ui_lt_bonus_time.pak` (`herramientas/bonus_time/armar_paks.py`) cambia ese recorte por la imagen del bono.
    Ningún cobro suma esos tipos: se paga una vez, por la fila.
  · Avisos como los del Bonus Time, con el mismo reloj (`horario_bonus`): 10 min antes, al empezar (cartel «SERVIDOR»
    + línea en color), cada 15 min cuánto falta, al terminar, y al que entra al juego con uno andando.
"""
import random
import threading
import time
from datetime import datetime

from .registro import log

_CACHE = {}
_CERROJO = threading.Lock()
_ULTIMO = {}                  # nombre -> True / False: lo que se avisó la última vez (falta = todavía nada)
_PREVIO = set()               # (nombre, desde) del «En 10 minutos…» ya dicho
_RECORDAR = {}                # nombre -> cuándo se dijo por última vez «sigue…»
_MESES = ("ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic")


def validar(e):
    """Una entrada de `BONOS_FECHA` -> (desde, hasta, entrada) o ValueError con qué está mal."""
    n = e.get("nombre") or "?"
    try:
        desde = datetime.strptime(e["desde"], "%Y-%m-%d %H:%M")
        hasta = datetime.strptime(e["hasta"], "%Y-%m-%d %H:%M")
    except (KeyError, TypeError, ValueError):
        raise ValueError(f"{n}: las fechas van como \"2026-12-31 16:00\"")
    if not desde < hasta:
        raise ValueError(f"{n}: «desde» tiene que ser antes que «hasta»")
    for k in ("exp", "rcoin"):
        a, b = e.get(k) or (0, 0)
        if not (isinstance(a, int) and isinstance(b, int) and 0 <= a <= b <= 0xFFFF):
            raise ValueError(f"{n}: «{k}» va como (mínimo, máximo), de 0 a 65535")
    for k in ("tipo_exp", "tipo_rcoin"):
        if not isinstance(e.get(k), int):
            raise ValueError(f"{n}: falta «{k}» (el renglón de bonus.xml)")
    return desde, hasta, e


def lista():
    """`ajustes.BONOS_FECHA` con las fechas ya leídas: [(desde, hasta, entrada), …] (hora de Perú, sin zona)."""
    from .ajustes import BONOS_FECHA
    clave = id(BONOS_FECHA), len(BONOS_FECHA)
    with _CERROJO:
        if _CACHE.get("clave") != clave:
            _CACHE["l"] = [validar(e) for e in BONOS_FECHA]
            _CACHE["clave"] = clave
        return _CACHE["l"]


def _peru(ahora=None):
    from .horario_bonus import hora_peru
    return hora_peru(ahora).replace(tzinfo=None)


def vigente(ahora=None):
    """La entrada que manda ahora, o None."""
    t = _peru(ahora)
    for desde, hasta, e in lista():
        if desde <= t < hasta:
            return e
    return None


def _fin(nombre):
    for _d, hasta, e in lista():
        if e["nombre"] == nombre:
            return hasta
    return None


def repartir(filas, ahora=None, azar=random, mision=False):
    """A cada jugador que LLEGÓ, su EXP y su RCoin al azar. **Modifica las filas en el lugar** (como
    `aplicar_rates_de_evento`: son las mismas que se cobran). En la misión (`mision`) no hay RCoin. -> [fila, …]."""
    e = vigente(ahora)
    if not e:
        return []
    dieron = []
    for r in filas:
        if r.get("fallo") or not r.get("usn"):                  # el que no llegó y los NPC (usn None), no
            continue
        xp = azar.randint(*e["exp"])
        rc = 0 if mision else azar.randint(*e["rcoin"])
        r["exp"] = int(r.get("exp") or 0) + xp
        r["coin"] = int(r.get("coin") or 0) + rc
        r.setdefault("bonos_fecha", []).append((e["nombre"], xp, rc, e["tipo_exp"], e["tipo_rcoin"]))
        dieron.append(r)
        log("LOBBY", f"  🎆 {e['nombre']}: +{xp} EXP +{rc} RCoin a usn={r.get('usn')}")
    return dieron


def renglones(fila):
    """-> (EXP a restar de la columna, RCoin a restar de la columna, [(bonustype, valor), …]) para el cartel."""
    xp = rc = 0
    out = []
    for _n, x, c, t_exp, t_rc in fila.get("bonos_fecha") or []:
        xp, rc = xp + x, rc + c
        if x:
            out.append((t_exp, min(x, 0xFFFF)))
        if c:
            out.append((t_rc, min(c, 0xFFFF)))
    return xp, rc, out


# ── los textos ────────────────────────────────────────────────────────────────────────────────────────────────────────
def _miles(n):
    return f"{int(n):,}".replace(",", ".")


def _rango(a, b):
    return _miles(a) if a == b else f"{_miles(a)} a {_miles(b)}"


def lo_que_da(e):
    """«de 1.000 a 3.000 EXP y de 100 a 400 RCoin»."""
    partes = [f"de {_rango(*e[k])} {n}" if e[k][0] != e[k][1] else f"{_miles(e[k][0])} {n}"
              for k, n in (("exp", "EXP"), ("rcoin", "RCoin")) if e[k][1] > 0]
    return " y ".join(partes)


def _cuando(dt):
    """«el 31-dic a las 16:00» · la medianoche: «la medianoche del 1-ene»."""
    if dt.hour == 0 and dt.minute == 0:
        from datetime import timedelta
        d = dt - timedelta(days=1)
        return f"la medianoche del {d.day}-{_MESES[d.month - 1]}"
    return f"el {dt.day}-{_MESES[dt.month - 1]} a las {dt:%H:%M}"


def _falta(seg):
    m = max(1, int(round(seg / 60)))
    h, m = divmod(m, 60)
    return f"{m} min" if not h else f"{h} h" + (f" {m} min" if m else "")


def texto_empezo(e):
    return (f"¡Empezó el {e['nombre']}! En cada carrera, TODOS los que llegan ganan al azar {lo_que_da(e)} "
            f"(hasta {_cuando(_fin(e['nombre']))})")


# ── el reloj (lo llama el de `horario_bonus`, cada `CADA_SEG`) ────────────────────────────────────────────────────────
def vuelta(ahora=None, avisar=True):
    """Una mirada del reloj. -> (los que empezaron, los que terminaron): [nombre, …]."""
    from .ajustes import BONOS_FECHA_CARTEL, BONOS_FECHA_COLOR, HORARIO_BONUS_AVISO_ANTES_MIN
    from .horario_bonus import _difundir
    t0 = time.time() if ahora is None else ahora
    t = _peru(t0)
    act = vigente(t0)
    empezo, termino = [], []
    for desde, hasta, e in lista():
        n = e["nombre"]
        esta = act is e
        if esta and _ULTIMO.get(n) is not True:
            empezo.append(n)
            _RECORDAR[n] = t0
            if avisar:
                txt = texto_empezo(e)
                log("LOBBY", f"  🎆 BONO POR FECHA: {txt}")
                _difundir(txt, f"¡{n} activo!" if BONOS_FECHA_CARTEL else None, color=BONOS_FECHA_COLOR)
        elif not esta and _ULTIMO.get(n) is True:
            termino.append(n)
            _RECORDAR.pop(n, None)
            if avisar:
                txt = f"Terminó el {n}. ¡Gracias por jugar!"
                log("LOBBY", f"  🎆 BONO POR FECHA: {txt}")
                _difundir(txt, None, color=BONOS_FECHA_COLOR)
        _ULTIMO[n] = esta
        antes = int(HORARIO_BONUS_AVISO_ANTES_MIN or 0)
        falta = (desde - t).total_seconds()
        if avisar and antes > 0 and 0 < falta <= antes * 60 and (n, desde) not in _PREVIO:
            _PREVIO.add((n, desde))
            mins = max(1, int(round(falta / 60)))
            txt = (f"En {mins} minuto{'s' if mins != 1 else ''} empieza el {n}: en cada carrera, todos los que "
                   f"llegan ganan al azar {lo_que_da(e)} (desde {_cuando(desde)} hasta {_cuando(hasta)})")
            log("LOBBY", f"  🎆 BONO POR FECHA, aviso previo: {txt}")
            _difundir(txt, f"¡{n} en {mins} minuto{'s' if mins != 1 else ''}!" if BONOS_FECHA_CARTEL else None,
                      color=BONOS_FECHA_COLOR)
        if avisar and esta and n not in empezo:
            _recordatorio(t0, t, hasta, e)
    return empezo, termino


def _recordatorio(t0, t, hasta, e):
    """Mientras dura, cada `HORARIO_BONUS_RECORDAR_MIN` minutos: «¡Sigue el Bono Año Nuevo! … · faltan 5 h 15 min»."""
    from .ajustes import BONOS_FECHA_COLOR, HORARIO_BONUS_RECORDAR_MIN
    from .horario_bonus import _difundir
    cada = int(HORARIO_BONUS_RECORDAR_MIN or 0)
    n = e["nombre"]
    if cada <= 0:
        return False
    if _RECORDAR.get(n) is None:                 # ya andaba cuando arrancó el server: cuenta desde ahora
        _RECORDAR[n] = t0
        return False
    if t0 - _RECORDAR[n] < cada * 60:
        return False
    _RECORDAR[n] = t0
    txt = (f"¡Sigue el {n}! Todos los que llegan ganan al azar {lo_que_da(e)} en cada carrera · faltan "
           f"{_falta((hasta - t).total_seconds())} para que termine ({_cuando(hasta)})")
    log("LOBBY", f"  🎆 BONO POR FECHA, recordatorio: {txt}")
    _difundir(txt, None, color=BONOS_FECHA_COLOR)
    return True


def al_entrar(st, ahora=None):
    """Al entrar al juego con uno andando: se lo dice sólo a ése."""
    from .ajustes import BONOS_FECHA_COLOR
    from .salas import avisar_a_uno
    e = vigente(ahora)
    if not e:
        return False
    txt = (f"{e['nombre']} en curso: en cada carrera, todos los que llegan ganan al azar {lo_que_da(e)} "
           f"(hasta {_cuando(_fin(e['nombre']))})")
    return avisar_a_uno(st, txt, color=BONOS_FECHA_COLOR)


def para_jugador(ahora=None):
    """Para `.bonus`: el que anda ahora, o el próximo en los siguientes 7 días. [línea, …]."""
    t = _peru(ahora)
    e = vigente(ahora)
    if e:
        return [f"{e['nombre']} AHORA: {lo_que_da(e)} para todos los que llegan (hasta {_cuando(_fin(e['nombre']))})"]
    for desde, hasta, e in sorted(lista(), key=lambda x: x[0]):
        if t < desde and (desde - t).days < 7:
            return [f"Próximo: {e['nombre']}, desde {_cuando(desde)} hasta {_cuando(hasta)}: {lo_que_da(e)} "
                    f"para todos los que llegan"]
    return []


def linea_de_carrera(fila):
    """Para la línea del chat al terminar: «¡Bono Año Nuevo! +1.234 EXP · +250 RCoin»."""
    out = []
    for n, x, c, _te, _tr in fila.get("bonos_fecha") or []:
        out.append(f"¡{n}! +{_miles(x)} EXP" + (f" · +{_miles(c)} RCoin" if c else ""))
    return out
