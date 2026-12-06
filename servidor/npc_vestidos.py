# -*- coding: utf-8 -*-
"""npc_vestidos — los NPC de la sala vestidos cada uno con un personaje DISTINTO de la base (★ 06-dic-2026).

Eñeños: «que los npc lleven ropas e ítems pesados visualmente». Sin esto, los NPC de `.npc` / `.npc full` son copias del
anfitrión (su char y su ropa). Con `NPC_VESTIDOS` (variable `R2_NPC_VESTIDOS=1`, SÓLO en el server de prueba) cada NPC se
viste con un personaje de la base, elegidos entre los que más llevan puesto (más CATEGORÍAS distintas visibles: alas,
manos, mascota, montura, ropa…; a igualdad, más prendas), sin repetir el mismo conjunto. Sirve para probar la sala y la
carrera con la carga real de la gente (lo midió la sesión de la isla en la laptop vieja, 05-dic).

· Lo que se dibuja es `gacha.apariencia` — lo MISMO que se manda de un jugador de verdad (nunca `parts` crudo: ver
  «el NPC manda lo que un jugador no», 13-nov). Los que tienen puesto un personaje del gacha (cuerpo entero, sin ropa a la
  vista) no se eligen: no suman carga de ítems.
· La lista se arma en un HILO aparte (leer todos los personajes tarda): hasta que esté, los NPC siguen como copias del
  anfitrión. Se rearma cada `REFRESCO_S`.
· ⛔ Prod NO lo prende: los NPC de prod son sólo de los GM.
"""
import threading
import time

from .registro import log

N_MAX = 11                      # una sala de 12: hasta 11 NPC
REFRESCO_S = 600
_LISTA = []                     # [{"char_id", "parts"}] — se reemplaza entera (sin cerrojo para leer)
_ESTADO = {"armando": False, "cuando": 0.0}
_cerrojo = threading.Lock()


def elegir_de(personajes, n=N_MAX):
    """`personajes` = [(uid, char)] -> hasta `n` vestidos distintos, los más cargados primero."""
    from .gacha import apariencia, es_personaje
    cand = []
    for uid, ch in personajes:
        try:
            cid, parts = apariencia(ch)
        except Exception:                                            # noqa: BLE001
            continue
        cid = int(cid or 0)
        if not parts or (cid and es_personaje(cid)):
            continue
        cats = len({int(p) // 100000 for p in parts})
        cand.append((cats, len(parts), int(uid), cid or 0x0001FF54, list(parts)))
    cand.sort(key=lambda x: (-x[0], -x[1], x[2]))
    out, vistos = [], set()
    for _c, _n, _u, cid, parts in cand:
        firma = tuple(sorted(parts))
        if firma in vistos:
            continue
        vistos.add(firma)
        out.append({"char_id": cid, "parts": parts})
        if len(out) >= n:
            break
    return out


def _armar():
    global _LISTA
    try:
        from . import almacen
        from .basedatos import db_get_char
        with almacen._lock:
            uids = [int(r["uid"]) for r in almacen.conectar().execute("SELECT uid FROM chars")]
        nueva = elegir_de(((u, db_get_char(u) or {}) for u in uids))
        _LISTA = nueva
        log("SALA ", f"  👗 NPC vestidos: {len(nueva)} conjuntos distintos de {len(uids)} personajes "
                     f"({', '.join(str(len(v['parts'])) for v in nueva)} prendas)")
    except Exception as e:                                           # noqa: BLE001
        log("SALA ", f"  ⚠ NPC vestidos: no pude armar la lista ({e!r}): quedan como copias del anfitrión")
    finally:
        _ESTADO["cuando"] = time.time()
        _ESTADO["armando"] = False


def para(i):
    """El vestido del NPC número `i` (0, 1, …) o None (todavía armándose / no hay): entonces, copia del anfitrión."""
    with _cerrojo:
        if not _ESTADO["armando"] and (not _LISTA or time.time() - _ESTADO["cuando"] > REFRESCO_S):
            _ESTADO["armando"] = True
            threading.Thread(target=_armar, daemon=True, name="npc-vestidos").start()
    lista = _LISTA
    return lista[int(i) % len(lista)] if lista else None
