# -*- coding: utf-8 -*-
"""mision_coop — la MISIÓN Nº 20 COOPERATIVA: atrapar al gorila con GMs de ayudantes (04-dic-2026, PROTOTIPO).

Pedido: la misión 20 (máscara 0x40, `MISIONES_PROPIAS`) como «Carrera de picnic» pero en el modo cooperativo del
gorila, y SIN pasar por crear sala. El motor de misiones del cliente no tiene ese modo (es de sala), así que la arma
el server, con el mismo molde que `grupo.py` (`.grupo`):
    1. una sala cooperativa nueva (`room_colab`), el jugador de anfitrión
    2. `MISION_COOP["npcs"]` ayudantes en los asientos libres (los NPC de `.npc`), con nombre de GM
    3. el `FF11` de «entraste» SIN pedido (como `.grupo`; ⚠ sin medir en el cliente todavía)
    4. a los `largada_s` el server aprieta START él solo (`h_30_ff24`, el del botón)
    5. si atrapan al gorila (`lobby_carrera`, «CAPTURA») -> la misión queda hecha y se paga (`db_mision_propia_hecha`)
El gorila necesita de 3 a 6 ocupantes (`coop_puede_arrancar`, `0x568118`): por eso los ayudantes NO son opcionales.
⚠ Los ayudantes sólo JUEGAN con `CHASE_NPC_REALISTA` (hoy atado a `R2_CONSOLA_GM`): por ahora, sólo en local.
Disparadores: `.mision20` / `.m20` (consola de desarrollo; `.gorila` ya era otro comando) y, después, la tarjeta de la misión 20 (la dll).
"""
import random
import threading
import time

from .registro import log

SALAS_MISION = {}          # room_id -> máscara de la misión que se juega ahí
FIN_PENDIENTE = {}         # usn -> [cuándo, rcoin, exp, ítem, listo]: «¡Misión cumplida!» que la dll todavía no mostró
ESPERA_SALIDA = {}         # usn -> [conexión, sala, veces en el lobby]: «Salir» de «Misión Cumplida» no manda FF12


def nicks_npc(rid):
    """Los nombres de los ayudantes de una sala de misión (o None si no es de misión)."""
    if rid not in SALAS_MISION:
        return None
    from .ajustes import MISION_COOP
    return list(MISION_COOP.get("nombres") or [])


def _subir(c, rid, asiento):
    """Lo saca de donde esté y lo sienta en la sala de la misión (cooperativa). -> el asiento o None."""
    from .ajustes import MODE_VELOCIDAD
    from .lobby_salas import sacar_de_la_sala_anterior
    from .salas import sentar_jugador
    from . import charla
    sacar_de_la_sala_anterior(c, "ir a la misión cooperativa", menos=rid)
    charla.salir(c, "se fue a la misión cooperativa")
    c.lugar_tipo = None
    c.room_id = rid
    c.sala_poblada = None
    c.room_name = SALA_NOMBRE()
    c.room_mode = MODE_VELOCIDAD
    c.room_colab, c.room_boss = True, False
    c.room_tipo = 0x0D
    c.ghost = False
    return sentar_jugador(c, rid, asiento)


# ★ 04-dic (usuario): EL PREMIO Y EL LÍMITE DIARIO
#   · RCoin (`MISION_COOP["rcoin"]`) para todos los que atrapan al mono · exp nunca
#   · el ÍTEM RARO (`item_raro`) UNA sola vez por cuenta, la primera vez con PD >= `pd_raro` (la PD llega en el
#     reporte de la carrera, ~1 s DESPUÉS de la captura: por eso «Misión Cumplida» espera a `al_reportar`)
#   · después de cobrar, `cada_h` horas sin poder entrar (contadas desde ESA captura, no a hora fija)
def _cfg():
    from .ajustes import MISION_COOP
    return MISION_COOP


# ⚠ El personaje se guarda en tablas FIJAS (`almacen.char_a_filas`): una clave nueva en el dict se pierde al guardar.
#   Por eso el límite diario y el ítem raro viven en su propia tabla, en la misma base (`datos.db`).
_TABLA = """CREATE TABLE IF NOT EXISTS mision_coop_premios (
    uid INTEGER NOT NULL, mascara INTEGER NOT NULL,
    ultima REAL NOT NULL DEFAULT 0,      -- cuándo cobró por última vez (time.time())
    raro INTEGER NOT NULL DEFAULT 0,     -- el ítem raro que ya se llevó (0 = ninguno)
    PRIMARY KEY (uid, mascara))"""


def _fila(usn, mask):
    from . import almacen
    with almacen._lock:
        c = almacen.conectar()
        c.execute(_TABLA)
        f = c.execute("SELECT ultima, raro FROM mision_coop_premios WHERE uid=? AND mascara=?",
                      (int(usn), int(mask))).fetchone()
    return (float(f[0]), int(f[1])) if f else (0.0, 0)


def _poner(usn, mask, **campos):
    from . import almacen
    with almacen._lock:
        c = almacen.conectar()
        with c:
            c.execute(_TABLA)
            c.execute("INSERT OR IGNORE INTO mision_coop_premios (uid, mascara) VALUES (?, ?)", (int(usn), int(mask)))
            for k, v in campos.items():
                c.execute(f"UPDATE mision_coop_premios SET {k}=? WHERE uid=? AND mascara=?", (v, int(usn), int(mask)))


def falta_para_jugar(usn, mask):
    """Segundos que le faltan a `usn` para poder volver a jugar la misión `mask` (0 = puede)."""
    ultima, _ = _fila(usn, mask)
    return max(0, int(ultima + float(_cfg().get("cada_h", 24)) * 3600 - time.time()))


def _marcar_diaria(usn, mask):
    _poner(usn, mask, ultima=time.time())


def _dar_raro(usn, mask):
    """El ítem raro, una vez por cuenta. -> el id que se dio, o 0."""
    item = _cfg().get("item_raro")
    if not item:
        return 0
    if _fila(usn, mask)[1]:
        return 0
    from .basedatos import db_add_inventory
    _poner(usn, mask, raro=int(item))
    db_add_inventory(usn, int(item))
    return int(item)


def al_reportar(st, pd, milesimas):
    """El reporte de la carrera (`lobby_carrera`, el del cartel): trae la PD -> ítem raro, y ya se puede mostrar el final."""
    usn = getattr(st, "usn", 0)
    p = FIN_PENDIENTE.get(usn)
    if not p or p[4]:
        return
    fina = int(pd) * 1000 + int(milesimas or 0)
    umbral = int(round(float(_cfg().get("pd_raro", 92)) * 1000))
    rid = getattr(st, "room_id", None)
    mask = SALAS_MISION.get(rid, int(_cfg().get("mascara", 0x40)))
    item = _dar_raro(usn, mask) if fina >= umbral else 0
    p[3], p[4] = item, True
    log("LOBBY", f"  🦍 MISIÓN COOP: usn={usn} PD {fina / 1000:.3f} % (umbral {umbral / 1000:.0f} %) -> "
                 + (f"ÍTEM RARO {item} entregado" if item else
                    ("sin ítem raro configurado" if not _cfg().get("item_raro") and fina >= umbral else "sin ítem raro")))


def SALA_NOMBRE():
    from .ajustes import MISION_COOP
    return MISION_COOP.get("sala", "Misión: ¡Atrapa al gorila!")


def llevar(st):
    """Arma la sala de la misión, sienta a `st` y a los ayudantes, le manda el FF11 sin pedido y programa la largada."""
    from .ajustes import HOST_SLOT, MISION_COOP, ORDEN_ASIENTOS
    from .salas import mesa_de, nuevo_roomid, poner_anfitrion, poner_npcs, registrar_sala
    if not getattr(st, "usn", 0):
        return ["sin personaje"]
    _mask = int(MISION_COOP.get("mascara", 0x40))
    _falta = falta_para_jugar(st.usn, _mask)
    if _falta > 0:
        _h, _m = _falta // 3600, (_falta % 3600) // 60
        # ⚠ 04-dic 23:56: con el FF46 de aviso, apretada la tarjeta bloqueada, el cliente se cerró. Ahora la tarjeta
        #   tiene CANDADO (la dll, con los segundos del FFFC): si igual llega el pedido, se ignora en silencio.
        return [f"BLOQUEADA: ya la cobró, faltan {_h} h {_m} min"]
    _desde, _hasta = MISION_COOP.get("salas") or (1, 0x7FF)
    rid = nuevo_roomid(_desde, _hasta) or nuevo_roomid()     # ★ 09-dic: número alto, aparte de las salas normales
    st.mision_coop_pagada = None                    # rid se REUSA: la marca de la sala anterior no vale
    st.mision_coop_fin = None
    a = _subir(st, rid, HOST_SLOT)
    if a is None:
        return ["no pude sentarte en la sala de la misión"]
    poner_anfitrion(rid, st.usn)
    SALAS_MISION[rid] = int(MISION_COOP.get("mascara", 0x40))
    tomados = set(mesa_de(rid))
    n = max(2, min(int(MISION_COOP.get("npcs", 3)), 5))          # 3..6 ocupantes en total
    ayudantes = [s for s in ORDEN_ASIENTOS if s not in tomados][:n]
    poner_npcs(rid, ayudantes)
    st.ghost, st.ghost_slots = True, ayudantes
    registrar_sala(st)
    try:                                    # canciones Luna, no las de la licencia del anfitrión
        from .salas import poner_dificultad
        poner_dificultad(rid, int(MISION_COOP.get("banda", 5)))
        if MISION_COOP.get("pista") is not None:      # Campo de Invierno (stage_lt.txt Index 12, back12)
            from .salas import poner_seleccion
            poner_seleccion(rid, pista_coop=int(MISION_COOP["pista"]))
    except Exception as e:                  # noqa: BLE001
        log("LOBBY", f"  ⚠ MISIÓN COOP: no pude fijar la banda: {e!r}")
    st.send_ff55(0x11, bytes([a & 0xFF, 0x0D]),
                 name=f"FF11 ENTERROOM SIN PEDIDO -> misión cooperativa, sala {rid}, asiento {a}")
    espera = float(MISION_COOP.get("largada_s", 12))
    log("LOBBY", f"  🦍 MISIÓN COOP: sala {rid} para usn={st.usn} (asiento {a}) · ayudantes en {ayudantes} "
                 f"{nicks_npc(rid)} · máscara 0x{SALAS_MISION[rid]:04X} · largada {espera:.1f} s tras el FF13")

    hecho = []

    def largar():
        if hecho:                                   # ★ sale UNA vez (el FF13 o el reserva, el que llegue primero)
            return
        hecho.append(1)
        st.mision_coop_largar = None
        if getattr(st, "room_id", None) != rid or getattr(st, "cerrado", False):
            log("LOBBY", f"  🦍 MISIÓN COOP: la sala {rid} ya no es la del jugador -> no se larga")
            return
        try:
            from .lobby_carrera import h_30_ff24
            log("LOBBY", f"  🦍 MISIÓN COOP: LARGADA de la sala {rid} (el server aprieta START)")
            h_30_ff24(st, 0x24, b"")
        except Exception as e:                      # noqa: BLE001
            log("LOBBY", f"  ⚠ MISIÓN COOP: la largada falló: {e!r}")
            return
        threading.Thread(target=_ayudar, args=(st, rid, list(ayudantes)), daemon=True).start()
    # ★ 05-dic · «al hacer click a la misión, directo a la carrera»: el START sale cuando el cliente YA ESTÁ en la
    #   sala, que es cuando pide el FF13 (`h_19_ff13` -> `al_entrar`), a `largada_s` de eso. Con un reloj fijo desde
    #   el FF11 (0,5 s) el LOADGAME le llegó antes de terminar de entrar: su FF13 llegó DESPUÉS y el cliente se cayó.
    #   El reloj de abajo es sólo de reserva, por si el FF13 nunca llega.
    st.mision_coop_largar = (rid, largar)
    threading.Timer(float(MISION_COOP.get("largada_reserva_s", 8)), largar).start()
    return [f"misión cooperativa: sala {rid}, {len(ayudantes)} GM ayudantes · largada {espera:.1f} s tras entrar"]


def al_entrar(st):
    """Lo llama `h_19_ff13`: el cliente ya entró a la sala de la misión (pidió el FF13) -> la largada, en `largada_s`."""
    pend = getattr(st, "mision_coop_largar", None)
    if not pend or getattr(st, "room_id", None) != pend[0] or getattr(st, "en_carrera", False):
        return False
    from .ajustes import MISION_COOP
    espera = float(MISION_COOP.get("largada_s", 0.5))
    log("LOBBY", f"  🦍 MISIÓN COOP: el cliente ya está en la sala {pend[0]} (FF13) -> START en {espera:.1f} s")
    threading.Timer(espera, pend[1]).start()
    return True


def al_atrapar(c):
    """Lo llama `lobby_carrera` en la CAPTURA del gorila, una vez por jugador de verdad de la sala."""
    rid = getattr(c, "room_id", None)
    mask = SALAS_MISION.get(rid)
    usn = getattr(c, "usn", 0)
    if mask is None or not usn or getattr(c, "mision_coop_pagada", None) == rid:
        return
    c.mision_coop_pagada = rid
    from .basedatos import db_add_rcoin
    from .misiones import db_mision_propia_hecha
    from .ajustes import MISION_COOP
    db_mision_propia_hecha(usn, mask)               # la tarjeta queda «hecha»; el premio es el de abajo
    if falta_para_jugar(usn, mask) > 0:             # (no debería: no lo dejamos entrar) -> sin premio
        primera, rc, ex = False, 0, 0
    else:
        primera, rc, ex = True, int(MISION_COOP.get("rcoin", 0) or 0), 0    # ★ exp nunca
        if rc:
            db_add_rcoin(usn, rc)
        _marcar_diaria(usn, mask)
    from .salas import CARRERAS, _mesa_lock
    with _mesa_lock:                         # el tablero se arma DESPUÉS de la captura: sale vacío
        CARRERAS.setdefault(rid, {})["cajas"] = [(0, 0, 0)] * 6
    # el final va cuando el cliente VUELVE a la sala (su FF13): el FF20 en plena carrera lo ignoró (medido 04-dic)
    c.mision_coop_fin = (rid, mask, primera, rc, ex)
    # ★ «Misión Cumplida» EN LA CARRERA, al atraparlo (usuario: «eso debería salir en la partida»).
    #   ⚠ El 04-dic 21:49 abierto acá el cliente se quedó en el cartel y nunca volvió a la sala: falta saber qué hace
    #   su botón «Salir». `popup_en_carrera: False` = sale en el lobby, después del FF12 (probado 22:21, anda).
    if MISION_COOP.get("popup_en_carrera", True):
        FIN_PENDIENTE[usn] = [time.time(), int(rc if primera else 0), 0, 0, not primera]   # espera la PD (al_reportar)
        ESPERA_SALIDA[usn] = [c, rid, 0]
    log("LOBBY", f"  🦍 MISIÓN COOP 0x{mask:04X}: usn={usn} ATRAPÓ al gorila -> "
                 + (f"HECHA por primera vez: +{rc} RCoin, +{ex} exp" if primera else "ya estaba hecha: sin premio"))


def _ayudar(st, rid, ayudantes):
    """Los GM ayudantes TIRAN ÍTEMS mientras dura la carrera: granada / tortuga al gorila (destino 252), jetpack al
    jugador, impulsores propios. Es el mismo `FF4E sub=0x01` que relevamos de un jugador:
    `A = (destino << 24) | (emisor << 16) | (id << 8)`, B = 0 (como los NPC de `npc_carrera`)."""
    from .ajustes import COOP_DESTINO_GORILA, MISION_COOP
    from .carrera import anotar_efecto
    from .salas import CARRERAS, _mesa_lock
    items = MISION_COOP.get("items") or []
    if not items or not ayudantes:
        return
    t0 = time.time()
    while not getattr(st, "en_carrera", False):              # el LOADGAME sale tras el START
        if time.time() - t0 > 30 or getattr(st, "room_id", None) != rid or getattr(st, "cerrado", False):
            return
        time.sleep(0.5)
    t_go = time.time() + float(MISION_COOP.get("items_desde_s", 15))
    # ★ sólo usan lo que AGARRARON: cada GM pasa por una caja cada `cajas_cada_s` (como `npc_carrera`,
    #   NPC_CAJA_CADA = 600 cuadros ≈ 10 s), la agarra con `acierto`, guarda hasta 2 (los casilleros de un
    #   jugador; lleno ⇒ se pierde el más viejo) y la usa `usar_tras_s` después.
    c_lo, c_hi = MISION_COOP.get("cajas_cada_s", (6, 14))
    u_lo, u_hi = MISION_COOP.get("usar_tras_s", (2, 6))
    acierto = float(MISION_COOP.get("acierto", 0.85))
    # ★ 04-dic (usuario): «no tiran ítems desde empezar: tienen que chocar con la caja». El server no ve a los
    #   NPC (se mueven dentro del cliente), pero SÍ ve el avance del jugador (`FF4E sub=0x05`) y los NPC corren a
    #   su lado: cada vez que el jugador cruza una fila de cajas (`cajas_avance` = primera, cada cuánto), cada GM
    #   choca la suya (con `acierto`) un poquito antes o después. Sin avance (no llegó nunca) -> por tiempo, como antes.
    from .carrera import avance_de
    f0, f_cada = MISION_COOP.get("cajas_avance", (120, 110))
    fila_sig = {sl: float(f0) for sl in ayudantes}
    choque = {}                                     # sl -> cuándo choca la caja de la fila que ya cruzó el jugador
    prox_caja = {sl: t_go + random.uniform(2, c_hi) for sl in ayudantes}
    tiene = {sl: [] for sl in ayudantes}            # [(id, a quién, listo_en)]
    usados = 0
    av0 = None
    log("LOBBY", f"  🦍 MISIÓN COOP: los GM {ayudantes} agarran cajas al cruzar las filas (avance {f0}, cada {f_cada})")
    # ★ 09-dic `rid in SALAS_MISION`: si la sala se cerró (el jugador se cayó), los ayudantes paran. Antes seguían
    #   ~1,5 min tirando ítems a una conexión muerta («no pude mandar el ítem del GM: Bad file descriptor»).
    while (getattr(st, "en_carrera", False) and getattr(st, "room_id", None) == rid and rid in SALAS_MISION
           and not getattr(st, "cerrado", False) and time.time() - t0 < 600):
        with _mesa_lock:
            if (CARRERAS.get(rid) or {}).get("cajas"):              # ya lo atraparon: se terminó
                break
        ahora = time.time()
        av = avance_de(rid).get(getattr(st, "room_slot", None))
        if av is not None:                          # relativo a dónde arrancó (no se sabe si la largada es 0)
            if av0 is None:
                av0 = av
            av -= av0
        for sl in ayudantes:
            agarra = False
            if av is not None:
                if sl not in choque and av >= fila_sig[sl]:
                    choque[sl] = ahora + random.uniform(0, 1.5)
                    fila_sig[sl] += float(f_cada)
                if sl in choque and ahora >= choque[sl]:
                    choque.pop(sl)
                    agarra = True
            elif ahora >= prox_caja[sl] and ahora - t0 > 45:        # nunca llegó el avance: por tiempo
                prox_caja[sl] = ahora + random.uniform(c_lo, c_hi)
                agarra = True
            if agarra and random.random() < acierto:
                ef, aquien, _ = random.choices(items, weights=[w for *_, w in items])[0]
                if len(tiene[sl]) >= 2:
                    tiene[sl].pop(0)
                tiene[sl].append((ef, aquien, ahora + random.uniform(u_lo, u_hi)))
                log("LOBBY", f"  🦍 GM slot {sl} chocó la caja (avance del jugador {av if av is None else round(av)}): ítem {ef}")
            if not tiene[sl] or ahora < tiene[sl][0][2]:
                continue
            ef, aquien, _ = tiene[sl].pop(0)
            if getattr(st, "cerrado", False) or getattr(st, "room_id", None) != rid:
                break                                   # se fue / se cayó en plena carrera (22:48, 04-dic)
            destino = {"gorila": COOP_DESTINO_GORILA, "jugador": getattr(st, "room_slot", None)}.get(aquien, sl)
            if destino is None:
                continue
            A = ((destino & 0xFF) << 24) | ((sl & 0xFF) << 16) | ((ef & 0xFF) << 8)
            try:
                st.send_ff4e(0x01, A, 0, name=f"ítem {ef} del GM {sl} a {destino}")
                anotar_efecto(rid, sl, destino, ef)
                usados += 1
                log("LOBBY", f"  🦍 GM slot {sl} usó el ítem {ef} -> "
                             + ("al GORILA" if destino == COOP_DESTINO_GORILA else f"slot {destino}"))
            except Exception as e:                  # noqa: BLE001
                log("LOBBY", f"  ⚠ MISIÓN COOP: no pude mandar el ítem del GM {sl}: {e!r}")
        time.sleep(0.5)
    log("LOBBY", f"  🦍 MISIÓN COOP: los GM dejaron de tirar ítems ({usados} usados)")


def _cartel(c, texto):
    """`FF46` NOTICE (el del megáfono, `chat.py` `.horn`) sólo a `c`: un cartel con texto libre."""
    import struct
    de, tx = b"SERVER", texto.encode("cp1252", "replace")[:120]
    c.send_ff55(0x46, bytes([1]) + struct.pack("<I", 0) + bytes([len(de)]) + de + bytes([len(tx)]) + tx,
                name=f"FF46 NOTICE (misión) {texto!r}")


def al_volver(c):
    """Lo llama `h_19_ff13` cuando el cliente vuelve de la carrera (pide el FF13) con la misión ya cumplida.
    El FF13 se contesta normal; a los `fin_espera_s` (con la sala ya dibujada) sale el FF12 eco -> lobby
    (`h_33_ff12`, lo mismo que apretar «salir») y el cartel «¡Misión cumplida!»."""
    fin = getattr(c, "mision_coop_fin", None)
    c.mision_coop_fin = None
    ESPERA_SALIDA.pop(getattr(c, "usn", 0), None)       # volvió a la sala por las suyas: sale con el FF12 de siempre
    rid = getattr(c, "room_id", None)
    if not fin and rid in SALAS_MISION:             # ★ se le ESCAPÓ el gorila: igual se termina, sin premio
        fin = (rid, SALAS_MISION[rid], False, 0, 0)
        log("LOBBY", f"  🦍 MISIÓN COOP: volvió sin atrapar al gorila (sala {rid}) -> al lobby igual")
    if not fin or rid != fin[0]:
        return False
    from .ajustes import MISION_COOP
    threading.Timer(float(MISION_COOP.get("fin_espera_s", 2.5)), _salir, args=(c, fin)).start()
    return True


def _salir(c, fin):
    rid, mask, primera, rc, ex = fin
    from .ajustes import MISION_COOP
    if getattr(c, "room_id", None) != rid or getattr(c, "cerrado", False) or getattr(c, "en_carrera", False):
        log("LOBBY", f"  🦍 MISIÓN COOP: ya no está en la sala {rid} -> no lo saco")
        return
    texto = "¡Misión cumplida!" + (f" +{rc} RCoin, +{ex} exp" if primera and (rc or ex) else "")
    try:
        from .lobby_salas import h_33_ff12
        h_33_ff12(c, 0x12, b"")                    # FF12 eco -> lobby, y lo levanta de la sala
    except Exception as e:                          # noqa: BLE001
        log("LOBBY", f"  ⚠ MISIÓN COOP: no pude sacarlo de la sala: {e!r}")
        return
    SALAS_MISION.pop(rid, None)
    if getattr(c, "usn", 0) and not MISION_COOP.get("popup_en_carrera", True):   # en el lobby (`popup_tras_s`)
        FIN_PENDIENTE[c.usn] = [time.time(), int(rc if primera else 0), 0, 0, True]
    log("LOBBY", f"  🦍 MISIÓN COOP 0x{mask:04X}: FIN -> FF12 al lobby (sala {rid})")


def responder_fin(payload):
    """FFFD `[usn:u32][vcode:u64]` -> `FFFD [st][pendiente][rcoin u32][exp u32]`. Se entrega UNA vez (y vence a los 60 s)."""
    import struct
    from .basedatos import sesion_valida
    from .cifrado import frame
    if len(payload) < 12:
        return frame(0xFD, bytes([1, 0]) + bytes(8))
    usn, vcode = struct.unpack_from("<IQ", payload)
    if not sesion_valida(usn, vcode):
        return frame(0xFD, bytes([1, 0]) + bytes(8))
    from .ajustes import MISION_COOP
    from .salas import CONEXIONES
    if len(payload) >= 13:
        _vio_lobby(usn, payload[12])
    _c = CONEXIONES.get(usn)
    # byte 10 = ¿está en la sala de la misión? (la dll cambia el globo de Silver por el de Navidad sólo ahí)
    en_mision = bytes([1 if _c is not None and getattr(_c, "room_id", None) in SALAS_MISION else 0])
    p = FIN_PENDIENTE.get(usn)
    # ⚠ no antes de `popup_tras_s`: abierta durante el cambio sala -> lobby, el cambio de escena se la llevó (medido)
    if p and time.time() - p[0] < float(MISION_COOP.get("popup_tras_s", 0)):
        return frame(0xFD, bytes([0, 0]) + bytes(8) + en_mision)
    if p and not p[4] and time.time() - p[0] < float(MISION_COOP.get("espera_pd_s", 4)):   # todavía sin la PD
        return frame(0xFD, bytes([0, 0]) + bytes(8) + en_mision)
    FIN_PENDIENTE.pop(usn, None)
    if not p or time.time() - p[0] > 60:
        return frame(0xFD, bytes([0, 0]) + bytes(8) + en_mision)
    log("LOBBY", f"  🦍 MISIÓN COOP: FFFD usn={usn} -> la dll abre «Misión Cumplida» (+{p[1]} RCoin, ítem {p[3]})")
    # byte 11.. = el ítem raro (u32; 0 = ninguno): la dll lo muestra en el círculo (`rnr_item/<id>.tga`)
    return frame(0xFD, bytes([0, 1]) + struct.pack("<II", p[1], p[2]) + en_mision + struct.pack("<I", p[3]))


def _vio_lobby(usn, escena):
    """La dll dice en qué escena está (0 = ni carrera ni sala, o sea el lobby). Si apretó «Salir» en «Misión Cumplida»,
    el cliente se fue al lobby SIN mandar el FF12 (medido 04-dic 22:27): el server lo levanta de la sala sin eco."""
    e = ESPERA_SALIDA.get(usn)
    if not e:
        return
    c, rid, veces = e
    if getattr(c, "cerrado", False) or getattr(c, "room_id", None) != rid:
        ESPERA_SALIDA.pop(usn, None)
        return
    if escena != 0:
        e[2] = 0
        return
    e[2] += 1
    if e[2] < 2:                                    # dos seguidas (1 s): no confundir con una carga
        return
    ESPERA_SALIDA.pop(usn, None)
    c.mision_coop_fin = None
    c.en_carrera = False
    from .lobby_salas import h_33_ff12
    _orig = c.send_ff55
    def _sin_eco(cmd, *a, **k):                     # ya está en el lobby: el eco FF12 sobra
        if cmd == 0x12:
            return None
        return _orig(cmd, *a, **k)
    c.send_ff55 = _sin_eco
    try:
        h_33_ff12(c, 0x12, b"")
    except Exception as ex:                         # noqa: BLE001
        log("LOBBY", f"  ⚠ MISIÓN COOP: no pude levantarlo de la sala {rid}: {ex!r}")
    finally:
        try:
            del c.send_ff55
        except AttributeError:
            c.send_ff55 = _orig
    SALAS_MISION.pop(rid, None)
    log("LOBBY", f"  🦍 MISIÓN COOP: usn={usn} apretó «Salir» -> ya está en el lobby; lo levanto de la sala {rid} (sin eco)")
