# -*- coding: utf-8 -*-
"""npc_regalo — el REGALO de los NPC de la sala de Navidad (29-nov-2026; al repo el 02-dic).

Eñeños: *«o hasta podrían "dar un regalo" luego de terminar de hacerles clic "leer sus diálogos"»*.

La dll (`npc_globos.c`) manda, al cerrar la última página del diálogo de un NPC, el renglón `R2NPC regalo <npc>` por el
FF59 (la misma cola que el antitrampa). Acá se decide TODO; el cliente no decide nada:
  · ⛔ con la temporada APAGADA (`ajustes.NAVIDAD`, `R2_NAVIDAD=1` la prende) no se paga nada: el renglón se atiende y
    se descarta;
  · sólo los NPC de la lista (`NPCS`); cualquier otro nombre se descarta;
  · UN regalo por NPC y por personaje cada `CADA` segundos (Eñeños: «mejor que sea cada hora»; la dll lleva la misma
    cuenta, `NG_REGALO_CADA`, sólo para no prometer un regalo que no va a llegar). El momento del último regalo se
    guarda en la base (tabla `npc_regalo`), así que mandar el renglón diez veces, reconectarse o cambiar de canal
    cobra UNA vez.
  ⇒ el máximo que un cliente adulterado puede sacar es lo mismo que un jugador honesto: `REGALO_RCOIN` × len(NPCS)
    cada `CADA` por personaje.
Si toca, se acredita en vivo (`db_add_rcoin` + FFAB con el saldo + FF54 «Ha recibido … de <NPC>»), el mismo camino que
`asistencia._pagar`.
"""
import os
import re
import struct
import time

from . import ajustes
from . import almacen
from .registro import log

REGALO_RCOIN = 100                  # (Eñeños: «por ahora sigue sólo Rcoin, más adelante haremos un pool de premios»)
CADA = int(os.environ.get("R2_NPC_REGALO_CADA") or 3600)
NPCS = {"silver": "Silver", "king": "King", "marie": "Marie", "naree": "Naree", "lindsey": "Lindsey", "sue": "Sue",
        "mayordomo": "Mayordomo"}
_RENGLON = re.compile(r"R2NPC regalo (\w+)")


def _con():
    c = almacen.conectar()
    c.execute("CREATE TABLE IF NOT EXISTS npc_regalo (usn INTEGER NOT NULL, npc TEXT NOT NULL, fecha TEXT NOT NULL, "
              "cuando REAL NOT NULL, PRIMARY KEY (usn, npc, fecha))")
    return c


def decidir(usn, npc, ahora=None):
    """¿le toca el regalo de `npc` a `usn` ahora? Si toca, lo ANOTA (en la misma transacción) y devuelve
    (True, 0); si no, (False, segundos que faltan). ⛔ La única puerta: sin la temporada prendida, nunca."""
    if not ajustes.NAVIDAD or npc not in NPCS or not usn:
        return False, 0
    ahora = time.time() if ahora is None else ahora
    with almacen._lock:
        c = _con()
        fila = c.execute("SELECT MAX(cuando) FROM npc_regalo WHERE usn=? AND npc=?", (int(usn), npc)).fetchone()
        ultimo = fila[0] if fila and fila[0] is not None else None
        if ultimo is not None and ahora - ultimo < CADA:
            return False, int(CADA - (ahora - ultimo))
        c.execute("INSERT OR REPLACE INTO npc_regalo (usn, npc, fecha, cuando) VALUES (?, ?, ?, ?)",
                  (int(usn), npc, time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(ahora)), ahora))
        c.commit()
    return True, 0


def al_ff59(st, texto):
    """True si el FF59 traía el pedido de regalo (ya está atendido, se haya pagado o no)."""
    m = _RENGLON.search(texto or "")
    if not m:
        return False
    usn = getattr(st, "usn", None)
    npc = m.group(1).lower()
    if not ajustes.NAVIDAD:
        log("NPC  ", f"  pedido de regalo con la temporada APAGADA (usn={usn}): no se paga")
        return True
    if not usn or npc not in NPCS:
        log("NPC  ", f"  ? pedido de regalo raro (usn={usn}): {m.group(0)!r}")
        return True
    toca, falta = decidir(usn, npc)
    if not toca:
        log("NPC  ", f"  usn={usn}: {NPCS[npc]} ya le dio su regalo (faltan {falta // 60} min)")
        return True
    from .basedatos import db_add_rcoin
    from .cupon import iconos_rcoin
    from .regalo import armar_ff54
    saldo = int(db_add_rcoin(int(usn), REGALO_RCOIN))
    try:
        icono = iconos_rcoin().get(REGALO_RCOIN, 0)
    except Exception as e:                                   # noqa: BLE001  (sin la tienda: el cartel va con el número)
        log("NPC  ", f"  (sin el ícono del Rcoin: {e!r}; el cartel va con el número)")
        icono = 0
    st.send_ff55(0xAB, struct.pack("<I", saldo & 0xFFFFFFFF), name=f"FFAB saldo {saldo} (+{REGALO_RCOIN} regalo de {NPCS[npc]})")
    st.send_ff55(0x54, armar_ff54([(NPCS[npc], icono, 0 if icono else REGALO_RCOIN)]),
                 name=f"FF54 «Ha recibido {REGALO_RCOIN} Rcoin de {NPCS[npc]}»")
    log("NPC  ", f"  ★ usn={usn}: regalo de {NPCS[npc]} (+{REGALO_RCOIN} Rcoin, saldo {saldo})")
    return True
