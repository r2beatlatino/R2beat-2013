#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_sala_mision_se_olvida — la sala de la MISIÓN COOP que se cierra se olvida de que era privada.

    python pruebas/probar_sala_mision_se_olvida.py

POR QUÉ EXISTE
--------------
Prod, 09-dic: «este usuario crea sala pero su sala no aparece en la lista de salas, ni para unirse directo, ni para
unirse como amigo». A las 17:04 un jugador hizo la misión del gorila en la sala 6 y SE DESCONECTÓ a mitad. La marca
`mision_coop.SALAS_MISION[6]` sólo se borraba al cumplir / «Salir» / escaparse el gorila ⇒ quedó para siempre, y
toda sala que después tomó el número 6 (el menor libre) nació PRIVADA: fuera de la lista (`salas_publicadas`) y
«unirse» / «jugar juntos» rebotaban con el popup 65 (5 veces en el log entre 17:13 y 17:58).

QUÉ SE COMPRUEBA
  1. ⟲ CONTROL: con la marca puesta, la sala NO sale en la lista (la comprobación distingue)
  2. ★★ al cerrarse la sala (`desregistrar_rid`, mesa vacía) la marca se borra
  3. ★★ la sala NUEVA que reusa el número sale en la lista (el caso de prod)
  4. una sala que SIGUE viva (le queda gente) no pierde la marca: la misión en curso sigue privada
"""
import os
import sys
import tempfile
import types

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
_TMP = tempfile.mkdtemp(prefix="r2_sala_mision_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
for _s in (sys.stdout, sys.stderr):
    try:
        _s.reconfigure(encoding="utf-8", errors="replace")
    except Exception:                                              # noqa: BLE001
        pass

FALLAS = []


def revisar(cond, texto):
    print(("  OK     " if cond else "  FALLA  ") + texto)
    if not cond:
        FALLAS.append(texto)


def main():
    from servidor import salas
    from servidor.mision_coop import SALAS_MISION

    def sala(rid, nombre, usn):
        return types.SimpleNamespace(room_id=rid, room_name=nombre, room_mode=0x03, room_colab=False,
                                     room_boss=False, usn=usn, canal="all", room_slot=2)

    def listada(rid):
        return any(s.get("roomid") == rid for s in salas.salas_publicadas("all"))

    RID = 6
    # la misión del gorila en la sala 6 (como `mision_coop.llevar`)
    SALAS_MISION[RID] = 0x40
    salas.registrar_sala(sala(RID, "Misión: ¡Atrapa al gorila!", 1001))
    revisar(not listada(RID), "⟲ control: con la marca de misión la sala 6 NO sale en la lista (la comprobación distingue)")

    # el jugador se cae: la mesa queda vacía y la sala se cierra
    salas.desregistrar_rid(RID)
    revisar(RID not in salas.SALAS_VIVAS, "la sala 6 se cerró")
    revisar(RID not in SALAS_MISION, "★★ al cerrarse, la sala 6 se OLVIDA de que era de misión (antes quedaba para siempre)")

    # otro jugador crea una sala normal y le toca el 6 (en prod era el menor libre: 1–5 estaban ocupadas)
    revisar(RID not in salas.SALAS_VIVAS and RID not in SALAS_MISION, "el número 6 queda libre y limpio para la próxima sala")
    salas.registrar_sala(sala(RID, "En busca de jugadores con buenos modales.", 1002))
    revisar(listada(RID), "★★ la sala NUEVA con el número 6 SÍ sale en la lista (el caso de prod del 09-dic)")
    salas.desregistrar_rid(RID)

    # una misión en curso con gente sentada: cerrar no aplica, la marca se queda
    SALAS_MISION[RID] = 0x40
    _orig = salas.mesa_de
    salas.mesa_de = lambda rid: {2: 1001} if rid == RID else _orig(rid)
    try:
        salas.registrar_sala(sala(RID, "Misión: ¡Atrapa al gorila!", 1001))
        salas.desregistrar_rid(RID)
        revisar(RID in SALAS_MISION and not listada(RID),
                "la misión que SIGUE en curso (le queda gente) conserva la marca y sigue privada")
    finally:
        salas.mesa_de = _orig
        SALAS_MISION.pop(RID, None)
        salas.SALAS_VIVAS.pop(RID, None)

    # ★ 09-dic: la misión usa números ALTOS (`MISION_COOP["salas"]`), aparte de las salas normales
    from servidor.ajustes import MISION_COOP
    desde, hasta = MISION_COOP["salas"]
    revisar(desde >= 100 and hasta <= 800, f"el rango de la misión ({desde}–{hasta - 1}) está lejos de las normales y "
                                           "no pisa las de mentira (800–999)")
    for r in range(1, 6):                                   # cinco salas normales vivas, como en prod
        salas.registrar_sala(sala(r, f"normal {r}", 2000 + r))
    rid_m = salas.nuevo_roomid(desde, hasta)
    revisar(rid_m == desde, f"★★ la misión toma el {desde} (no el 6, el menor libre de las normales)")
    revisar(salas.nuevo_roomid() == 6, "⟲ control: una sala normal sigue tomando el menor libre (el 6)")
    salas.registrar_sala(sala(rid_m, "Misión: ¡Atrapa al gorila!", 1001))
    revisar(salas.nuevo_roomid(desde, hasta) == desde + 1, "la segunda misión a la vez toma el siguiente del rango")
    revisar(salas.nuevo_roomid(desde, desde + 1) is None, "rango lleno -> None (y la misión cae al menor libre)")
    for r in list(range(1, 6)) + [rid_m]:
        salas.desregistrar_rid(r)

    print("\nRESULTADO: " + ("VERDE" if not FALLAS else f"ROJO — {len(FALLAS)} falla(s)"))
    return 1 if FALLAS else 0


if __name__ == "__main__":
    sys.exit(main())
