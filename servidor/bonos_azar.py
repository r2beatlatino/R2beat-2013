# -*- coding: utf-8 -*-
"""bonos_azar — el «Bono Soplón» y el «Bono Sapo»: +EXP a UN jugador al azar de cada carrera, en un horario.

★ 05-dic, anonimo03 (con dos GIF): «bono soplon y bono sapo que te dan 1000 de exp cada uno». Y de cuándo: «eso lo
  activemos desde el panel por ejemplo de 10 a 11 pm y que sea al azar» (los dos igual).

CÓMO ANDA
  · Cada bono tiene: activo, cuánta EXP da, desde / hasta qué hora (de Perú, como el Bonus Time) y qué días.
    Se edita en la pestaña «Eventos x2» del tablero (`tablero_antitrampa.py`); se guarda en la base (tabla `bonos_azar`,
    una fila) y manda sobre lo de fábrica (`ajustes.BONOS_AZAR`, los dos APAGADOS).
  · Al terminar cada carrera, por cada bono que esté en su horario, se sortea UN jugador entre los que llegaron
    (`repartir`). Si alcanza, los dos bonos caen en jugadores distintos. Con menos de `BONOS_AZAR_MIN_JUGADORES`
    que llegaron no hay sorteo (si no, uno solo en una sala se lo llevaría siempre).
  · La EXP se suma A LA FILA (la misma que se cobra, ver `lobby_carrera.aplicar_rates_de_evento`): pantalla y saldo
    iguales. Va DESPUÉS del x2: el bono es fijo, el Bonus Time no lo dobla.
  · En el cartel del resultado sale como renglón, con su GIF (`renglones`): Soplón = bonustype 101, Sapo = 103
    (los recortes «Bonificación de Carácter Nv.2 / Nv.3» de la hoja del gacha, que el pak `rnr_ui_lt_bonus_time.pak`
    cambia por los GIF). Ningún cobro suma esos tipos: se paga una vez, por la fila.
"""
import json
import random
import threading

from . import almacen
from .registro import log

BONOS = ("soplon", "sapo")
NOMBRE = {"soplon": "Bono Soplón", "sapo": "Bono Sapo"}
DIAS = ("lunes", "martes", "miercoles", "jueves", "viernes", "sabado", "domingo")
_CACHE = {}
_CERROJO = threading.Lock()

TABLA = """CREATE TABLE IF NOT EXISTS bonos_azar (
    id INTEGER PRIMARY KEY CHECK (id = 1), datos TEXT NOT NULL, por TEXT, cuando TEXT)"""


def de_fabrica():
    from .ajustes import BONOS_AZAR
    return {k: dict(BONOS_AZAR[k], dias=list(BONOS_AZAR[k]["dias"])) for k in BONOS}


def validar(datos):
    """{soplon: {activo, exp, desde, hasta, dias}, sapo: {...}} -> (limpio, None) o (None, "qué está mal")."""
    if not isinstance(datos, dict):
        return None, "no es un objeto"
    out = {}
    for k in BONOS:
        b = datos.get(k)
        if not isinstance(b, dict):
            return None, f"falta el {NOMBRE[k]}"
        try:
            exp, desde, hasta = int(b.get("exp")), int(b.get("desde")), int(b.get("hasta"))
        except (TypeError, ValueError):
            return None, f"{NOMBRE[k]}: la EXP y las horas tienen que ser números"
        if not 1 <= exp <= 0xFFFF:
            return None, f"{NOMBRE[k]}: la EXP va de 1 a 65535"
        if not 0 <= desde < hasta <= 24:
            return None, f"{NOMBRE[k]}: «desde» tiene que ser antes que «hasta» (0 a 24)"
        dias = b.get("dias")
        if not isinstance(dias, list) or any(d not in DIAS for d in dias):
            return None, f"{NOMBRE[k]}: días inválidos"
        out[k] = {"activo": bool(b.get("activo")), "exp": exp, "desde": desde, "hasta": hasta,
                  "dias": [d for d in DIAS if d in dias]}
    return out, None


def _leer_base():
    with almacen._lock:
        c = almacen.conectar()
        c.execute(TABLA)
        f = c.execute("SELECT datos, por, cuando FROM bonos_azar WHERE id = 1").fetchone()
    if not f:
        return None
    try:
        b, err = validar(json.loads(f["datos"]))
    except ValueError:
        b, err = None, "JSON roto"
    if err:
        log("LOBBY", f"  ⚠ bonos al azar: lo de la base no vale ({err}): uso lo de fábrica")
        return None
    return b, f["por"], f["cuando"]


def config():
    """La vigente: {soplon: {...}, sapo: {...}, de_fabrica, por, cuando}."""
    with _CERROJO:
        c = _CACHE.get("c")
        if c is None:
            b = _leer_base()
            c = ({**b[0], "de_fabrica": False, "por": b[1], "cuando": b[2]} if b
                 else {**de_fabrica(), "de_fabrica": True, "por": None, "cuando": None})
            _CACHE["c"] = c
        return c


def _resumen(c):
    return " · ".join(f"{NOMBRE[k]} {'activo' if c[k]['activo'] else 'apagado'} +{c[k]['exp']} EXP "
                      f"{c[k]['desde']:02d}-{c[k]['hasta']:02d} h ({len(c[k]['dias'])} días)" for k in BONOS)


def guardar(datos, admin):
    b, err = validar(datos)
    if err:
        return False, err
    with almacen._lock:
        c = almacen.conectar()
        c.execute(TABLA)
        c.execute("INSERT OR REPLACE INTO bonos_azar (id, datos, por, cuando) "
                  "VALUES (1, ?, ?, datetime('now', 'localtime'))", (json.dumps(b, ensure_ascii=False), str(admin)))
        c.commit()
    _CACHE.clear()
    txt = _resumen(b)
    almacen.at_accion(admin, "bonos_azar", detalle=txt)
    log("LOBBY", f"  🎲 BONOS AL AZAR guardados por {admin}: {txt}")
    try:
        vuelta()                       # ★ prendido (o apagado) desde el panel en su horario: se avisa YA
    except Exception as e:                                             # noqa: BLE001
        log("LOBBY", f"  ⚠ bonos al azar, aviso al guardar: {e!r}")
    return True, "guardado: " + txt


def restablecer(admin):
    with almacen._lock:
        c = almacen.conectar()
        c.execute(TABLA)
        c.execute("DELETE FROM bonos_azar WHERE id = 1")
        c.commit()
    _CACHE.clear()
    almacen.at_accion(admin, "bonos_azar", detalle="volvió a lo de fábrica (ajustes.py)")
    try:
        vuelta()
    except Exception as e:                                             # noqa: BLE001
        log("LOBBY", f"  ⚠ bonos al azar, aviso al restablecer: {e!r}")
    return True, "volvió a lo de fábrica"


def activos(ahora=None):
    """Los bonos que tocan AHORA (hora de Perú): [clave, …]."""
    from .horario_bonus import hora_peru
    t = hora_peru(ahora)
    c = config()
    return [k for k in BONOS if c[k]["activo"] and DIAS[t.weekday()] in c[k]["dias"]
            and c[k]["desde"] * 60 <= t.hour * 60 + t.minute < c[k]["hasta"] * 60]


def estado(ahora=None):
    return {**config(), "ahora": activos(ahora)}


def repartir(filas, ahora=None, azar=random):
    """Sortea cada bono activo entre los que LLEGARON y le suma la EXP a la fila. **Modifica las filas en el lugar**
    (como `aplicar_rates_de_evento`: son las mismas que se cobran). -> [(clave, fila), …]."""
    from .ajustes import BONOS_AZAR_MIN_JUGADORES
    # ★ 05-dic: sólo los JUGADORES de verdad. Los NPC entran a las filas con `usn: None` (el cartel del cooperativo,
    #   los NPC que corren): contarlos dejaba que uno solo con un NPC cumpliera el mínimo y se lo llevara siempre.
    llegaron = [r for r in filas if not r.get("fallo") and r.get("usn")]
    if len(llegaron) < max(1, BONOS_AZAR_MIN_JUGADORES):
        return []
    c = config()
    ganadores, ya = [], set()
    for k in activos(ahora):
        libres = [r for r in llegaron if id(r) not in ya] or llegaron
        r = azar.choice(libres)
        ya.add(id(r))
        r["exp"] = int(r.get("exp") or 0) + c[k]["exp"]
        r.setdefault("bonos_azar", []).append((k, c[k]["exp"]))
        ganadores.append((k, r))
        log("LOBBY", f"  🎲 {NOMBRE[k]}: +{c[k]['exp']} EXP a usn={r.get('usn')}")
    return ganadores


# ── los avisos (★ 05-dic, anonimo03: «y tan bien los bonos sapos y soplon ya que se active desde el panel») ──────────
#   Como los del Bonus Time (`horario_bonus`), con el mismo reloj: al EMPEZAR (por horario o porque se prendió desde el
#   panel) el cartel «SERVIDOR» + la línea en color; al TERMINAR, sólo la línea; `HORARIO_BONUS_AVISO_ANTES_MIN` antes,
#   «En 10 minutos empieza…»; y al que entra al juego con uno andando, una línea sólo para él.
_ULTIMO = {k: None for k in BONOS}            # lo que se avisó la última vez: True / False (None = todavía nada)
_PREVIO = set()                               # (bono, día, hora) del «En 10 minutos…» ya dicho
_RECORDAR = {"ts": None}                      # cuándo se dijo por última vez «sigue…» (cada `HORARIO_BONUS_RECORDAR_MIN`)


def _miles(n):
    return f"{int(n):,}".replace(",", ".")


def _hora(h):
    return f"{int(h) % 24:02d}:00"


def _uno_o_dos(ks):
    """«el Bono Soplón» · «el Bono Soplón y el Bono Sapo»."""
    return " y ".join(f"el {NOMBRE[k]}" for k in ks)


def _cartel(ks, en=None):
    """El texto CORTO del cartel «SERVIDOR» (★ 05-dic, anonimo03: «en el baner seria bono exp x2 activa»):
    «¡Bono Sapo activo!» · «¡Bono Soplón y Bono Sapo activos!» · «¡Bono Sapo en 10 minutos!». La hora va en el chat."""
    n = " y ".join(NOMBRE[k] for k in ks)
    if en:
        return f"¡{n} en {en} minuto{'s' if en != 1 else ''}!"
    return f"¡{n} activo{'s' if len(ks) > 1 else ''}!"


def _empezo(ks, c):
    """El texto al empezar: juntos si empiezan a la vez y dan lo mismo hasta la misma hora."""
    if len(ks) == 2 and c[ks[0]]["exp"] == c[ks[1]]["exp"] and c[ks[0]]["hasta"] == c[ks[1]]["hasta"]:
        b = c[ks[0]]
        return (f"¡Empezaron el {NOMBRE[ks[0]]} y el {NOMBRE[ks[1]]}! En cada carrera, dos jugadores al azar ganan "
                f"+{_miles(b['exp'])} EXP cada uno (hasta las {_hora(b['hasta'])})")
    return " · ".join(f"¡Empezó el {NOMBRE[k]}! En cada carrera, un jugador al azar gana +{_miles(c[k]['exp'])} EXP "
                      f"(hasta las {_hora(c[k]['hasta'])})" for k in ks)


def vuelta(ahora=None, avisar=True):
    """Una mirada del reloj (la llama el de `horario_bonus`, y `guardar`). -> (los que empezaron, los que terminaron)."""
    import time
    from .ajustes import BONOS_AZAR_CARTEL, BONOS_AZAR_COLOR, HORARIO_BONUS_AVISO_ANTES_MIN
    from .horario_bonus import _difundir, hora_peru
    act = set(activos(ahora))
    c = config()
    empezo = [k for k in BONOS if k in act and _ULTIMO[k] is not True]
    termino = [k for k in BONOS if k not in act and _ULTIMO[k] is True]
    for k in BONOS:
        _ULTIMO[k] = k in act
    if avisar and empezo:
        txt = _empezo(empezo, c)
        log("LOBBY", f"  🎲 BONOS AL AZAR: {txt}")
        _difundir(txt, _cartel(empezo) if BONOS_AZAR_CARTEL else None, color=BONOS_AZAR_COLOR)
    if avisar and termino:
        txt = f"Terminó {_uno_o_dos(termino)}"
        log("LOBBY", f"  🎲 BONOS AL AZAR: {txt}")
        _difundir(txt, None, color=BONOS_AZAR_COLOR)
    # «En 10 minutos empieza…» (una vez por bono y por comienzo)
    antes = int(HORARIO_BONUS_AVISO_ANTES_MIN or 0)
    if avisar and antes > 0:
        t0 = time.time() if ahora is None else ahora
        t = hora_peru(t0)
        m = t.hour * 60 + t.minute
        pronto = [k for k in BONOS if k not in act and c[k]["activo"] and DIAS[t.weekday()] in c[k]["dias"]
                  and 0 < c[k]["desde"] * 60 - m <= antes and (k, t.date(), c[k]["desde"]) not in _PREVIO]
        if pronto:
            for k in pronto:
                _PREVIO.add((k, t.date(), c[k]["desde"]))
            mins = c[pronto[0]]["desde"] * 60 - m
            txt = (f"En {mins} minuto{'s' if mins != 1 else ''} empieza {_uno_o_dos(pronto)} "
                   f"(de {_hora(c[pronto[0]]['desde'])} a {_hora(c[pronto[0]]['hasta'])}): "
                   f"+{_miles(c[pronto[0]]['exp'])} EXP a un jugador al azar en cada carrera")
            log("LOBBY", f"  🎲 BONOS AL AZAR, aviso previo: {txt}")
            _difundir(txt, _cartel(pronto, mins) if BONOS_AZAR_CARTEL else None, color=BONOS_AZAR_COLOR)
    if avisar:
        _recordatorio(ahora, act, c, bool(empezo))
    return empezo, termino


def _falta(seg):
    m = max(1, int(round(seg / 60)))
    h, m = divmod(m, 60)
    return f"{m} min" if not h else f"{h} h" + (f" {m} min" if m else "")


def _recordatorio(ahora, act, c, recien):
    """★ 05-dic, anonimo03: «que el servidor diga cuanto falta cada 15 min». Mientras haya un bono andando, cada
    `HORARIO_BONUS_RECORDAR_MIN` minutos (contados desde que empezó): «¡Sigue el Bono Sapo! … · faltan 45 min (23:00)»."""
    import time
    from .ajustes import BONOS_AZAR_COLOR, HORARIO_BONUS_RECORDAR_MIN
    from .horario_bonus import _difundir, hora_peru
    cada = int(HORARIO_BONUS_RECORDAR_MIN or 0)
    t0 = time.time() if ahora is None else ahora
    if cada <= 0 or not act:
        _RECORDAR["ts"] = None
        return False
    if recien or _RECORDAR["ts"] is None:
        _RECORDAR["ts"] = t0
        return False
    if t0 - _RECORDAR["ts"] < cada * 60:
        return False
    _RECORDAR["ts"] = t0
    t = hora_peru(t0)
    m = t.hour * 60 + t.minute + t.second / 60
    ks = [k for k in BONOS if k in act]
    partes = []
    for h in sorted({c[k]["hasta"] for k in ks}):                       # los que terminan a la misma hora, juntos
        juntos = [k for k in ks if c[k]["hasta"] == h]
        n = " y ".join(f"el {NOMBRE[k]}" for k in juntos)
        partes.append(f"¡Sigue{'n' if len(juntos) > 1 else ''} {n}! +{_miles(c[juntos[0]]['exp'])} EXP a un jugador "
                      f"al azar en cada carrera · faltan {_falta((h * 60 - m) * 60)} para que termine ({_hora(h)})")
    txt = " · ".join(partes)
    log("LOBBY", f"  🎲 BONOS AL AZAR, recordatorio: {txt}")
    _difundir(txt, None, color=BONOS_AZAR_COLOR)
    return True


def al_entrar(st, ahora=None):
    """Al entrar al juego con un bono andando: se lo dice sólo a ése."""
    from .ajustes import BONOS_AZAR_COLOR
    from .salas import avisar_a_uno
    act = activos(ahora)
    if not act:
        return False
    c = config()
    txt = " · ".join(f"{NOMBRE[k]} en curso: +{_miles(c[k]['exp'])} EXP a un jugador al azar en cada carrera "
                     f"(hasta las {_hora(c[k]['hasta'])})" for k in act)
    return avisar_a_uno(st, txt, color=BONOS_AZAR_COLOR)


def renglones(fila):
    """-> (EXP que hay que restar de la columna, [(bonustype, valor), …]) para el cartel de esa fila."""
    from .ajustes import BONOS_AZAR_TIPO
    bs = fila.get("bonos_azar") or []
    return sum(v for _k, v in bs), [(BONOS_AZAR_TIPO[k], min(v, 0xFFFF)) for k, v in bs]
