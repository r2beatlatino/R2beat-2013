#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_npc_vestidos — los NPC de la sala vestidos con personajes DISTINTOS (`servidor/npc_vestidos.py`, 06-dic-2026).

Eñeños: «que los npc lleven ropas e ítems pesados visualmente» (en el server de prueba, `R2_NPC_VESTIDOS=1`).
Cada regla con su control al revés (⟲).

    python pruebas/probar_npc_vestidos.py
"""
import os
import sys
import tempfile
import time
import types

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass
_TMP = tempfile.mkdtemp(prefix="r2_npcvest_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")
os.environ["R2_PANEL_DB"] = os.path.join(_TMP, "panel.db")

FALLAS = []


def ok(cond, texto):
    print(("  ok   " if cond else "  ⛔   ") + texto)
    if not cond:
        FALLAS.append(texto)


from servidor import npc_vestidos as V, salas as S          # noqa: E402
from servidor.misiones import db_create_char                  # noqa: E402
from servidor.gacha import es_personaje                       # noqa: E402

# prendas de categorías distintas (la categoría es el id // 100000)
PELO, ROPA, PANTALON, ZAPATO, ALAS, MANO, MASCOTA = 210567, 310564, 410493, 510429, 600553, 700100, 800200
PERSONAJE = next((c for c in range(130020, 130200) if es_personaje(c)), None)

print("§1 · elegir: los más cargados primero, sin repetir, sin personajes del gacha")
chars = [(1, {"char_id": 130900, "parts": [PELO, ROPA]}),
         (2, {"char_id": 130900, "parts": [PELO, ROPA, PANTALON, ZAPATO, ALAS, MANO, MASCOTA]}),
         (3, {"char_id": 130901, "parts": [PELO, ROPA, PANTALON, ZAPATO, ALAS, MANO, MASCOTA]}),   # mismo conjunto
         (4, {"char_id": 130900, "parts": [PELO, ROPA, ALAS]}),
         (5, {"char_id": 130900, "parts": []})]
if PERSONAJE:
    chars.append((6, {"char_id": PERSONAJE, "parts": [PELO, ROPA, PANTALON, ZAPATO, ALAS, MANO, MASCOTA, 900100]}))
L = V.elegir_de(chars)
ok(L and len(L[0]["parts"]) == 7, f"el primero es el más cargado (7 prendas de 7 categorías): {[len(x['parts']) for x in L]}")
ok(len(L) == 3, f"⟲ el mismo conjunto no se repite y el que no lleva nada no entra ({len(L)} de 5)")
ok([len(x["parts"]) for x in L] == [7, 3, 2], "orden: 7 · 3 · 2 prendas")
ok(PERSONAJE is None or all(x["char_id"] != PERSONAJE for x in L),
   "⟲ el que tiene puesto un personaje del gacha (sin ropa a la vista) no se elige")
ok(len(V.elegir_de(chars, n=1)) == 1, "como mucho `n`")

print("§2 · en la sala: los NPC con el vestido, sólo con NPC_VESTIDOS")
db_create_char(42, {"char_id": 130900, "nick": "anfitrion", "parts": [PELO, ROPA]})
st = types.SimpleNamespace(usn=42, ghost=True, ghost_slots=[3, 4, 5], room_id=None, room_slot=None)
# (el anfitrión, armado aparte: `_ocupante_de` lee el catálogo de la tienda, que no viaja en este repo)
S._ocupante_de = lambda u, s: {"slot": s, "identity": s, "nick": "anfitrion", "char_id": 130900, "parts": [PELO, ROPA]}
V._LISTA[:] = [{"char_id": 130901, "parts": [PELO, ROPA, PANTALON, ZAPATO, ALAS, MANO, MASCOTA]},
               {"char_id": 130900, "parts": [PELO, ALAS]}]
V._ESTADO["cuando"] = time.time()
S.NPC_VESTIDOS = False
npcs = [o for o in S.armar_ocupantes(st) if str(o.get("nick", "")).startswith("NPC")]
ok(len(npcs) == 3 and all(o["parts"] == npcs[0]["parts"] and o["char_id"] == 130900 for o in npcs),
   "⟲ apagado (prod): los NPC son copias del anfitrión")
S.NPC_VESTIDOS = True
npcs = [o for o in S.armar_ocupantes(st) if str(o.get("nick", "")).startswith("NPC")]
ok(len(npcs) == 3 and len(npcs[0]["parts"]) == 7 and npcs[0]["char_id"] == 130901 and npcs[1]["parts"] == [PELO, ALAS],
   "prendido: NPC1 con el conjunto de 7, NPC2 con el otro, NPC3 vuelve a empezar")
ok(npcs[0]["gender"] == S.sexo(130901), "el sexo sale del personaje que viste (no del anfitrión)")
V._LISTA[:] = []
V._ESTADO["armando"] = True                       # (que no arranque el hilo en la prueba)
npcs = [o for o in S.armar_ocupantes(st) if str(o.get("nick", "")).startswith("NPC")]
ok(all(o["char_id"] == 130900 for o in npcs), "⟲ mientras la lista se arma: copias del anfitrión (nada se rompe)")
S.NPC_VESTIDOS = False

print()
print("todo bien" if not FALLAS else f"⛔ {len(FALLAS)} falla(s)")
sys.exit(1 if FALLAS else 0)
