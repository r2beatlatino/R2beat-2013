# -*- coding: utf-8 -*-
r"""mejoras — **EL REFRESH** y el registro de mejoras de cada ítem (04-dic-2026).

★★★ QUÉ ES (leído del exe, `.\SpecUpgrade\cSpecReinforce.cpp`; detalle en `REFRESH_UPGRADE.md`):
  Los ítems con estadísticas (`<Spec Index Grade VelUI TimeUI JudgeUI DelayUI>` de `spec.txt`, los patines) tienen en
  el cliente un registro de 4 valores por ítem, en el gestor `[0x9342a8]`:

      a  = índice de REFRESH (`<Upgrade Type="Refresh">`: 100001..100009 grado 2 · 200001..200009 grado 3).
           Si ≠ 0 REEMPLAZA las stats de `<Spec>` (`0x47c830`).
      b, c, d = los 3 huecos de JOYA de refuerzo (`<Upgrade Type="Upgrade">`, 669..681), que se SUMAN (`0x4793e0`).

★ LOS PAQUETES
    C→S `0x149`  [u32 objetivo][u32 ítem de mejora][u8 0]        emisor `0x5dcae0`; el Refresh manda (ítem, 666, 0)
    S→C `0x149`  [u8 res][u32 P][u32 Q] + si res ∈ {0,1,13,14}: [u32 a][u32 b][u32 c][u32 d]
                 manejador `0x5dcc70` → `0x47d1a0(P, a, b, c, d)` (borra y vuelve a crear el registro de P)
                 res 9 = «El refuerzo de ítem ha fallado» · 13/14 = joya eliminada · otro = «Upgrade DB error - NN»
    S→C `0x14A`  [u8 modo][u16 n] + n × [u32 ítem] (+ [a][b][c][d] si modo ≠ 2)   manejador `0x5dca30`; modo 2 = borrar

★★ LA SALA SIN REFRESH (pedido del usuario, 04-dic): el ANFITRIÓN elige con `.refresh on|off`. Apagado, a cada uno
  de la sala se le BORRAN del cliente todos sus registros (`0x14A` modo 2): corre con las stats de `<Spec>`, sin
  Refresh y sin joyas. ⛔ La base NO se toca nunca: al volver al lobby (o con `.refresh on`) se le manda todo de nuevo.
  Qué tiene puesto cada conexión lo lleva `st.mejoras_ocultas`, así `sincronizar` sólo manda cuando cambia.

⏳ SIN MEDIR EN EL JUEGO: (1) cuál de los dos éxitos es el del Refresh (`REFRESH_RES_OK`); (2) que el cliente aplique
  el `0x14A` estando en la sala; (3) si las stats cambian algo en la carrera. Las joyas (b/c/d) se guardan y viajan,
  y PONERLAS por el `0x149` está hecho (05-dic, `usar_joya`); SACARLAS todavía no (contesta `REFRESH_RES_NO_HECHO`).
"""
import os
import random
import re
import struct
import threading

from . import almacen
from .ajustes import (
    JOYA_PROB_EXITO,
    JOYA_RES_FALLO,
    JOYA_RES_OK,
    JOYA_RES_SIN_HUECO,
    JOYA_RES_SIN_JOYA,
    REFRESH_14A_MODO_ALTA,
    REFRESH_BOOST_BASE,
    REFRESH_BOOST_PASO,
    REFRESH_DELAY_BASE,
    REFRESH_DELAY_PASO,
    REFRESH_JUICIO_CADA,
    REFRESH_JUICIO_DESDE,
    REFRESH_STATS_EN_CARRERA,
    REFRESH_VEL_BASE,
    REFRESH_VEL_PASO,
    REFRESH_ACTIVO,
    REFRESH_ITEM,
    REFRESH_PESOS,
    REFRESH_SIEMPRE_CAMBIA,
    REFRESH_RES_ITEM_NO_VALE,
    REFRESH_RES_NO_HECHO,
    REFRESH_RES_OK,
    REFRESH_RES_SALA_SIN,
    REFRESH_RES_SIN_REFRESH,
)
from .registro import log

CMD_USAR = 0x149                       # C→S usar / S→C resultado
CMD_LISTA = 0x14A                      # S→C la lista de registros
MODO_BORRAR = 2

TABLAS = """
CREATE TABLE IF NOT EXISTS mejoras (
    uid INTEGER NOT NULL, item INTEGER NOT NULL,
    refresh INTEGER NOT NULL DEFAULT 0, joya1 INTEGER NOT NULL DEFAULT 0,
    joya2 INTEGER NOT NULL DEFAULT 0, joya3 INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (uid, item));
"""
_tablas_ok = set()
_usar_lock = threading.Lock()

# ── spec.txt: el grado de cada ítem y las tablas de Refresh ────────────────────────────────────────────────────────

_AQUI = os.path.dirname(os.path.abspath(__file__))
GRADO = {}                             # ítem -> Grade (de `<Spec>`)
SPEC = {}                              # ítem -> (Vel, Time, Judge, Delay) de `<Spec>` (los «UI»)
REFRESH_POR_GRADO = {}                 # Grade -> [índice de Refresh, …]
UPGRADES = {}                          # índice -> {"tipo", "grado", "vel", "time", "judge", "delay"}
_spec_lock = threading.RLock()


def _ruta_spec():
    v = os.environ.get("R2_SPEC_TABLA")
    if v:
        return v
    from .gacha import TABLA                                     # la misma carpeta que la gacha (tablas-cliente)
    return os.path.join(os.path.dirname(TABLA), "spec.txt")


def cargar(path=None):
    """Lee `spec.txt` (copiado del cliente por `extraer_datos.py`). Idempotente."""
    p = path or _ruta_spec()
    with _spec_lock:
        GRADO.clear()
        SPEC.clear()
        REFRESH_POR_GRADO.clear()
        UPGRADES.clear()
        if not os.path.isfile(p):
            log("SHOP", f"  ⚠ REFRESH: no está `spec.txt` ({p}): el Refresh no va a poder usarse")
            return False
        with open(p, encoding="cp1252", errors="replace") as fh:
            txt = fh.read()
        for m in re.finditer(r"<Spec\s([^>]*)>", txt):
            at = dict(re.findall(r'(\w+)="([^"]*)"', m.group(1)))
            try:
                ix, g = int(at["Index"]), int(at["Grade"])
            except (KeyError, ValueError):
                continue
            GRADO[ix] = g
            SPEC[ix] = tuple(int(at.get(k) or 0) for k in ("VelUI", "TimeUI", "JudgeUI", "DelayUI"))
        for m in re.finditer(r"<Upgrade\s([^>]*)>", txt):
            at = dict(re.findall(r'(\w+)="([^"]*)"', m.group(1)))
            try:
                ix = int(at["Index"])
            except (KeyError, ValueError):
                continue
            u = {"tipo": at.get("Type", ""), "grado": int(at.get("Grade") or at.get("Level") or 0),
                 "vel": int(at.get("VelUI") or 0), "time": int(at.get("TimeUI") or 0),
                 "judge": int(at.get("JudgeUI") or 0), "delay": int(at.get("DelayUI") or 0)}
            UPGRADES[ix] = u
            if u["tipo"] == "Refresh":
                REFRESH_POR_GRADO.setdefault(u["grado"], []).append(ix)
        log("SHOP", f"  ★ REFRESH: {len(GRADO)} ítems con Spec · Refresh por grado "
                    f"{ {g: len(v) for g, v in sorted(REFRESH_POR_GRADO.items())} }")
        return True


def _listo():
    if not GRADO and not UPGRADES:
        cargar()


def grado_de(item):
    _listo()
    return GRADO.get(int(item))


def opciones_refresh(item):
    """Los índices de Refresh que le pueden tocar a ese ítem (los de su grado). `[]` = no tiene Refresh."""
    g = grado_de(item)
    return list(REFRESH_POR_GRADO.get(g, [])) if g is not None else []


def sortear_refresh(item, actual=0, rnd=random):
    """Un índice de Refresh para el ítem, según `REFRESH_PESOS` (los que no están pesan 1). `None` si no hay.
    ★ Con `REFRESH_SIEMPRE_CAMBIA` no salen ni el que ya tenía (`actual`) ni el que tiene las mismas stats que el
    `<Spec>` del ítem: si no, se gastaba el Refresh y quedaba todo igual."""
    ops = opciones_refresh(item)
    if not ops:
        return None
    if REFRESH_SIEMPRE_CAMBIA:
        base = SPEC.get(int(item))
        def _igual(ix):
            u = UPGRADES.get(ix, {})
            return base is not None and (u.get("vel"), u.get("time"), u.get("judge"), u.get("delay")) == tuple(base)
        distintos = [ix for ix in ops if ix != int(actual or 0) and not _igual(ix)]
        if any(max(0, int(REFRESH_PESOS.get(ix, 1))) for ix in distintos):
            ops = distintos
    pesos = [max(0, int(REFRESH_PESOS.get(ix, 1))) for ix in ops]
    if not any(pesos):
        pesos = [1] * len(ops)
    return rnd.choices(ops, weights=pesos, k=1)[0]


# ── la base: un registro por (uid, ítem) ───────────────────────────────────────────────────────────────────────────

def _con():
    """La conexión del hilo a `datos.db`, con la tabla. ⚠ Llamar con `almacen._lock` tomado."""
    c = almacen.conectar()
    if id(c) not in _tablas_ok:
        c.executescript(TABLAS)
        c.commit()
        _tablas_ok.add(id(c))
    return c


def registros(uid):
    """{ítem: [refresh, joya1, joya2, joya3]} de ese jugador (sólo los que tienen algo)."""
    with almacen._lock:
        filas = _con().execute("SELECT item, refresh, joya1, joya2, joya3 FROM mejoras WHERE uid=? ORDER BY item",
                               (int(uid),)).fetchall()
    return {int(f[0]): [int(x) for x in f[1:]] for f in filas if any(f[1:])}


def registro(uid, item):
    return registros(uid).get(int(item), [0, 0, 0, 0])


def poner_registro(uid, item, valores):
    """Guarda `[refresh, joya1, joya2, joya3]`. Todo en 0 = se borra la fila."""
    v = [int(x) & 0xFFFFFFFF for x in (list(valores) + [0, 0, 0, 0])[:4]]
    with almacen._lock:
        c = _con()
        if any(v):
            c.execute("INSERT INTO mejoras (uid, item, refresh, joya1, joya2, joya3) VALUES (?,?,?,?,?,?) "
                      "ON CONFLICT(uid, item) DO UPDATE SET refresh=excluded.refresh, joya1=excluded.joya1, "
                      "joya2=excluded.joya2, joya3=excluded.joya3", (int(uid), int(item), *v))
        else:
            c.execute("DELETE FROM mejoras WHERE uid=? AND item=?", (int(uid), int(item)))
        c.commit()
    return v


# ── los paquetes ───────────────────────────────────────────────────────────────────────────────────────────────────

def armar_14a(filas, borrar=False):
    """S→C `0x14A`. `filas` = {ítem: [a,b,c,d]} (o una lista de ítems si `borrar`)."""
    items = list(filas)
    p = bytes([MODO_BORRAR if borrar else REFRESH_14A_MODO_ALTA & 0xFF]) + struct.pack("<H", len(items) & 0xFFFF)
    for it in items:
        p += struct.pack("<I", int(it) & 0xFFFFFFFF)
        if not borrar:
            p += struct.pack("<4I", *[int(x) & 0xFFFFFFFF for x in filas[it]])
    return p


def armar_149(res, p, q, valores=None):
    """S→C `0x149`. Los 16 bytes del registro van SÓLO con los resultados que el cliente los lee (0, 1, 13, 14)."""
    out = bytes([res & 0xFF]) + struct.pack("<II", int(p) & 0xFFFFFFFF, int(q) & 0xFFFFFFFF)
    if res in (0, 1, 13, 14):
        out += struct.pack("<4I", *[int(x) & 0xFFFFFFFF for x in (list(valores or []) + [0, 0, 0, 0])[:4]])
    return out


def leer_149(data):
    """C→S `0x149` -> (objetivo, ítem de mejora) o `None`. ⚠ Se acepta el 666 en cualquiera de los dos lugares: el
    orden del Refresh está medido (objetivo, 666) pero el de las joyas no."""
    if len(data) < 8:
        return None
    a, b = struct.unpack_from("<II", data, 0)
    if a == REFRESH_ITEM and b != REFRESH_ITEM:
        return b, a
    return a, b


# ── lo que tiene puesto cada conexión ──────────────────────────────────────────────────────────────────────────────

def _rid_sin_refresh(rid):
    """¿Esa sala corre SIN mejoras? (`None` = no está en una sala: el lobby las tiene siempre)."""
    if not rid:
        return False
    from .salas import refresh_de_sala                           # noqa: PLC0415
    return not refresh_de_sala(rid)


def mostrar(st, motivo=""):
    """Le manda TODOS sus registros (`0x14A` alta) y lo marca como «con mejoras»."""
    if not REFRESH_ACTIVO:
        return
    uid = int(getattr(st, "usn", 0) or 0)
    filas = registros(uid) if uid else {}
    st.mejoras_ocultas = False
    if filas:
        st.send_ff55(CMD_LISTA, armar_14a(filas), name=f"FF14A mejoras: {len(filas)} ítem(s) {motivo}")


def ocultar(st, motivo=""):
    """Le BORRA del cliente todos sus registros (`0x14A` modo 2): corre con las stats de `<Spec>`."""
    if not REFRESH_ACTIVO:
        return
    uid = int(getattr(st, "usn", 0) or 0)
    filas = registros(uid) if uid else {}
    st.mejoras_ocultas = True
    if filas:
        st.send_ff55(CMD_LISTA, armar_14a(list(filas), borrar=True),
                     name=f"FF14A mejoras FUERA: {len(filas)} ítem(s) {motivo}")


def al_entrar(st, motivo="al entrar"):
    """Al llegar al lobby (`FF03`): todo puesto."""
    try:
        mostrar(st, motivo)
    except Exception as e:                                       # noqa: BLE001
        log("LOBBY", f"  ⚠ REFRESH: no pude mandar las mejoras {motivo}: {e!r}")


def sincronizar(st, rid=None, motivo=""):
    """Deja al cliente como corresponde a `rid` (la sala donde está; `None` = lobby). Sólo manda si cambia."""
    if not REFRESH_ACTIVO or st is None:
        return
    try:
        quiero_ocultas = _rid_sin_refresh(rid)
        if bool(getattr(st, "mejoras_ocultas", False)) == quiero_ocultas:
            return
        (ocultar if quiero_ocultas else mostrar)(st, motivo)
    except Exception as e:                                       # noqa: BLE001
        log("LOBBY", f"  ⚠ REFRESH: no pude sincronizar las mejoras ({motivo}): {e!r}")


def sincronizar_sala(rid, motivo=""):
    """A todos los de la sala (los sentados y los que miran), tras el `.refresh` del anfitrión."""
    from .salas import conexiones_en_sala                         # noqa: PLC0415
    for c in conexiones_en_sala(rid):
        sincronizar(c, rid, motivo)


# ── las stats EN LA CARRERA: el `FF24 GO` con los parámetros del patín de cada uno ────────────────────────────────

def stats_de(uid, item):
    """(Vel, Time, Judge, Delay) del ítem para ese jugador: el Refresh (o la `<Spec>`) + las 3 joyas. `None` si el
    ítem no tiene `<Spec>`. Es lo mismo que suma el cliente en `0x4793e0`."""
    _listo()
    item = int(item)
    if item not in SPEC:
        return None
    a, *joyas = registro(uid, item) if uid else [0, 0, 0, 0]
    u = UPGRADES.get(a) if a else None
    base = [u["vel"], u["time"], u["judge"], u["delay"]] if u and u["tipo"] == "Refresh" else list(SPEC[item])
    for j in joyas:
        g = UPGRADES.get(j) if j else None
        if g and g["tipo"] == "Upgrade":
            base = [base[0] + g["vel"], base[1] + g["time"], base[2] + g["judge"], base[3] + g["delay"]]
    return tuple(base)


def parametros(stats):
    """De (Vel, Time, Judge, Delay) a lo que usa la carrera: (vel, booster en cuadros, juicio, delay)."""
    v, t, j, d = stats
    return (REFRESH_VEL_BASE + REFRESH_VEL_PASO * v,
            int(round(REFRESH_BOOST_BASE + REFRESH_BOOST_PASO * t)),
            max(0, (int(j) - REFRESH_JUICIO_DESDE) // REFRESH_JUICIO_CADA),
            REFRESH_DELAY_BASE + REFRESH_DELAY_PASO * d)


def patin_puesto(uid):
    """El ítem con `<Spec>` que tiene puesto (lo puesto, y si no el set básico). `None` si no tiene."""
    _listo()
    from .basedatos import db_get_char                           # noqa: PLC0415
    ch = db_get_char(int(uid)) if uid else None
    if not ch:
        return None
    for x in list(ch.get("parts") or []) + [ch.get("skates") or 0]:
        try:
            if int(x) in SPEC:
                return int(x)
        except (TypeError, ValueError):
            continue
    return None


def armar_go(filas):
    """El cuerpo del `FF24 GO`: `filas` = [(asiento, (vel, booster, juicio, delay)), …]; vacío = el de siempre."""
    b = bytes([len(filas) & 0xFF])
    for asiento, (vel, boost, juicio, delay) in filas:
        b += bytes([int(asiento) & 0xFF]) + struct.pack("<fiif", float(vel), int(boost), int(juicio), float(delay))
    return b + bytes(1)


def cuerpo_go(rid, conexiones):
    """El `FF24 GO` de esa sala: con `.refresh on`, los parámetros del patín de cada corredor; si no, `[0, 0]`
    (todos con los de fábrica, iguales). Nunca falla: ante cualquier error, el de siempre."""
    if not (REFRESH_ACTIVO and REFRESH_STATS_EN_CARRERA) or not rid or _rid_sin_refresh(rid):
        return bytes([0, 0])
    try:
        filas, txt = [], []
        for c in conexiones:
            asiento = getattr(c, "room_slot", None)
            uid = int(getattr(c, "usn", 0) or 0)
            if asiento is None or not uid or getattr(c, "slot_espectador", None) is not None:
                continue
            item = patin_puesto(uid)
            st = stats_de(uid, item) if item else None
            if not st:
                continue
            p = parametros(st)
            filas.append((asiento, p))
            txt.append(f"asiento {asiento} usn={uid} patín {item} {st} -> vel {p[0]:.4f} booster {p[1]} "
                       f"juicio {p[2]} delay {p[3]:.3f}")
        for t in txt:
            log("LOBBY", f"  ★ REFRESH en carrera (sala {rid}): {t}")
        return armar_go(filas)
    except Exception as e:                                       # noqa: BLE001
        log("LOBBY", f"  ⚠ REFRESH: no pude armar las stats del GO (sala {rid}): {e!r} — va el de siempre")
        return bytes([0, 0])


# ── usar el Refresh (C→S 0x149) ────────────────────────────────────────────────────────────────────────────────────

def usar_refresh(uid, objetivo, rnd=random):
    """El corazón, sin conexión: gasta UN Refresh y sortea. -> (res, valores) · valores = el registro nuevo."""
    from .basedatos import db_del_inventory, db_get_char, inv_ids   # noqa: PLC0415
    from .lucky_star import cuantas                                  # noqa: PLC0415
    uid, objetivo = int(uid), int(objetivo)
    with _usar_lock:
        if cuantas(uid, REFRESH_ITEM) < 1:
            return REFRESH_RES_SIN_REFRESH, None
        if objetivo not in inv_ids(db_get_char(uid) or {}):
            return REFRESH_RES_ITEM_NO_VALE, None
        antes = registro(uid, objetivo)
        nuevo = sortear_refresh(objetivo, antes[0], rnd)
        if nuevo is None:
            return REFRESH_RES_ITEM_NO_VALE, None
        if not db_del_inventory(uid, REFRESH_ITEM):
            return REFRESH_RES_SIN_REFRESH, None
        valores = poner_registro(uid, objetivo, [nuevo] + antes[1:])
    return REFRESH_RES_OK, valores


def es_joya(item):
    _listo()
    return UPGRADES.get(int(item), {}).get("tipo") == "Upgrade"


def usar_joya(uid, objetivo, joya, rnd=random):
    """Pone UNA joya de refuerzo en el primer hueco libre del patín y la gasta. -> (res, valores)."""
    from .basedatos import db_del_inventory, db_get_char, inv_ids   # noqa: PLC0415
    from .lucky_star import cuantas                                  # noqa: PLC0415
    uid, objetivo, joya = int(uid), int(objetivo), int(joya)
    with _usar_lock:
        if cuantas(uid, joya) < 1:
            return JOYA_RES_SIN_JOYA, None
        if grado_de(objetivo) is None or objetivo not in inv_ids(db_get_char(uid) or {}):
            return REFRESH_RES_ITEM_NO_VALE, None
        antes = registro(uid, objetivo)
        libres = [i for i in (1, 2, 3) if not antes[i]]
        if not libres:
            return JOYA_RES_SIN_HUECO, None
        if not db_del_inventory(uid, joya):
            return JOYA_RES_SIN_JOYA, None
        if rnd.randrange(100) >= int(JOYA_PROB_EXITO):
            return JOYA_RES_FALLO, antes
        nuevo = list(antes)
        nuevo[libres[0]] = joya
        valores = poner_registro(uid, objetivo, nuevo)
    return JOYA_RES_OK, valores


def _ff69_refresh(st, item=REFRESH_ITEM):
    """El TOTAL que le queda de `item` (el armario dibuja la cantidad desde el `FF69`), como `lucky_star._ff69`.
    Con 0, `FF3E`: el ítem sale de la lista (si no, el ícono quedaba aunque ya no lo tuviera)."""
    from .basedatos import db_get_rcoin                               # noqa: PLC0415
    from .lucky_star import cuantas                                  # noqa: PLC0415
    n = cuantas(st.usn, item)
    if n > 0:
        st.send_ff55(0x69, bytes([1]) + struct.pack("<IHI", int(item), n & 0xFFFF,
                                                    db_get_rcoin(int(st.usn)) & 0xFFFFFFFF),
                     name=f"FF69 {item}: quedan {n}")
    else:
        # ★ 06-dic (usuario: «el refresh o la piedra al usarlo no desaparece»): el cliente NO se lo saca solo. Al
        #   gastar la última, `FF3E` (CmdDelInventoryItem, `[u32 item]` -> `0x5CE940` -> `0x48F870`) borra la fila
        #   y repinta la escena actual. Un `FF69` con 0 la resucitaría (el cliente lee 0 como 1: ver ajustes.py, la
        #   nota del `FF69` de las campanas).
        st.send_ff55(0x3E, struct.pack("<I", int(item) & 0xFFFFFFFF), name=f"FF3E {item}: se terminó, fuera de la lista")


def _h_joya(st, uid, objetivo, joya):
    res, valores = usar_joya(uid, objetivo, joya)
    st.send_ff55(CMD_USAR, armar_149(res, objetivo, joya, valores),
                 name=f"FF149 joya {joya} sobre {objetivo}: res {res} {valores or ''}")
    if res in (JOYA_RES_OK, JOYA_RES_FALLO):
        u = UPGRADES.get(joya, {})
        log("LOBBY", f"  ★ JOYA: usn={uid} puso {joya} (nivel {u.get('grado')}) en {objetivo} -> res {res} {valores} "
                     f"(vel {u.get('vel')} · tiempo {u.get('time')} · juicio {u.get('judge')} · "
                     f"retraso {u.get('delay')})")
        _ff69_refresh(st, joya)
    else:
        log("LOBBY", f"  ⚠ JOYA: usn={uid} joya {joya} sobre {objetivo} -> res {res}")


def h_149_usar(st, cmd, data):
    """La ruta del `despacho` (C→S `0x149`). Contesta SIEMPRE: sin respuesta el cliente queda esperando."""
    uid = int(getattr(st, "usn", 0) or 0)
    pedido = leer_149(data)
    if pedido is None:
        log("LOBBY", f"  ⚠ REFRESH: 0x149 corto ({len(data)} B) de usn={uid}: se ignora")
        return
    objetivo, mejora = pedido
    if REFRESH_ACTIVO and mejora != REFRESH_ITEM and es_joya(mejora):
        if getattr(st, "mejoras_ocultas", False):
            st.send_ff55(CMD_USAR, armar_149(REFRESH_RES_SALA_SIN, objetivo, mejora),
                         name="FF149 joya: en una sala sin Refresh")
            return
        _h_joya(st, uid, objetivo, mejora)
        return
    if not REFRESH_ACTIVO or mejora != REFRESH_ITEM:
        st.send_ff55(CMD_USAR, armar_149(REFRESH_RES_NO_HECHO, objetivo, mejora),
                     name=f"FF149 mejora {mejora} sobre {objetivo}: todavía no se atiende")
        log("LOBBY", f"  ⚠ MEJORAS: usn={uid} pidió usar {mejora} sobre {objetivo} (sólo el Refresh {REFRESH_ITEM} "
                     f"está hecho) -> res {REFRESH_RES_NO_HECHO}")
        return
    if getattr(st, "mejoras_ocultas", False):
        st.send_ff55(CMD_USAR, armar_149(REFRESH_RES_SALA_SIN, objetivo, mejora),
                     name="FF149 refresh: en una sala sin Refresh")
        log("LOBBY", f"  ⚠ REFRESH: usn={uid} quiso usarlo en una sala sin Refresh -> res {REFRESH_RES_SALA_SIN}")
        return
    res, valores = usar_refresh(uid, objetivo)
    st.send_ff55(CMD_USAR, armar_149(res, objetivo, mejora, valores),
                 name=f"FF149 refresh sobre {objetivo}: res {res} {valores or ''}")
    if res == REFRESH_RES_OK:
        u = UPGRADES.get(valores[0], {})
        log("LOBBY", f"  ★ REFRESH: usn={uid} ítem {objetivo} (grado {grado_de(objetivo)}) -> {valores[0]} "
                     f"(vel {u.get('vel')} · tiempo {u.get('time')} · juicio {u.get('judge')} · "
                     f"retraso {u.get('delay')})")
        _ff69_refresh(st)
    else:
        log("LOBBY", f"  ⚠ REFRESH: usn={uid} sobre {objetivo} -> res {res}")
