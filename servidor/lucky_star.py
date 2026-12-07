# -*- coding: utf-8 -*-
"""lucky_star — la LUCKY STAR del 2013: se gana corriendo y se abre con una llave de la tienda.

★ 27-nov (Eñeños: «el FF mapa del 2013 no completó aún las lucky star que se ganan en gameplay y se compran sus llaves
  en la tienda»). Leído del desensamblado del 2013 (`_trabajo/lucky_star/NOTAS.md`, ⏳ falta medirlo en vivo):

  1. LA PONE EL CLIENTE. `0x565C20` le marca `0xF2` a una nota-estrella en ~30 % de las carreras, si el jugador tiene
     menos de 10 Lucky Star (ítem 298). El server no manda nada para eso.
  2. AGARRARLA no manda nada: al final, el `FF28` C→S trae el **byte 56** = 1 (`[rep+0x1A]`, `0x501310`).
  3. EL SERVER LA DA con el `FFC6 [u8 res]` (RX `0x5DE480`): 0 = el cliente se suma él solo un 298 y abre el popup
     «ganaste una Lucky Star» (0x67) · 1 = «ya tenés las 10» (texto 877) · 2 = «error al ganarla» (882).
     ⚠ NO mandar además un `FFCE`: el cliente ya se la sumó y la contaría dos veces. Sí el `FF69` con el TOTAL
     (el armario dibuja la cantidad desde ahí, ver «el cliente no dibuja del inventario»).
  4. ABRIRLA: en el armario, clic en la estrella o en una llave → elige la llave → «¿seguro?» → la animación → el
     `FFC7` C→S `[u32 la llave]` (299/300/301/776/777, dentro del `FF55`). El cliente ESPERA la respuesta: siempre se
     contesta.
  5. LA RESPUESTA `FFC7` S→C (RX `0x5DE690`): `[u8 res][u32 A la llave][u32 B el premio]` + `[u32 C vence]` sólo si
     res=0. Con 0 el cliente se resta la llave y la estrella y muestra el popup 0x50 con B; 1 = «no tenés la Lucky
     Star» (880) · 2 = «no tenés la llave» (879) · 3/4 = «error (code %d)» (881).
     ⚠ El 2013 NO mete el premio en su inventario (el 4.º arg del popup va en 0): lo da el server, en vivo.

  LOS PREMIOS los decide el server, por llave (oro / plata / bronce, según el ItemEffect 917/918/919 de la llave), en
  la tabla `lucky_star_premios` de `datos.db` — un SORTEO por `chance`, como la misión de hoy. ★ Por ahora sólo Rcoin
  (Eñeños: «pon sólo rcoin como premio por ahora, pero luego lo cambiaremos desde el coordinador»).
  ⏳ Lo que sigue (su idea): una llave da EXP, otra Rcoin y la otra ROPA al azar con su chance («de las más
     detalladas: las del set collab o las Show 0»). La tabla ya tiene `tipo`; hoy `poner_premios` sólo acepta «rcoin».
"""
import os
import random
import struct
import threading
import time

from . import almacen
from .registro import log

ESTRELLA = 298
TOPE_ESTRELLAS = 10                    # el cliente tampoco la pone en la pista con 10 (`0x4875C0(298) < 10`)
# las llaves, en el orden en que las CLAVÓ el exe (`0x47E440`), con su tier (el ItemEffect: 917 oro · 918 plata · 919 bronce)
LLAVES = {776: "oro", 777: "plata", 299: "oro", 300: "plata", 301: "bronce"}
TIERS = ("oro", "plata", "bronce")
# ⚠ Un cliente tocado puede mandar byte 56 = 1 en TODAS las carreras. El tope de 10 sin abrir ya lo frena (y abrir
#   cuesta una llave), pero además: como mucho tantas estrellas por día por personaje.
# ★ 06-dic: 30 -> 60 (Eñeños: «subamos el cap a 60»). Con el launcher abriéndolas, el cliente nunca llega a 10 y los que
#   juegan mucho ganan 30 de verdad (un jugador: 30 el 06-dic, repartidas en el día) y les salía «error al ganarla».
TOPE_POR_DIA = 60
BYTE_FF28 = 56

RES_OK, RES_SIN_ESTRELLA, RES_SIN_LLAVE, RES_ERROR = 0, 1, 2, 3
GANO_OK, GANO_TIENE_10, GANO_ERROR = 0, 1, 2

# ★ Los premios POR DEFECTO: se siembran UNA vez, cuando la tabla nace (si después se vacía un tier, queda vacío).
# ★ 02-dic (Eñeños, la Navidad): «bronce = exp, plata = rcoin, oro = ropa». EXP de 500 a 10.000, Rcoin de 4.000 a
#   10.000, y el oro da ropa de la temporada (de la prenda suelta al set completo como premio gordo, permanente). La ropa
#   NO viene acá (son códigos del cliente, del server privado): la carga `poner_premios("oro", …)` desde la lista de
#   la temporada. Sin premios cargados un tier contesta [03] y no gasta nada.
#   (tipo, valor, chance) — la chance es un PESO: sale con chance / suma de las del tier.
PREMIOS_POR_DEFECTO = {
    "bronce": [("exp", 500, 30), ("exp", 1000, 25), ("exp", 2000, 20), ("exp", 4000, 13), ("exp", 7000, 8),
               ("exp", 10000, 4)],
    "plata": [("rcoin", 4000, 50), ("rcoin", 5000, 35), ("rcoin", 10000, 15)],
    "oro": [],
}
# rcoin / exp: `valor` · item: una prenda (`item`, `dias`) · set: varias (`items`, «a,b,c»; `item` = la del ícono)
TIPOS = ("rcoin", "exp", "item", "set")
SEXOS = (-1, 0, 1)                     # -1 = cualquiera · 0 = chico · 1 = chica (el `gender` del personaje)
# El ícono del popup (`FFC7`) para la EXP: el «EXP Chest 1» de la tienda (para el Rcoin, su cajita: `iconos_rcoin`)
ICONO_EXP = 756
# ★ La exp en vivo: `FFB9` = CmdSyncExp (`0x5D7E20`: lee un u32 y escribe `[jugador+0x2D0]`, la exp que dibuja la barra).
#   ⏳ Leído del exe, por medir en el server de prueba: si se ve mal, `False` y la barra se pone al día al reconectar.
SYNC_EXP_FFB9 = True

# ★ 02-dic · LA GARANTÍA DEL SET (oro). Tras `GARANTIA_SET` aperturas de ORO seguidas SIN un set, la próxima de oro
#   sortea SÓLO entre los `set` de su sexo (si no hay ninguno, el sorteo normal). Cuenta lo mismo el juego (con llave)
#   que el launcher (sin llave): la cuenta sale del `lucky_star_log` (columnas `tier` y `tipo`), desde el último set.
#   `R2_LUCKY_GARANTIA` la cambia (0 = apagada).
GARANTIA_SET = 8
# ★ 02-dic · LOS REPETIDOS. Si la ropa que salió ya la tiene (la prenda, o TODAS las piezas del set) se paga en Rcoin, con
#   la cajita de ese monto en el popup. «Ya la tiene» = dársela no le cambiaría nada: la tiene permanente, o el premio es
#   temporal y lo que tiene dura igual o más. Un set al que le FALTA alguna pieza se entrega entero, como siempre.
REPETIDO_RCOIN_ITEM = 5000
REPETIDO_RCOIN_SET = 10000

TABLAS = """
CREATE TABLE IF NOT EXISTS lucky_star_premios (
    id INTEGER PRIMARY KEY AUTOINCREMENT, tier TEXT NOT NULL, tipo TEXT NOT NULL DEFAULT 'rcoin',
    valor INTEGER NOT NULL DEFAULT 0, item INTEGER NOT NULL DEFAULT 0, dias INTEGER NOT NULL DEFAULT 0,
    chance INTEGER NOT NULL DEFAULT 1, activo INTEGER NOT NULL DEFAULT 1,
    items TEXT NOT NULL DEFAULT '', sexo INTEGER NOT NULL DEFAULT -1);
CREATE TABLE IF NOT EXISTS lucky_star_log (
    id INTEGER PRIMARY KEY AUTOINCREMENT, uid INTEGER NOT NULL, cuando REAL NOT NULL, que TEXT NOT NULL,
    llave INTEGER NOT NULL DEFAULT 0, premio TEXT NOT NULL DEFAULT '', tier TEXT NOT NULL DEFAULT '',
    tipo TEXT NOT NULL DEFAULT '');
CREATE INDEX IF NOT EXISTS lucky_star_log_uid ON lucky_star_log (uid, que, cuando);
"""
_tablas_ok = set()
_abrir_lock = threading.Lock()


# ★ 02-dic · LA CHANCE DE LA ESTRELLA EN LA PISTA. La decide el CLIENTE, pero con la semilla que manda el server:
#   2013 `0x565C20`: `srand([cGame+0x85C] ^ [0x904210])` (= el `magic` del `FF25`) y el PRIMER `rand() % 100 < 30` pone
#   UNA estrella (0xF2), si además tiene menos de 10 del 298 y hay lugares candidatos. Steam `0xD1DB20`: lo mismo (más un
#   atajo por evento de tipo 2 que el 2013 no tiene). El `rand` es el de MSVC. ⇒ con el `magic` al azar sale ~30 %, y el
#   server puede elegir el porcentaje: sortea él y después busca un `magic` que dé ese resultado en el cliente (el
#   mismo para toda la sala, como siempre). `R2_LUCKY_STAR_CHANCE` (0..100) lo prende; sin él, el 30 % del juego.
UMBRAL_DEL_CLIENTE = 30


def sorteo_del_cliente(magic):
    """El `rand() % 100` que saca el cliente con esta semilla (el primero después del `srand`)."""
    st = (int(magic) * 214013 + 2531011) & 0xFFFFFFFF
    return ((st >> 16) & 0x7FFF) % 100


def sale_con(magic):
    return sorteo_del_cliente(magic) < UMBRAL_DEL_CLIENTE


def chance():
    """El % que pidió el server (`R2_LUCKY_STAR_CHANCE`), o None = dejar el sorteo natural del juego."""
    v = (os.environ.get("R2_LUCKY_STAR_CHANCE") or "").strip()
    try:
        return max(0, min(100, int(v))) if v else None
    except ValueError:
        return None


def elegir_magic(pct=None, azar=random.random):
    """El `magic` del `FF25` LOADGAME. Sin chance pedida: al azar (como siempre). Con chance: decide el server."""
    pct = chance() if pct is None else pct
    nuevo = lambda: struct.unpack("<I", os.urandom(4))[0]             # noqa: E731
    if pct is None:
        return nuevo()
    quiero = azar() * 100 < pct
    for _ in range(4000):                                              # ~30 % / ~70 %: en pocos intentos
        m = nuevo()
        if sale_con(m) == quiero:
            log("LUCKY", f"  ★ chance {pct} % -> la estrella {'SALE' if quiero else 'no sale'} (magic=0x{m:08X})")
            return m
    return nuevo()


def _con():
    """La conexión del hilo a `datos.db`, con las tablas. ⚠ Llamar con `almacen._lock` tomado."""
    c = almacen.conectar()
    if id(c) not in _tablas_ok:
        nueva = not c.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='lucky_star_premios'").fetchone()
        c.executescript(TABLAS)
        cols = {r[1] for r in c.execute("PRAGMA table_info(lucky_star_premios)").fetchall()}
        for col, decl in (("items", "TEXT NOT NULL DEFAULT ''"), ("sexo", "INTEGER NOT NULL DEFAULT -1")):
            if col not in cols:                          # ★ 02-dic: una tabla de antes (sólo Rcoin)
                c.execute(f"ALTER TABLE lucky_star_premios ADD COLUMN {col} {decl}")
        cols = {r[1] for r in c.execute("PRAGMA table_info(lucky_star_log)").fetchall()}
        for col in ("tier", "tipo"):
            if col not in cols:                          # ★ 02-dic: la garantía del set (las filas de antes no cuentan)
                c.execute(f"ALTER TABLE lucky_star_log ADD COLUMN {col} TEXT NOT NULL DEFAULT ''")
        if nueva:
            c.executemany("INSERT INTO lucky_star_premios (tier, tipo, valor, chance) VALUES (?, ?, ?, ?)",
                          [(tier, tipo, valor, ch) for tier, filas in PREMIOS_POR_DEFECTO.items()
                           for tipo, valor, ch in filas])
            log("MAIN", f"lucky star: premios por defecto {PREMIOS_POR_DEFECTO}")
        c.commit()
        _tablas_ok.add(id(c))
    return c


def _anotar(uid, que, llave=0, premio="", tier="", tipo=""):
    """`tier` = de qué llave/opción se abrió · `tipo` = el tipo del premio que SALIÓ en el sorteo (un set repetido que
    se pagó en Rcoin queda `set`: salió un set, y eso reinicia la garantía)."""
    with almacen._lock:
        c = _con()
        c.execute("INSERT INTO lucky_star_log (uid, cuando, que, llave, premio, tier, tipo) VALUES (?, ?, ?, ?, ?, ?, ?)",
                  (int(uid), time.time(), que, int(llave), str(premio)[:200], str(tier or ""), str(tipo or "")))
        c.commit()


def garantia_set():
    """Cuántas de oro sin set hacen falta para la garantía (`R2_LUCKY_GARANTIA`, o `GARANTIA_SET`). 0 = apagada."""
    v = (os.environ.get("R2_LUCKY_GARANTIA") or "").strip()
    try:
        return max(0, int(v)) if v else GARANTIA_SET
    except ValueError:
        return GARANTIA_SET


def oros_sin_set(uid):
    """Cuántas abrió de ORO (juego o launcher) desde el último set que le salió (de cualquier tier)."""
    with almacen._lock:
        r = _con().execute(
            "SELECT COUNT(*) FROM lucky_star_log WHERE uid=? AND que='abrio' AND tier='oro' AND id > "
            "COALESCE((SELECT MAX(id) FROM lucky_star_log WHERE uid=? AND que='abrio' AND tipo='set'), 0)",
            (int(uid), int(uid))).fetchone()
    return int(r[0] or 0)


def ganadas_hoy(uid, ahora=None):
    ahora = time.time() if ahora is None else ahora
    with almacen._lock:
        r = _con().execute("SELECT COUNT(*) FROM lucky_star_log WHERE uid=? AND que='gano' AND cuando>=?",
                           (int(uid), ahora - 86400)).fetchone()
    return int(r[0] or 0)


# ── el inventario ──────────────────────────────────────────────────────────────────────────────────

def cuantas(uid, item):
    """Cuántas unidades tiene de `item`. Una entrada SIN `cant` (comprada antes de que las llaves fueran por cargas)
    cuenta como 1."""
    from .basedatos import db_get_char
    n = 0
    for e in (db_get_char(int(uid)) or {}).get("inventory", []) or []:
        eid = int(e["id"]) if isinstance(e, dict) else int(e)
        if eid == int(item):
            n += max(1, int(e.get("cant", 0) or 0)) if isinstance(e, dict) else 1
    return n


def _ff69(st, item):
    """El TOTAL que tiene de `item` (el armario dibuja la cantidad desde el FF69). Si llegó a 0 no se manda: un count
    0 el cliente lo lee como 1 (`MYRECORD_MANDA_CARGAS`); ahí el cliente ya se lo restó él solo."""
    from .basedatos import db_get_rcoin
    n = cuantas(st.usn, item)
    if n > 0:
        st.send_ff55(0x69, bytes([1]) + struct.pack("<IHI", int(item), n & 0xFFFF, db_get_rcoin(int(st.usn)) & 0xFFFFFFFF),
                     name=f"FF69 lucky star: {n} del {item}")


# ── ganarla (FF28 byte 56 → FFC6) ─────────────────────────────────────────────────────────────────

def al_fin_de_carrera(st, data):
    """El `FF28` C→S: si trae la estrella agarrada, se la acredita YA en la base (si se cae antes de volver a la sala,
    no la pierde) y el `FFC6` queda para cuando vuelva del cartel (`al_volver`)."""
    if len(data) <= BYTE_FF28 or data[BYTE_FF28] != 1:
        return None
    uid = int(getattr(st, "usn", 0) or 0)
    if not uid or getattr(st, "slot_espectador", None) is not None or not getattr(st, "en_carrera", False):
        log("LOBBY", f"  ⚠ LUCKY STAR: byte 56 = 1 de usn={uid} fuera de una carrera propia -> no se da")
        return None
    from .basedatos import db_add_inventory
    if cuantas(uid, ESTRELLA) >= TOPE_ESTRELLAS:
        res = GANO_TIENE_10
    elif ganadas_hoy(uid) >= TOPE_POR_DIA:
        res = GANO_ERROR
        log("LOBBY", f"  ⛔ LUCKY STAR: usn={uid} ya ganó {TOPE_POR_DIA} en 24 h -> no se da (¿cliente tocado?)")
    else:
        db_add_inventory(uid, ESTRELLA, 0, cant=1)
        _anotar(uid, "gano")
        res = GANO_OK
    st.lucky_pendiente = res
    log("LOBBY", f"  ★ LUCKY STAR: usn={uid} la agarró -> res {res} (tiene {cuantas(uid, ESTRELLA)}); el FFC6 al volver")
    return res


def al_volver(st):
    """Al volver del cartel (el `FF13` que apaga `en_carrera`): el `FFC6` pendiente."""
    res = getattr(st, "lucky_pendiente", None)
    if res is None:
        return
    st.lucky_pendiente = None
    st.send_ff55(0xC6, bytes([res & 0xFF]), name=f"FFC6 lucky star (res {res})")
    if res == GANO_OK:
        _ff69(st, ESTRELLA)


# ── abrirla (FFC7) ────────────────────────────────────────────────────────────────────────────────

def premios(tier=None, todos=False):
    with almacen._lock:
        q = "SELECT * FROM lucky_star_premios" + (" WHERE tier=?" if tier else "") + " ORDER BY tier, id"
        filas = _con().execute(q, (tier,) if tier else ()).fetchall()
    out = [dict(r) for r in filas]
    return out if todos else [f for f in out if f["activo"]]


def piezas_de(f):
    """Las prendas de un premio de ropa (una, o las del set)."""
    if f["tipo"] == "set":
        return [int(x) for x in str(f.get("items") or "").split(",") if x.strip()]
    return [int(f["item"])] if f["tipo"] == "item" and int(f["item"] or 0) else []


def sortear(tier, rnd=random, sexo=None, tipo=None):
    """Un premio del tier, por peso. Con `sexo` (0/1), sólo los de ese sexo y los de cualquiera (-1). Con `tipo`, sólo
    los de ese tipo (la garantía: `set`)."""
    filas = [f for f in premios(tier) if int(f["chance"]) > 0
             and (sexo is None or int(f.get("sexo", -1)) in (-1, int(sexo)))
             and (tipo is None or f["tipo"] == tipo)]
    if not filas:
        return None
    x = rnd.uniform(0, sum(int(f["chance"]) for f in filas))
    for f in filas:
        x -= int(f["chance"])
        if x <= 0:
            return f
    return filas[-1]


def poner_premios(tier, filas):
    """Reemplaza los premios de un tier (para el panel / el Coordinador / la carga de la temporada)."""
    from . import shop_catalog
    if tier not in TIERS:
        raise ValueError(f"tier «{tier}»: tiene que ser uno de {', '.join(TIERS)}")
    limpias = []
    for f in filas or []:
        tipo = str(f.get("tipo") or "rcoin")
        if tipo not in TIPOS:
            raise ValueError(f"premio «{tipo}»: tiene que ser uno de {', '.join(TIPOS)}")
        valor, chance = int(f.get("valor") or 0), int(f.get("chance", 1) or 0)
        item, dias, sexo = int(f.get("item") or 0), int(f.get("dias") or 0), int(f.get("sexo", -1))
        items = [int(x) for x in (f.get("items") or [])]
        if not 0 <= chance <= 1_000_000 or sexo not in SEXOS or not 0 <= dias <= 3650:
            raise ValueError(f"chance {chance} / sexo {sexo} / días {dias}: fuera de rango")
        if tipo in ("rcoin", "exp") and not 1 <= valor <= 1_000_000:
            raise ValueError(f"{tipo} {valor}: fuera de rango")
        if tipo == "item":
            items = [item]
        if tipo in ("item", "set"):
            if not 1 <= len(items) <= 12:
                raise ValueError(f"{tipo}: entre 1 y 12 prendas")
            falta = [x for x in items if not shop_catalog.get(x)]
            if falta:
                raise ValueError(f"{tipo}: {falta[:3]} no están en la tienda")
            item = item or items[0]
        limpias.append((tier, tipo, valor, item, ",".join(map(str, items)) if tipo == "set" else "", dias, sexo,
                        chance, 1 if f.get("activo", True) else 0))
    if len(limpias) > 400:
        raise ValueError("Como mucho 400 premios por llave.")
    with almacen._lock:
        c = _con()
        c.execute("DELETE FROM lucky_star_premios WHERE tier=?", (tier,))
        c.executemany("INSERT INTO lucky_star_premios (tier, tipo, valor, item, items, dias, sexo, chance, activo) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)", limpias)
        c.commit()
    return premios(tier, todos=True)


def armar_ffc7(res, llave, premio=0, vence_wire=0):
    p = struct.pack("<BII", res & 0xFF, int(llave) & 0xFFFFFFFF, int(premio) & 0xFFFFFFFF)
    return p + struct.pack("<I", int(vence_wire) & 0xFFFFFFFF) if res == RES_OK else p


def leer_ffc7(data):
    return struct.unpack_from("<I", data, 0)[0] if len(data) >= 4 else None


def _ya_tiene(uid, iid, vence):
    """¿Darle `iid` (que vencería en `vence`, 0 = permanente) no le cambiaría nada? Lo que va por cargas y los packs
    nunca son «repetidos»; un set de la tienda se mira pieza por pieza."""
    from . import shop_catalog
    from .basedatos import compute_expiry, db_get_char
    from .catalogo import desempacar_pack, tiene_cargas
    if shop_catalog.es_set(iid):
        cont = shop_catalog.contenido_de_set(iid) or []
        return bool(cont) and all(_ya_tiene(uid, it, compute_expiry(shop_catalog.period_code(c))) for it, c in cont)
    if tiene_cargas(iid) or desempacar_pack(iid)[1] > 0:
        return False
    for e in (db_get_char(int(uid)) or {}).get("inventory") or []:
        eid = int(e.get("id", 0)) if isinstance(e, dict) else int(e)
        if eid == int(iid):
            cur = int(e.get("exp", 0) or 0) if isinstance(e, dict) else 0
            return cur == 0 or (bool(vence) and cur >= int(vence))
    return False


def es_repetido(uid, f, vence=0):
    """¿El premio de ropa `f` ya lo tiene entero? (la prenda, o TODAS las del set). Rcoin / EXP nunca."""
    piezas = piezas_de(f)
    return f["tipo"] in ("item", "set") and bool(piezas) and all(_ya_tiene(uid, i, vence) for i in piezas)


def _entregar(uid, f, st=None):
    """Da el premio `f`. -> {icono, texto, saldo (Rcoin), exp, lista (lo que entró al inventario), repetido}.
    Con `st` (el juego) el premio se ve en el popup del FFC7 y la ropa entra SIN otro cartel; sin `st` (el launcher)
    la ropa avisa en vivo con su FF54 «Ha recibido … de Lucky Star» o queda el aviso para cuando entre.
    ★ Ropa que ya tiene: Rcoin (`REPETIDO_RCOIN_ITEM` / `_SET`) con su cajita, y `repetido` = el tipo que salió."""
    from .basedatos import db_add_exp, db_add_rcoin
    tipo, valor = f["tipo"], int(f["valor"] or 0)
    out = {"icono": 0, "texto": "", "saldo": None, "exp": None, "lista": [], "repetido": None}
    dias = int(f.get("dias") or 0)
    vence = int(time.time() + dias * 86400) if dias else 0
    if tipo in ("item", "set") and es_repetido(uid, f, vence):
        out["repetido"] = tipo
        valor = REPETIDO_RCOIN_SET if tipo == "set" else REPETIDO_RCOIN_ITEM
        tipo = "rcoin"
    if tipo == "rcoin":
        out["saldo"] = int(db_add_rcoin(uid, valor))
        try:
            from .cupon import iconos_rcoin
            out["icono"] = iconos_rcoin().get(valor, 0)
        except Exception as e:                           # noqa: BLE001  (sin tienda: el popup sale sin ícono)
            log("LOBBY", f"  ⚠ LUCKY STAR: sin el ícono de {valor} Rcoin: {e!r}")
        out["texto"] = f"rcoin {valor}"
        if out["repetido"]:
            out["texto"] = f"repetido {f['tipo']} {','.join(map(str, piezas_de(f)))} -> rcoin {valor}"
    elif tipo == "exp":
        out["exp"] = int(db_add_exp(uid, valor))
        from . import shop_catalog
        out["icono"] = ICONO_EXP if shop_catalog.get(ICONO_EXP) else 0
        out["texto"] = f"exp {valor}"
    else:
        from .catalogo import entregar_compra
        from .regalo import piezas
        for iid in piezas_de(f):
            out["lista"] += piezas(iid, vence, entregar_compra(uid, iid, vence))
        out["icono"] = int(f.get("item") or 0) or (piezas_de(f) or [0])[0]
        out["texto"] = f"{tipo} {','.join(map(str, piezas_de(f)))}" + (f" {dias} días" if dias else " permanente")
    return out


def abrir_para(uid, llave, st=None, tier=None):
    """Abrir una Lucky Star: el corazón que comparten el juego (`abrir`, con `llave`) y el launcher (con `tier`, SIN
    llave: ★ 02-dic, Eñeños: «en el launcher directamente que se puedan abrir gratis»). Bajo UN candado: dos pedidos
    a la vez (el juego y el launcher, o dos clics) no gastan la misma estrella dos veces.
    -> {res, …}; con res 0 además {premio, llave, tier, icono, texto, saldo, exp, lista}."""
    from .basedatos import db_add_inventory, db_del_inventory, db_get_char
    uid = int(uid or 0)
    con_llave = tier is None
    with _abrir_lock:
        if con_llave:
            if llave is None or llave not in LLAVES or not uid or cuantas(uid, llave) < 1:
                return {"res": RES_SIN_LLAVE}
            tier = LLAVES[llave]
        elif tier not in TIERS or not uid:
            return {"res": RES_ERROR}
        if cuantas(uid, ESTRELLA) < 1:
            return {"res": RES_SIN_ESTRELLA}
        sexo = int((db_get_char(uid) or {}).get("gender", 0) or 0)
        premio, garantia = None, False
        g = garantia_set()
        if tier == "oro" and g and oros_sin_set(uid) >= g:
            premio = sortear(tier, sexo=sexo, tipo="set")        # (sin sets de su sexo: el sorteo normal)
            garantia = premio is not None
        premio = premio or sortear(tier, sexo=sexo)
        if not premio:
            return {"res": RES_ERROR}
        if con_llave and not db_del_inventory(uid, llave):
            return {"res": RES_ERROR}                    # (no debería: se acaba de contar)
        if not db_del_inventory(uid, ESTRELLA):
            if con_llave:
                db_add_inventory(uid, llave, 0, cant=1)
            return {"res": RES_ERROR}
        try:
            out = _entregar(uid, premio, st)
        except Exception as e:                           # noqa: BLE001  ⛔ si no se pudo dar, se devuelve lo gastado
            if con_llave:
                db_add_inventory(uid, llave, 0, cant=1)
            db_add_inventory(uid, ESTRELLA, 0, cant=1)
            log("LOBBY", f"  ⛔ LUCKY STAR: usn={uid} premio {premio.get('tipo')} no se pudo dar ({e!r}): "
                         f"lo gastado vuelve")
            return {"res": RES_ERROR}
        _anotar(uid, "abrio", llave if con_llave else 0,
                out["texto"] + (" (garantía)" if garantia else "") + ("" if con_llave else " (launcher)"),
                tier=tier, tipo=premio["tipo"])
    if garantia:
        log("LOBBY", f"  ★ LUCKY STAR: usn={uid} {g} de oro sin set -> GARANTÍA: {out['texto']}")
    out.update(res=RES_OK, premio=premio, llave=llave if con_llave else 0, tier=tier, garantia=garantia)
    return out


def _avisar_saldos(st, r):
    """FFAB (Rcoin) / FFB9 (exp) con los totales nuevos."""
    if r.get("saldo") is not None:
        st.send_ff55(0xAB, struct.pack("<I", r["saldo"] & 0xFFFFFFFF), name=f"FFAB saldo {r['saldo']} (lucky star)")
    if r.get("exp") is not None and SYNC_EXP_FFB9:
        st.send_ff55(0xB9, struct.pack("<I", r["exp"] & 0xFFFFFFFF), name=f"FFB9 exp {r['exp']} (lucky star)")


def abrir(st, data):
    """C→S `FFC7 [u32 llave]`. Contesta SIEMPRE el `FFC7` (el cliente queda esperándolo)."""
    from .basedatos import _exp_to_wire
    from .regalo import SIN_POPUP, armar_ffce
    uid = int(getattr(st, "usn", 0) or 0)
    llave = leer_ffc7(data)
    r = abrir_para(uid, llave, st=st)
    if r["res"] != RES_OK:
        st.send_ff55(0xC7, armar_ffc7(r["res"], llave or 0), name=f"FFC7 lucky star: no (res {r['res']}, llave {llave})")
        log("LOBBY", f"  ⚠ LUCKY STAR: usn={uid} abrir con la llave {llave} -> res {r['res']}")
        return r["res"]
    st.send_ff55(0xC7, armar_ffc7(RES_OK, llave, r["icono"], _exp_to_wire(0)),
                 name=f"FFC7 lucky star: llave {llave} ({r['tier']}) -> {r['texto']} (ícono {r['icono']})")
    for it, vence, cant in r["lista"]:                   # la ropa entra al inventario sin otro cartel (el popup es el FFC7)
        st.send_ff55(0xCE, armar_ffce(it, _exp_to_wire(vence), cant, tipo=SIN_POPUP), name=f"FFCE lucky star: {it}")
    _avisar_saldos(st, r)
    for it in (llave, ESTRELLA):
        _ff69(st, it)
    log("LOBBY", f"  ★ LUCKY STAR: usn={uid} abrió con la llave {llave} ({r['tier']}) -> {r['texto']}")
    return r["res"]


def abrir_desde_launcher(uid, tier):
    """Abrir desde el launcher, eligiendo el `tier` (bronce/plata/oro) SIN llave: el MISMO sorteo y el mismo candado
    que el juego. Si está conectado y fuera de carrera, el juego se entera en vivo (saldo, exp, estrellas); la ropa
    avisa con su FF54 o queda para cuando entre. -> dict para la API (sin la conexión)."""
    from .regalo import avisar_en_vivo
    from .salas import CONEXIONES
    r = abrir_para(uid, None, st=None, tier=tier)
    if r["res"] != RES_OK:
        return {"res": r["res"]}
    if r["lista"]:
        avisar_en_vivo(int(uid), r["lista"], de="Lucky Star", motivo="lucky star", item=r["icono"])
    c = CONEXIONES.get(int(uid))
    if c is not None and not getattr(c, "cerrado", False) and not getattr(c, "en_carrera", False):
        _avisar_saldos(c, r)
        _ff69(c, ESTRELLA)
    p = r["premio"]
    log("LOBBY", f"  ★ LUCKY STAR (launcher): usn={uid} abrió una ({r['tier']}, sin llave) -> {r['texto']}")
    if r["repetido"]:                                    # ★ lo que se le DIO (Rcoin), y aparte qué ropa repetida salió
        return {"res": RES_OK, "tier": r["tier"], "tipo": "rcoin",
                "valor": REPETIDO_RCOIN_SET if r["repetido"] == "set" else REPETIDO_RCOIN_ITEM, "items": [],
                "icono": r["icono"], "saldo": r["saldo"], "exp": r["exp"], "garantia": r["garantia"],
                "repetido": {"tipo": p["tipo"], "items": piezas_de(p)}}
    return {"res": RES_OK, "tier": r["tier"], "tipo": p["tipo"], "valor": int(p["valor"] or 0),
            "items": piezas_de(p), "icono": r["icono"], "saldo": r["saldo"], "exp": r["exp"],
            "garantia": r["garantia"], "repetido": None}


def estado(uid):
    """Para el launcher: cuántas estrellas tiene y qué da cada opción (sin llave)."""
    da = {"bronce": "exp", "plata": "rcoin", "oro": "ropa"}
    return {"estrellas": cuantas(uid, ESTRELLA),
            "opciones": [{"tier": t, "da": da[t], "hay": bool(premios(t))} for t in TIERS]}


def h_ffc7(st, cmd, data):
    """La ruta del `despacho` (FFC7)."""
    return abrir(st, data)
