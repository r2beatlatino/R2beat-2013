#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_duo — el MODO DÚO del server (docs/MODO_DUO.md, 03-dic-2026): equipos de 2 en lugares fijos, la sala de 6
en 3 equipos y la de 12 en 6. Sin el juego y sin red: las funciones de la sala, el arranque, la victoria y el cartel.

    §1 el pedido: el bit 0x20 del FF10 es «dúo» y NO llega al modo     ⟲ sin el bit: no es dúo · el 0x40/0x80 siguen
    §2 los equipos fijos: dúo de 6 = (3, 2) · dúo de 12 = (6, 2)       ⟲ sala común: None · 4 equipos: (4, 3)
                                                                        ⟲ el dúo de 12 en relevo NO es «de 4»
    §3 el equipo de cada asiento, sus lugares y el orden de entrada   ⟲ la sala de 6 común sigue 3 contra 3
    §4 la victoria: el 1.º equipo que mete a sus 2                    ⟲ con la regla vieja (3) gana otro
    §5 el arranque: cada equipo con gente completo y ≥ 2 completos     ⟲ uno incompleto · ⟲ uno solo completo
    §6 la cola del FF13 lleva los equipos (3 / 6)                     ⟲ sala común: 0 · 4 equipos: 4
    §7 el cartel: «EN» con n victorias, ida y vuelta                   ⟲ con 4 sigue «E4» · ⟲ un «EN» cortado no se lee
    §8 el marcador del chat con 3 y con 6                              ⟲ sala común: «Score a - b»
    §9 el FF18 (banderas) cae en los 2 lugares del equipo pedido      ⟲ un equipo de más se recorta al último

    python pruebas/probar_duo.py
"""
import os
import struct
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass

_TMP = tempfile.mkdtemp(prefix="r2_duo_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")

from servidor import cartel12, salas                                # noqa: E402
from servidor.ajustes import (DUO_GANA_CON, DUO_MIN_EQUIPOS, DUO_POR_EQUIPO, MODE_EQUIPO, MODE_RELEVO,  # noqa: E402
                              ORDEN_ASIENTOS_DUO6, ORDEN_ASIENTOS_DUO12)
from servidor.lobby_carrera import _cuatro_equipos_listos, ganador_por_llegada   # noqa: E402
from servidor.lobby_salas import pedido_de_sala, pide_cuatro, pide_doce, pide_duo  # noqa: E402

FALLAS = []


def ok(cond, texto):
    print(("   ✅ " if cond else "   ❌ ") + texto)
    if not cond:
        FALLAS.append(texto)


def ff10(flags, nombre=b"sala"):
    return bytes([flags, len(nombre)]) + nombre + b"\x00\x00\x00\x00"


_RID = [9000]


def sala(duo=False, doce=False, cuatro=False, relevo=False):
    """Una sala nueva (un roomid sin usar) con esas marcas, como la deja el CREATEROOM."""
    _RID[0] += 1
    rid = _RID[0]
    if doce:
        salas.poner_grande(rid, 12)
        salas.poner_cuatro12(rid, cuatro)
        salas.poner_relevo12(rid, relevo)
    salas.poner_duo(rid, duo)
    return rid


print("§1 el pedido (FF10): el bit 0x20 = dúo")
f, nom, _c, _co, _je = pedido_de_sala(ff10(0x20 | MODE_EQUIPO | 0x01))
ok(pide_duo(ff10(0x20 | MODE_EQUIPO)), "0x20 → pide_duo")
ok(f == MODE_EQUIPO | 0x01 and not f & 0x20, f"el 0x20 NO llega al modo (flags={f:#04x})")
ok(not pide_duo(ff10(MODE_EQUIPO | 0x01)), "⟲ sin el 0x20: no es dúo")
ok(pide_doce(ff10(0xA2)) and pide_duo(ff10(0xA2)) and not pide_cuatro(ff10(0xA2)), "0x80+0x20: dúo de 12, no «4 equipos»")
ok(pide_cuatro(ff10(0xC2)) and not pide_duo(ff10(0xC2)), "⟲ el 0x40 (4 equipos) sigue siendo lo que era")

print("§2 los equipos fijos")
r6, r12 = sala(duo=True), sala(duo=True, doce=True)
ok(salas.equipos_fijos(r6) == (3, 2), f"dúo de 6 = 3 equipos de 2 ({salas.equipos_fijos(r6)})")
ok(salas.equipos_fijos(r12) == (6, 2), f"dúo de 12 = 6 equipos de 2 ({salas.equipos_fijos(r12)})")
ok(salas.equipos_fijos(sala()) is None, "⟲ una sala común: sin equipos fijos")
r4 = sala(doce=True, cuatro=True)
ok(salas.equipos_fijos(r4) == (4, 3) and salas.es_cuatro12(r4), "⟲ los 4 equipos de 12: (4, 3)")
r12r = sala(duo=True, doce=True, relevo=True)
ok(salas.equipos_fijos(r12r) == (6, 2) and not salas.es_cuatro12(r12r) and salas.es_relevo12(r12r),
   "⟲ el dúo de 12 en relevo: (6, 2), relevo de 12 (la posta) pero NO «de 4»")

print("§3 el equipo de cada asiento, sus lugares y el orden de entrada")
ok([salas.equipo_de(r6, s) for s in range(6)] == [1, 1, 2, 2, 3, 3], "dúo de 6: 1 1 2 2 3 3")
ok([salas.equipo_de(r12, s) for s in range(12)] == [1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6], "dúo de 12: 1 1 2 2 … 6 6")
ok(all(salas.lado_del_equipo(r12, e) == (2 * e - 2, 2 * e - 1) for e in range(1, 7)), "los 2 lugares de cada equipo")
ok(salas.lado_del_equipo(r6, 3) == (4, 5), "dúo de 6: el verde = 4 y 5")
for rid, orden, n in ((r6, ORDEN_ASIENTOS_DUO6, 3), (r12, ORDEN_ASIENTOS_DUO12, 6)):
    o = salas.orden_asientos(rid)
    ok(o == list(orden) and sorted(o) == list(range(2 * n)) and o[0] == 2,
       f"orden de {2 * n}: todos los asientos una vez, el 2 primero ({o})")
    ok(len({salas.equipo_de(rid, s) for s in o[:n]}) == n, f"  los primeros {n} caen en {n} equipos distintos (parejos)")
rc = sala()
ok([salas.equipo_de(rc, s) for s in range(6)] == [1, 1, 1, 2, 2, 2], "⟲ la sala de 6 común: 3 contra 3")

print("§4 la victoria: el 1.º equipo que mete a sus 2")
# llegada: rojo 0 · azul 2 · verde 4 · azul 3 (el azul completa en el 4.º) · rojo 1 · verde 5
llegada = [{"slot": s} for s in (0, 2, 4, 3, 1, 5)]
g, en, _m = ganador_por_llegada(llegada, lambda s: salas.equipo_de(r6, s), DUO_GANA_CON)
ok(DUO_GANA_CON == 2 and g == 2 and en == 4, f"gana el AZUL, que metió su 2.º en el puesto 4 (g={g}, en={en})")
g3, _en3, _ = ganador_por_llegada(llegada, lambda s: salas.equipo_de(r6, s), 3)
ok(g3 != 2, f"⟲ con la regla de 3 (nadie junta 3) gana otro: {g3}")
falla = [{"slot": 0}, {"slot": 4}, {"slot": 5}, {"slot": 1, "fallo": True}]   # (los que no llegaron, al final)
g, en, _ = ganador_por_llegada(falla, lambda s: salas.equipo_de(r6, s), DUO_GANA_CON)
ok(g == 3 and en == 3, f"el que no llegó no cuenta: gana el VERDE en el 3.º (g={g})")

print("§5 el arranque")
ok(DUO_POR_EQUIPO == 2 and DUO_MIN_EQUIPOS == 2, "las reglas: equipos de 2, al menos 2 completos")
ok(_cuatro_equipos_listos(r6, {1: [0, 1], 2: [2, 3]}, "Dúo") is None, "rojo 2/2 + azul 2/2 → arranca")
ok(_cuatro_equipos_listos(r12, {1: [0, 1], 2: [2, 3], 5: [8, 9]}, "Dúo") is None, "dúo de 12 con 3 completos → arranca")
m = _cuatro_equipos_listos(r6, {1: [0, 1], 2: [2, 3], 3: [4]}, "Dúo")
ok(m is not None and "completo" in m[0], f"⟲ el verde 1/2 → no arranca ({m and m[0]})")
m = _cuatro_equipos_listos(r12, {6: [10, 11]}, "Dúo")
ok(m is not None and "al menos" in m[0], f"⟲ un solo equipo completo → no arranca ({m and m[0]})")
m = _cuatro_equipos_listos(r4, {1: [0, 1, 2], 2: [3, 4, 5]}, "Equipo de 4")
ok(m is not None, "⟲ los 4 equipos siguen pidiendo 3 completos (no se ablandó con el dúo)")

print("§6 la cola del FF13: el campo `equipos`")


class St:
    def __init__(self, rid, modo=MODE_EQUIPO):
        self.room_id, self.usn, self.room_mode, self.room_colab = rid, 1, modo, False


for rid, n in ((r6, 3), (r12, 6), (sala(), 0), (r4, 4)):
    c = salas.cola_ff13_jugador(St(rid))
    ok(c[-1] == n, f"sala {'dúo de 6' if rid == r6 else 'dúo de 12' if rid == r12 else 'de 4' if n == 4 else 'común'}"
                   f" → equipos = {c[-1]} (esperado {n})")

print("§7 el cartel: la cola de n equipos")
for vic in ([1, 0, 2], [0, 1, 2, 3, 4, 5]):
    b = cartel12.cola(True, 2, vic[0], vic[1], 6051, 3, 7, "x", [], cuatro=vic, combo_total=300)
    d = cartel12.leer(b)
    ok(d is not None and d["cuatro"] == vic and d["combo_total"] == 300 and b"EN" in b,
       f"{len(vic)} equipos: «EN» ida y vuelta {d and d.get('cuatro')}")
b4 = cartel12.cola(True, 1, 1, 0, 6051, 3, 7, "x", [], cuatro=[1, 0, 0, 2])
ok(b"E4" in b4 and b"EN" not in b4 and cartel12.leer(b4)["cuatro"] == [1, 0, 0, 2], "⟲ con 4 sigue el «E4» de siempre")
b = cartel12.cola(True, 1, 1, 0, 6051, 3, 7, "x", [], cuatro=[1, 2, 3])
roto = b[:2] + struct.pack("<H", struct.unpack_from("<H", b, 2)[0] - 1) + b[4:-1]
ok(cartel12.leer(roto) is None, "⟲ un «EN» cortado no se lee")

print("§8 el marcador del chat")
with salas._mesa_lock:
    salas.MARCADOR[r6] = {1: 1, 2: 0, 3: 2}
    salas.MARCADOR[r12] = {1: 0, 2: 0, 3: 0, 4: 0, 5: 3, 6: 1}
    rc2 = sala()
    salas.MARCADOR[rc2] = {1: 2, 2: 1}
ok(salas.texto_marcador(r6) == "Score 1 - 0 - 2", salas.texto_marcador(r6))
ok(salas.texto_marcador(r12) == "Score 0 - 0 - 0 - 0 - 3 - 1", salas.texto_marcador(r12))
ok(salas.texto_marcador(rc2) == "Score 2 - 1", "⟲ sala común: " + salas.texto_marcador(rc2))

print("§9 las banderas (FF18): el equipo pedido → sus lugares")
ok(salas.lado_del_equipo(r6, 2) == (2, 3) and salas.lado_del_equipo(r12, 6) == (10, 11), "azul (6) · amarillo (12)")
ok(salas.lado_del_equipo(r6, 9) == (4, 5), "⟲ un equipo que no existe se recorta al último (verde en la de 6)")

print("§10 el relevo de los NPC (local): 2 tramos por equipo y la meta del último cierra la carrera")
from servidor import npc_carrera as NC                                  # noqa: E402
s10 = {"npcs": {sl: NC._perfil() for sl in (1, 3, 4, 5)}}
NC._armar_relevo(s10, r6, [0, 2])
ok(s10["equipos"] == {1: [0, 1], 2: [2, 3], 3: [4, 5]}, f"3 planteles de 2 en orden de asientos: {s10['equipos']}")
ok(s10["tramo"] == NC._tramo_estimado(r6, 2), f"el tramo es la MITAD de la canción ({s10['tramo']:.0f})")
rc10 = sala()
s10c = {"npcs": {sl: NC._perfil() for sl in (1, 3, 4, 5)}}
NC._armar_relevo(s10c, rc10, [0, 2])
ok(s10c["tramo"] == NC._tramo_estimado(rc10, 3) != s10["tramo"], "⟲ el relevo común (3 contra 3): un tercio")
s10d = {"npcs": {sl: NC._perfil() for sl in range(1, 12) if sl != 6}}
NC._armar_relevo(s10d, r12r, [0, 6])
ok(s10d["equipos"] == {e: [2 * (e - 1), 2 * (e - 1) + 1] for e in range(1, 7)} and s10d["tramo"] == NC._tramo_estimado(r12r, 2),
   f"el dúo de 12 en relevo: 6 planteles de 2 y el tramo a la mitad: {s10d['equipos']}")


def sim_meta(activo, base):
    s = {"relevo": True, "equipos": {1: [0, 1], 2: [2, 3], 3: [4, 5]}, "activo": dict(activo), "aprieta": {},
         "humanos": {}, "tramo": 100.0, "npcs": {sl: NC._perfil() for sl in (1, 3, 4, 5)}}
    for sl, b in base.items():
        s["npcs"][sl]["base"] = b
    return s


s = sim_meta({1: 1, 2: 1, 3: 1}, {1: -60.0, 3: -80.0, 5: 0.0})
NC._postas(s, 150)
ok(not s.get("meta_pendiente") and s["npcs"][5].get("fin") is None, "⟲ a mitad del 2.º tramo: nadie llegó a la meta")
NC._postas(s, 200)
ok(s.get("meta_pendiente") and s["meta_npc"] == (3, 5) and s["npcs"][5]["fin"] == 200.0,
   "el NPC del último tramo llega a la meta (2 × tramo): se FRENA y pide el FF27")
ok(s["npcs"][1].get("fin") is None, "el que todavía no llegó sigue corriendo")
s.pop("meta_pendiente", None)
NC._postas(s, 300)
ok(not s.get("meta_pendiente") and s["npcs"][1]["fin"] == 200.0, "el 2.º que llega se frena, sin otro FF27")
# el cartel: la llegada de cada NPC (la del humano de referencia es 0xFFFFFFFF en el relevo: «cerré mi tramo»)
s = sim_meta({1: 1, 2: 1, 3: 1}, {1: -60.0, 3: -80.0, 4: 0.0, 5: 3.0})
s.update(rid=r6, seq=210, humano={"impulsos": 0, "A_menos_seq": 0.0, "avisos": 0})
NC._postas(s, 210)                                        # el 5 cruzó (≈197); el 1 y el 3 todavía no
NC._SIM[r6] = s
_ch = NC.CHASE_NPC_REALISTA
NC.CHASE_NPC_REALISTA = True
filas = {f["slot"]: f["frame"] for f in NC.filas_del_cartel(r6, {0, 2}, {"frame": 0xFFFFFFFF, "exp": 1000})}
NC.CHASE_NPC_REALISTA = _ch
NC._SIM.pop(r6, None)
ok(filas[5] < filas[1] < filas[3] < 0xFFFFFFFF, f"el orden del cartel = el de la meta (5 cruzó, después el 1, el 3): {filas}")
ok(filas[4] == 0xFFFFFFFF, "el del 1.er tramo cierra su tramo como un humano (0xFFFFFFFF: el equipo toma al último)")
ok(all(0 < f <= 0xFFFFFFFF for f in filas.values()), "⟲ ninguna llegada pasa de 32 bits (antes: 0xFFFFFFFF + diferencia)")
s = sim_meta({1: 0, 2: 0, 3: 0}, {4: 0.0})
NC._postas(s, 200)
ok(not s.get("meta_pendiente") and s["npcs"][4]["fin"] == 100.0,
   "⟲ el del 1.er tramo NO es la meta: se frena al final de SU tramo (la posta)")

print("§11 la dll: el motor del relevo con 6 planteles (el dúo de 12) — la mudanza y relevo12.c dicen lo mismo")
import re                                                                # noqa: E402
_F = os.path.join(RAIZ, "herramientas", "dll_d3d9", "fuente")


def bloque_r12(c, h):
    """(planteles, activos, tamaño del bloque) que dice relevo12.c, y lo que dice la mudanza generada: los activos de
    todos los sitios de +0xBF0/+0xBF1 y la cuenta del constructor/destructor (`push N`)"""
    n = int(re.search(r"#define R12_N (\d+)", c).group(1))
    act = int(re.search(r"#define R12_ACT \(g_r12 \+ (0x[0-9A-Fa-f]+)\)", c).group(1), 16)
    tam = int(re.search(r"static BYTE g_r12\[(0x[0-9A-Fa-f]+)\]", c).group(1), 16)
    mas = set()                                                          # el lugar en el bloque de cada sitio de los activos
    for ln in h.splitlines():
        m = re.search(r", (0x[0-9A-F]{2}) \},\s+/\*.*0xbf([01])\]", ln)
        if m:
            mas.add(int(m.group(1), 16) - int(m.group(2)))
    push = {int(x) for x in re.findall(r"push 2 → push (\d+) \(los planteles\)", h)}
    return n, act, tam, mas, push


def r12_coherente(c, h):
    n, act, tam, mas, push = bloque_r12(c, h)
    return mas == {act} and push == {n} and act == n * 0x18 and tam >= act + n


_c = open(os.path.join(_F, "relevo12.c"), encoding="utf-8").read()
_h = open(os.path.join(_F, "relevo12_datos.h"), encoding="utf-8").read()
_n, _act, _tam, _mas, _push = bloque_r12(_c, _h)
ok(_n == 6 and len(_mas) == 1 and r12_coherente(_c, _h),
   f"6 planteles: activos en +0x{_act:X} (la mudanza: {sorted(hex(x) for x in _mas)}), push {_push}, bloque 0x{_tam:X}")
ok(not r12_coherente(_c, _h.replace(", 0x90 },", ", 0x60 },")),
   "⟲ una mudanza vieja (activos en +0x60, la de 4) con el .c de 6: se nota")
ok(not r12_coherente(_c, _h.replace("push 2 → push 6", "push 2 → push 4")),
   "⟲ el constructor contando 4 planteles con el .c de 6: se nota")
ok(not r12_coherente(_c.replace("#define R12_N 6", "#define R12_N 4"), _h), "⟲ el .c con 4 y la mudanza con 6: se nota")

print("§12 los ítems de los NPC en el dúo de 12: el equipo que va ganando es el 1.º que mete a sus 2 (como la dll)")
r12i = sala(duo=True, doce=True)
# el orden de la carrera: rojo (0) 1.º, amarillo (10) 2.º, amarillo (11) 3.º, rojo (1) 4.º…
_orden = [(1000 - 10 * k, sl) for k, sl in enumerate([0, 10, 11, 1, 2, 3, 4, 5])]
ok(NC._lider_a3({"rid": r12i}, _orden) == 6, "dúo de 12: va ganando el AMARILLO (mete a sus 2 primero), no el rojo que va 1.º")
_ef = salas.equipos_fijos
salas.equipos_fijos = lambda rid: None                                  # el revés: contar a 3 como antes
_a3 = NC._lider_a3({"rid": r12i}, _orden)
salas.equipos_fijos = _ef
ok(_a3 == 1, f"⟲ el mismo orden contado a 3 (lo de antes): nadie junta 3 y queda el del 1.º (rojo) — da {_a3}")
rc12 = sala(doce=True, cuatro=True)                                     # 4 equipos de 3: rojo 0-2 · azul 3-5 · …
_orden4 = [(1000 - 10 * k, sl) for k, sl in enumerate([9, 0, 10, 1, 2, 11, 3])]
ok(NC._lider_a3({"rid": rc12}, _orden4) == 1, "⟲ el de 4 equipos de 3: sigue siendo a 3 (el rojo mete 3 antes que el naranja)")

print("§13 el cartel de una carrera que NO es relevo: los NPC tienen fila (su `tramo` es None)")
NC.CHASE_NPC_REALISTA = True
s13 = {"npcs": {sl: NC._perfil() for sl in (1, 3)}, "humano": {"impulsos": 0, "A_menos_seq": 0.0, "avisos": 0},
       "seq": 500, "relevo": False, "equipos": None, "tramo": None}
NC._SIM[r12i] = s13
try:
    _f13 = NC.filas_del_cartel(r12i, {0, 2}, {"frame": 9000, "exp": 1000})
except Exception as e:                                                   # noqa: BLE001
    _f13 = e
ok(isinstance(_f13, list) and sorted(f["slot"] for f in _f13) == [1, 3], f"las 2 filas de los NPC: {_f13!r:.80}")
try:                                                                     # el revés: la cuenta de antes
    max([1]) * s13.get("tramo", 0.0)
    _antes = "anda"
except TypeError:
    _antes = "TypeError"
ok(_antes == "TypeError", "⟲ la cuenta de antes (`get('tramo', 0.0)` con tramo None) revienta: era el bug")
NC._SIM.pop(r12i, None)
NC.CHASE_NPC_REALISTA = _ch

print("§14 la Batalla de Jefes de 12 = 4 equipos de 3, un capitán por equipo (Eñeños: «12 jugadores 4 equipos»)")
from types import SimpleNamespace                                       # noqa: E402
from servidor import lobby_carrera as LC                                # noqa: E402
rj = sala(doce=True, cuatro=True)                                       # lo que deja el CREATEROOM del jefe de 12
rj6 = sala()                                                            # el jefe de 6 de siempre
with salas._mesa_lock:
    salas.OCUPACION[rj] = {k: 1000 + k for k in range(12)}
    salas.OCUPACION[rj6] = {k: 2000 + k for k in range(6)}
ok(salas.equipos_del_jefe(rj) == (1, 2, 3, 4) and salas.equipos_del_jefe(rj6) == (1, 2),
   f"los equipos con capitán: 12 → {salas.equipos_del_jefe(rj)} · ⟲ 6 → {salas.equipos_del_jefe(rj6)}")
_cj = salas.sortear_capitanes(rj)
ok(sorted(_cj) == [1, 2, 3, 4] and all(salas.equipo_de(rj, sl) == e for e, sl in _cj.items()),
   f"el sorteo: un capitán en cada uno de los 4 equipos, de su equipo: {_cj}")
_cj6 = salas.sortear_capitanes(rj6)
ok(sorted(_cj6) == [1, 2], f"⟲ el jefe de 6: sólo rojo y azul: {_cj6}")
with salas._mesa_lock:
    salas.OCUPACION[rj].pop(_cj[3])                                     # el capitán verde se va
_rep, _cambio = salas.reparar_capitanes(rj)
ok(_cambio and _rep.get(3) not in (None, _cj[3]) and salas.equipo_de(rj, _rep[3]) == 3,
   f"el verde se quedó sin capitán: lo hereda un verde ({_cj[3]} → {_rep.get(3)})")
_stj = SimpleNamespace(room_id=rj, room_boss=True, room_mode=0, room_colab=False)
_chj = LC.CHASE_NPC_REALISTA
LC.CHASE_NPC_REALISTA = False
with salas._mesa_lock:
    salas.OCUPACION[rj] = {k: 1000 + k for k in range(12)}
ok(LC.jefe_puede_arrancar(_stj) is None, "12 (4 completos) → arranca")
with salas._mesa_lock:
    salas.OCUPACION[rj] = {k: 1000 + k for k in range(12) if k not in (3, 4, 5)}
_m = LC.jefe_puede_arrancar(_stj)
ok(_m is not None and "azul" in _m[0], f"⛔ sin el azul NO arranca aunque haya 3 equipos completos (crashea): {_m and _m[0]}")
with salas._mesa_lock:
    salas.OCUPACION[rj] = {k: 1000 + k for k in range(12) if k != 7}
_m = LC.jefe_puede_arrancar(_stj)
ok(_m is not None and "completo" in _m[0], f"el verde con 2 de 3: no arranca: {_m and _m[0]}")
with salas._mesa_lock:
    salas.OCUPACION[rj] = {k: 1000 + k for k in range(9)}
ok(LC.jefe_puede_arrancar(_stj) is None, "rojo, azul y verde completos (sin naranja) → arranca")
_st6 = SimpleNamespace(room_id=rj6, room_boss=True, room_mode=0, room_colab=False)
ok(LC.jefe_puede_arrancar(_st6) is None, "⟲ el jefe de 6 (3 contra 3) sigue arrancando como siempre")
with salas._mesa_lock:
    salas.OCUPACION[rj6] = {0: 2000, 1: 2001, 3: 2003}
ok(LC.jefe_puede_arrancar(_st6) is not None, "⟲ el jefe de 6 disparejo (2 contra 1) sigue sin arrancar")
LC.CHASE_NPC_REALISTA = _chj
with salas._mesa_lock:
    salas.OCUPACION.pop(rj, None)
    salas.OCUPACION.pop(rj6, None)

print("§15 el cooperativo de 12: el tablero de premios tiene 12 cajas (la d3d9 dibuja 12: cofres12.c)")
from collections import Counter                                         # noqa: E402
from servidor.ajustes import CHASE_CAJA_PREMIOS, CHASE_GORILA_CAJAS     # noqa: E402
rco12 = sala(doce=True)
rco6 = sala()
_cdc = LC.COOP_DOCE_CAJAS
LC.COOP_DOCE_CAJAS = True                                               # (la prueba es del tablero de 12, apagado por defecto)
_t12 = LC._tablero_de_la_sala({}, rco12)
_t6 = LC._tablero_de_la_sala({}, rco6)
ok(len(_t12) == 12 and Counter((a, b) for a, b, _c in _t12) == Counter(list(CHASE_CAJA_PREMIOS) * 2),
   f"12 cajas: cada premio dos veces ({len(_t12)})")
ok(2 * CHASE_GORILA_CAJAS[0] <= sum(c for *_x, c in _t12) <= 2 * CHASE_GORILA_CAJAS[1],
   f"y el doble de monedas gorila ({sum(c for *_x, c in _t12)})")
ok(len(_t6) == 6 and len(LC._tablero_de_la_sala({})) == 6, "⟲ la sala de 6 (y sin sala) sigue con 6 cajas")
_cd = LC.COOP_DOCE
LC.COOP_DOCE = False
ok(len(LC._tablero_de_la_sala({}, rco12)) == 6, "⟲ con COOP_DOCE apagado, la de 12 vuelve a 6 cajas")
LC.COOP_DOCE = _cd
_car = {}
ok(LC._tablero_de_la_sala(_car, rco12) is LC._tablero_de_la_sala(_car, rco12), "el tablero se sortea UNA vez por sala")
LC.COOP_DOCE_CAJAS = _cdc
ok(len(LC._tablero_de_la_sala({}, rco12)) == (12 if _cdc else 6), f"y por defecto (COOP_DOCE_CAJAS={_cdc}): la pantalla de 6")

print("§16 el minijuego del cooperativo de 12: el puntaje del asiento 6 no es el disparador [06]")
ok([LC.clave_ff10f(k) for k in range(12)] == [0, 1, 2, 3, 4, 5, 0x7F, 7, 8, 9, 10, 11],
   "el asiento 6 va con la clave 0x7F; los demás con su asiento")
_claves = [LC.clave_ff10f(k) for k in range(12)]
ok(6 not in _claves and len(set(_claves)) == 12, "⟲ ninguna clave es 6 (el disparador) y no se pisan entre sí (12 en el mapa)")

print("§17 los cofres del cooperativo de 12: eligen DE A DOS (arriba y abajo de la misma columna), un solo revelado")


class _Conn:
    def __init__(self, slot):
        self.room_slot, self.usn, self.cerrado, self.rx = slot, 900000 + slot, False, []

    def send_ff55(self, cmd, data, name=""):
        self.rx.append(bytes(data))


def _ronda12(doce):
    """Una ronda de cofres de 12 asientos con 3 humanos: el 1.º y el 7.º de la fila (misma columna) y el 2.º, con un
    NPC de pareja. Devuelve (los 3 humanos, lo que pasó)."""
    _bk = (LC.COOP_DOCE_CAJAS, LC._orden_de_la_sala, LC.GORILA_TOPE_APERTURA, LC.CHASE_NPC_RITMO, LC.CHASE_NPC_REALISTA)
    LC.COOP_DOCE_CAJAS, LC.GORILA_TOPE_APERTURA, LC.CHASE_NPC_RITMO, LC.CHASE_NPC_REALISTA = doce, 0, 0, False
    rid = sala(doce=True)
    A, B, C = _Conn(0), _Conn(7), _Conn(3)
    fila = [(0, A), (3, C), (1, None), (2, None), (4, None), (5, None),
            (7, B), (6, None), (8, None), (9, None), (10, None), (11, None)]
    if not doce:                                          # la de 6: el 7.º no existe (el tablero tiene 6)
        fila = fila[:6]
    LC._orden_de_la_sala = lambda r, d: [x for x in fila]
    vivos = [A, B, C]
    with salas._mesa_lock:
        LC.CARRERAS[rid] = {}
        premios = LC._tablero_de_la_sala(LC.CARRERAS[rid], rid)
        ab = LC.CARRERAS[rid].setdefault("cajas_abiertas", {})
    paso = {}
    LC._avanzar_turno(rid, vivos, premios, ab)
    paso["inicio"] = [list(c.rx) for c in (A, B, C)]
    ab[0] = 5
    LC._avanzar_turno(rid, vivos, premios, ab)            # abrió el de arriba: el de abajo sigue eligiendo
    paso["a_abrio"] = [len(c.rx) for c in (A, B, C)]
    if doce:
        ab[7] = 2
    LC._avanzar_turno(rid, vivos, premios, ab)            # abrieron los dos: le toca a la columna 2 (C + un NPC)
    paso["col2"] = [m for m in C.rx if m[0] == 3][-1:]
    ab[3] = next(i for i in range(len(premios)) if i not in ab.values())
    LC._avanzar_turno(rid, vivos, premios, ab)            # C abrió: el resto son NPC hasta el revelado
    LC._avanzar_turno(rid, vivos, premios, ab)            # ⟲ y otra vez (el otro de la pareja, en el mismo instante)
    paso["sub6"] = [m for m in A.rx if m[0] == 6]
    paso["sub3_mira"] = [m[1] for m in C.rx if m[0] == 3]
    paso["abiertas"] = dict(ab)
    with salas._mesa_lock:
        salas.OCUPACION.pop(rid, None)
        LC.CARRERAS.pop(rid, None)
    (LC.COOP_DOCE_CAJAS, LC._orden_de_la_sala, LC.GORILA_TOPE_APERTURA, LC.CHASE_NPC_RITMO,
     LC.CHASE_NPC_REALISTA) = _bk
    return paso


_p = _ronda12(True)
ok(_p["inicio"] == [[bytes([3, 0])], [bytes([3, 7])], [bytes([3, 0])]],
   f"arranca la columna 1: el 1.º y el 7.º reciben SU turno, el resto mira al 1.º ({_p['inicio']})")
ok(_p["a_abrio"] == [1, 1, 1], f"abre el de arriba: nadie recibe otro turno (al de abajo no se le reinician los 6 s) ({_p['a_abrio']})")
ok(_p["col2"] == [bytes([3, 3])], f"abren los dos: la columna 2, el 2.º elige con su NPC de pareja ({_p['col2']})")
ok(len(_p["sub6"]) == 1 and _p["sub6"][0][1] == 12 and len(_p["abiertas"]) == 12 and len(set(_p["abiertas"].values())) == 12,
   f"abren los 12 (12 cajas distintas) y hay UN solo revelado con 12 ({len(_p['sub6'])} sub6)")
ok(_p["sub3_mira"][:2] == [0, 3], f"el que mira ve las columnas en orden ({_p['sub3_mira']})")
_q = _ronda12(False)
ok(_q["inicio"][1] == [bytes([3, 0])] and _q["sub6"] and _q["sub6"][0][1] == 6 and len(_q["abiertas"]) == 6,
   f"⟲ sin COOP_DOCE_CAJAS: de a uno (el 7.º mira el turno del 1.º) y 6 cajas ({_q['inicio'][1]})")
ok(len(_q["sub6"]) == 2, f"⟲ y el camino de 6, que no tiene la guarda, con dos llamadas a la vez revela DOS veces "
   f"({len(_q['sub6'])}): por eso la de 12 (dos eligiendo juntos) la necesita")



def _carrera12():
    """⛔ lo medido en el espejo el 04-dic: NPC con temporizador (CHASE_NPC_RITMO) y los dos humanos de una pareja
    abriendo en el MISMO instante. El revelado tiene que salir DESPUÉS de los `sub 5` de todos los NPC."""
    import time as _t
    _bk = (LC.COOP_DOCE_CAJAS, LC._orden_de_la_sala, LC.GORILA_TOPE_APERTURA, LC.CHASE_NPC_RITMO, LC.CHASE_NPC_REALISTA)
    LC.COOP_DOCE_CAJAS, LC.GORILA_TOPE_APERTURA, LC.CHASE_NPC_RITMO, LC.CHASE_NPC_REALISTA = True, 0, 0.05, False
    rid = sala(doce=True)
    A, B = _Conn(2), _Conn(8)
    fila = [(0, None), (1, None), (2, A), (3, None), (4, None), (5, None),
            (6, None), (7, None), (8, B), (9, None), (10, None), (11, None)]
    LC._orden_de_la_sala = lambda r, d: [x for x in fila]
    with salas._mesa_lock:
        LC.CARRERAS[rid] = {}
        premios = LC._tablero_de_la_sala(LC.CARRERAS[rid], rid)
        ab = LC.CARRERAS[rid].setdefault("cajas_abiertas", {})
    LC._avanzar_turno(rid, [A, B], premios, ab)
    _t.sleep(0.4)                                          # las columnas 1 y 2 (NPC) abren con su temporizador
    ab[2], ab[8] = [i for i in range(12) if i not in ab.values()][:2]
    LC._avanzar_turno(rid, [A, B], premios, ab)            # los dos humanos, en el mismo instante
    LC._avanzar_turno(rid, [A, B], premios, ab)
    pend = sum(1 for m in A.rx if m[0] == 5)
    _t.sleep(1.0)
    sub5 = [i for i, m in enumerate(A.rx) if m[0] == 5]
    sub6 = [i for i, m in enumerate(A.rx) if m[0] == 6]
    with salas._mesa_lock:
        salas.OCUPACION.pop(rid, None)
        LC.CARRERAS.pop(rid, None)
    (LC.COOP_DOCE_CAJAS, LC._orden_de_la_sala, LC.GORILA_TOPE_APERTURA, LC.CHASE_NPC_RITMO,
     LC.CHASE_NPC_REALISTA) = _bk
    return pend, sub5, sub6


_pend, _s5, _s6 = _carrera12()
ok(len(_s5) == 10 and len(_s6) == 1 and _s6[0] > max(_s5),
   f"NPC con temporizador + la pareja abriendo junta: los 10 `sub 5` de los NPC y DESPUÉS un solo revelado "
   f"({len(_s5)} sub5, {len(_s6)} sub6)")
ok(_pend < 10, f"⟲ y la prueba sí arma la carrera: cuando abrió la pareja, quedaban NPC sin su `sub 5` ({_pend} de 10)")

salas.poner_duo(r6, False)
ok(salas.equipos_fijos(r6) is None and salas.equipo_de(r6, 1) == 1 and salas.equipo_de(r6, 3) == 2,
   "⟲ apagar el dúo: la sala vuelve a 3 contra 3")

print()
if FALLAS:
    print(f"❌ {len(FALLAS)} falla(s)")
    sys.exit(1)
print("✅ todo bien")
