#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_refresh — EL REFRESH y la sala con/sin mejoras (`servidor/mejoras.py`, 04-dic-2026).

Contra una base TEMPORAL, con una `spec.txt` y una tienda chicas, y una conexión de mentira:
    §1 spec.txt: grado de cada ítem y los Refresh de cada grado        ⟲ grado 1: sin Refresh
    §2 los paquetes: 0x14A (alta / borrar) y 0x149 (con y sin los 16 bytes)
    §3 usar el Refresh: −1 Refresh, registro nuevo del grado, 0x149 res OK + FF69
                                                                     ⟲ sin Refresh: 21 · ítem ajeno: 22 · grado 1: 22
                                                                     ⟲ las joyas guardadas no se pierden al refrescar
                                                                     ⟲ otra mejora (joya): 24 sin tocar nada
    §4 la sala: sin Refresh se borran del cliente al sentarse, vuelven al irse; `.refresh on|off` del anfitrión
                                                                     ⟲ un invitado no puede · ⟲ en carrera no se cambia
                                                                     ⟲ en sala sin Refresh no se puede usar: 23
    §5 la lista de salas: «[R] » sólo en las que lo tienen prendido; el nombre guardado no cambia
    §6 la gacha: 6666 -> 666 (y lo que no es de la regla queda igual)
    §7 los enganches (despacho, CONSOLA_SIN_GM)

    python pruebas/probar_refresh.py
"""
import os
import random
import struct
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass

_TMP = tempfile.mkdtemp(prefix="r2_refresh_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")
_SPEC = os.path.join(_TMP, "spec.txt")
os.environ["R2_SPEC_TABLA"] = _SPEC
with open(_SPEC, "w", encoding="cp1252") as _f:
    _f.write('<Spec Index="10120906" Grade="2" VelUI="28" TimeUI="28" JudgeUI="28" DelayUI="28"> </Spec>\n'
             '<Spec Index="10510189" Grade="3" VelUI="30" TimeUI="30" JudgeUI="30" DelayUI="30"> </Spec>\n'
             '<Spec Index="10500001" Grade="1" VelUI="25" TimeUI="25" JudgeUI="25" DelayUI="25"> </Spec>\n')
    for _i, (_v, _t, _j, _d) in enumerate([(28, 28, 28, 28), (61, 25, 14, 17), (28, 61, 17, 11)], 1):
        _f.write(f'<Upgrade Index="10000{_i}" Type="Refresh" Grade="2" VelUI="{_v}" TimeUI="{_t}" '
                 f'JudgeUI="{_j}" DelayUI="{_d}"></Upgrade>\n')
    for _i, (_v, _t, _j, _d) in enumerate([(30, 30, 30, 30), (66, 27, 19, 18)], 1):
        _f.write(f'<Upgrade Index="20000{_i}" Type="Refresh" Grade="3" VelUI="{_v}" TimeUI="{_t}" '
                 f'JudgeUI="{_j}" DelayUI="{_d}"></Upgrade>\n')
    _f.write('<Upgrade Index="669" Type="Upgrade" Level="1" VelUI="1" TimeUI="0" JudgeUI="0" DelayUI="0"></Upgrade>\n')
    _f.write('<Upgrade Index="670" Type="Upgrade" Level="1" VelUI="0" TimeUI="2" JudgeUI="0" DelayUI="0"></Upgrade>\n')

from servidor import mejoras as M, salas, shop_catalog            # noqa: E402

if not os.path.exists(shop_catalog.SHOP_LT):
    _shop = os.path.join(_TMP, "shop_lt.txt")
    with open(_shop, "w", encoding="cp1252") as _f:
        for _sh, _ix, _nm, _ef in (("0509", 666, "Refresh", 1991), ("0509", 668, "Eliminar joya", 0),
                                   ("0302", 10120906, "Patin G2", 0), ("0302", 10510189, "Patin G3", 0),
                                   ("0302", 10500001, "Patin G1", 0)):
            _f.write(f'<Item ShopIndex="{_sh}" Index="{_ix}" Name="{_nm}" ItemEffect="{_ef}" PN="3600"> </Item>' + chr(10))
    shop_catalog.load(_shop)
from servidor.basedatos import cuenta_crear, db_add_inventory, hash_pass   # noqa: E402
from servidor.lucky_star import cuantas                           # noqa: E402
from servidor.misiones import db_create_char                       # noqa: E402

FALLAS = []
G2, G3, G1 = 10120906, 10510189, 10500001


def ok(cond, texto):
    print(("   ✅ " if cond else "   ❌ ") + texto)
    if not cond:
        FALLAS.append(texto)


class St:
    def __init__(self, usn, **kw):
        self.usn, self.en_carrera, self.slot_espectador, self.room_id, self.mandados = usn, False, None, None, []
        self.cerrado = False
        self.__dict__.update(kw)

    def send_ff55(self, cmd, data=b"", name=""):
        self.mandados.append((cmd, bytes(data)))

    def de(self, cmd):
        return [d for c, d in self.mandados if c == cmd]


def jugador(nombre):
    u, _ = cuenta_crear(nombre, hash_pass("x"))
    db_create_char(u, {"char_id": 130900, "gender": 0, "nick": nombre, "parts": []})
    return u


def lee_14a(d):
    modo, n = d[0], struct.unpack_from("<H", d, 1)[0]
    o, filas = 3, {}
    for _ in range(n):
        it = struct.unpack_from("<I", d, o)[0]
        o += 4
        if modo != 2:
            filas[it] = list(struct.unpack_from("<4I", d, o))
            o += 16
        else:
            filas[it] = None
    return modo, filas


# ═══ §1 spec.txt ═══
print("§1 · spec.txt")
ok(M.cargar(), "se lee la spec.txt de prueba")
ok(M.grado_de(G2) == 2 and M.grado_de(G3) == 3 and M.grado_de(G1) == 1, "el grado de cada ítem")
ok(sorted(M.opciones_refresh(G2)) == [100001, 100002, 100003], "grado 2: los Refresh 10000x")
ok(sorted(M.opciones_refresh(G3)) == [200001, 200002], "grado 3: los Refresh 20000x")
ok(M.opciones_refresh(G1) == [] and M.opciones_refresh(999) == [], "⟲ grado 1 y un ítem sin Spec: ninguno")
ok(M.UPGRADES[100002]["vel"] == 61 and M.UPGRADES[669]["tipo"] == "Upgrade", "las stats de cada Upgrade")

# ═══ §2 los paquetes ═══
print("§2 · los paquetes")
p = M.armar_14a({G2: [100002, 669, 0, 0]})
ok(p == bytes([1]) + struct.pack("<HI4I", 1, G2, 100002, 669, 0, 0), "0x14A alta: [modo 1][n][ítem][a b c d]")
ok(M.armar_14a([G2, G3], borrar=True) == bytes([2]) + struct.pack("<HII", 2, G2, G3), "0x14A borrar: [2][n][ítems]")
ok(M.armar_149(0, G2, 666, [100002, 0, 0, 0]) == bytes([0]) + struct.pack("<II4I", G2, 666, 100002, 0, 0, 0),
   "0x149 éxito: con los 16 bytes")
ok(M.armar_149(21, G2, 666, [1, 2, 3, 4]) == bytes([21]) + struct.pack("<II", G2, 666), "⟲ 0x149 error: sin ellos")
ok(M.leer_149(struct.pack("<IIB", G2, 666, 0)) == (G2, 666), "C→S (ítem, 666, 0)")
ok(M.leer_149(struct.pack("<IIB", 666, G2, 0)) == (G2, 666), "⟲ y al revés también")
ok(M.leer_149(b"\x01\x02") is None, "⟲ corto: None")

# ═══ §3 usar el Refresh ═══
print("§3 · usar el Refresh")
U = jugador("patinadora")
s = St(U)
M.h_149_usar(s, 0x149, struct.pack("<IIB", G2, 666, 0))
ok(s.de(0x149) and s.de(0x149)[0][0] == 21, "⟲ sin Refresh: res 21")
db_add_inventory(U, 666, 0, cant=2)
M.h_149_usar(s, 0x149, struct.pack("<IIB", G2, 666, 0))
ok(s.de(0x149)[-1][0] == 22 and cuantas(U, 666) == 2, "⟲ un ítem que no tiene: res 22, no gasta")
db_add_inventory(U, G2, 0)
db_add_inventory(U, G1, 0)
M.h_149_usar(s, 0x149, struct.pack("<IIB", G1, 666, 0))
ok(s.de(0x149)[-1][0] == 22 and cuantas(U, 666) == 2, "⟲ grado 1 (sin Refresh): res 22, no gasta")
M.poner_registro(U, G2, [0, 669, 0, 0])                           # una joya puesta de antes
s.mandados.clear()
random.seed(3)
M.h_149_usar(s, 0x149, struct.pack("<IIB", G2, 666, 0))
r = s.de(0x149)
ok(len(r) == 1 and r[0][0] == M.REFRESH_RES_OK, f"res OK ({r[0][0] if r else None})")
p_, q_, a, b, c, d = struct.unpack_from("<II4I", r[0], 1)
ok(p_ == G2 and q_ == 666 and a in (100001, 100002, 100003), f"P = el ítem, Q = 666, a = un Refresh de grado 2 ({a})")
ok(b == 669 and M.registro(U, G2) == [a, 669, 0, 0], "⟲ la joya que tenía sigue ahí (en el paquete y en la base)")
ok(cuantas(U, 666) == 1, "se gastó UN Refresh")
f69 = s.de(0x69)
ok(len(f69) == 1 and struct.unpack_from("<IH", f69[0], 1) == (666, 1), "FF69 con los que quedan (1)")
s.mandados.clear()
M.h_149_usar(s, 0x149, struct.pack("<IIB", G2, 668, 0))
ok(s.de(0x149) == [bytes([24]) + struct.pack("<II", G2, 668)] and cuantas(U, 666) == 1,
   "⟲ otra mejora (668): res 24, nada cambia")
_rnd = random.Random(0)
ok(all(M.sortear_refresh(G3, rnd=_rnd) in (200001, 200002) for _ in range(50)), "el sorteo de grado 3 queda en su tabla")
M.REFRESH_PESOS[200002] = 0
ok(all(M.sortear_refresh(G3, rnd=_rnd) == 200001 for _ in range(30)), "⟲ con peso 0 no sale nunca")
M.REFRESH_PESOS.clear()

# ═══ §4 la sala ═══
print("§4 · la sala")
s.mandados.clear()
M.al_entrar(s)
m, filas = lee_14a(s.de(0x14A)[0])
ok(m == 1 and filas == {G2: [a, 669, 0, 0]}, "al entrar al lobby: 0x14A con todo")
RID = 501
salas.SALAS_VIVAS[RID] = {"roomid": RID, "nombre": "Sala de prueba"}
salas.poner_anfitrion(RID, U)
s.room_id = RID
s.mandados.clear()
ok(salas.sentar_jugador(s, RID) is not None, "se sienta")
m, filas = lee_14a(s.de(0x14A)[-1])
ok(m == 2 and list(filas) == [G2] and s.mejoras_ocultas, "sala nueva (SIN Refresh): 0x14A modo 2 con sus ítems")
s.mandados.clear()
M.h_149_usar(s, 0x149, struct.pack("<IIB", G2, 666, 0))
ok(s.de(0x149)[0][0] == 23 and cuantas(U, 666) == 1, "⟲ en sala sin Refresh no se usa: res 23, no gasta")

from servidor.chat import comando_chat                             # noqa: E402
V = jugador("invitado")
v = St(V, room_id=RID)
salas.sentar_jugador(v, RID)
salas.CONEXIONES[U] = s
salas.CONEXIONES[V] = v
ok(comando_chat(v, ".refresh on") == ["solo el anfitrion"] and not salas.refresh_de_sala(RID), "⟲ un invitado no puede")
s.en_carrera = True
ok(comando_chat(s, ".refresh on") == ["espera a que termine la carrera"], "⟲ en plena carrera no se cambia")
s.en_carrera = False
s.mandados.clear()
comando_chat(s, ".refresh on")
ok(salas.refresh_de_sala(RID) and not s.mejoras_ocultas, "el anfitrión: .refresh on")
m, filas = lee_14a(s.de(0x14A)[-1])
ok(m == 1 and filas == {G2: [a, 669, 0, 0]}, "y le vuelve todo (0x14A alta)")
ok(comando_chat(s, ".refresh") == ["sala CON refresh", "uso: .refresh on | .refresh off"], ".refresh solo: dice cómo está")

# ═══ §5 la lista ═══
print("§5 · la lista de salas")
fila = next(f for f in salas.salas_publicadas() if f.get("roomid") == RID)
ok(fila["nombre"] == "[R] Sala de prueba", f"con Refresh: «[R] » delante ({fila['nombre']!r})")
ok(salas.SALAS_VIVAS[RID]["nombre"] == "Sala de prueba", "⟲ el nombre guardado no cambia")
comando_chat(s, ".refresh off")
fila = next(f for f in salas.salas_publicadas() if f.get("roomid") == RID)
ok(fila["nombre"] == "Sala de prueba" and s.mejoras_ocultas, "⟲ .refresh off: sin marca, y otra vez sin mejoras")
s.mandados.clear()
salas.levantar_jugador(s)
m, filas = lee_14a(s.de(0x14A)[-1])
ok(m == 1 and G2 in filas and not s.mejoras_ocultas, "al irse de la sala: le vuelven las mejoras")
s.mandados.clear()
M.sincronizar(s, None)
ok(not s.mandados, "⟲ sincronizar sin cambios no manda nada")

# ═══ §6 la gacha ═══
print("§6 · la gacha")
from servidor import gacha                                         # noqa: E402
ok(gacha.item_real({"item": 6666}) == 666, "6666 -> 666 (el Refresh de la tienda)")
ok(gacha.item_real({"item": 6668}) == 668, "6668 -> 668")
ok(gacha.item_real({"item": 10120906}) == 10120906, "⟲ un ítem normal queda igual")
ok(gacha.item_real({"item": 6999}) == 6999, "⟲ si el de 6000 menos no existe, queda igual")

# ═══ §7 los enganches ═══
print("§7 · los enganches")
from servidor import despacho, ajustes                             # noqa: E402
_r = [h for f, h in despacho.RUTAS if f(None, 0x149, b"")] if hasattr(despacho, "RUTAS") else None
ok(_r is None or (_r and _r[0] is M.h_149_usar), "el despacho manda el 0x149 a mejoras")
ok("refresh" in ajustes.CONSOLA_SIN_GM, ".refresh lo puede escribir cualquiera (el anfitrión se controla adentro)")

# ═══ §8 las stats en la carrera (FF24 GO) ═══
print("§8 · las stats en la carrera")
def _cerca(a, b):
    return all(abs(x - y) < 1e-4 for x, y in zip(a, b))
ok(_cerca(M.parametros((25, 25, 25, 25)), (1.08, 360, 0, 3.0)), "25/25/25/25 = los de fábrica del exe (1.08, 360, 0, 3.0)")
ok(_cerca(M.parametros((28, 28, 28, 28)), (1.0824, 371, 0, 3.12)), "28 = la misión 16 (1.0824, 371, 0, 3.12)")
ok(_cerca(M.parametros((33, 33, 33, 33)), (1.0864, 389, 1, 3.32)), "33 = la misión 48 (1.0864, 389, 1, 3.32)")
ok(_cerca(M.parametros((40, 40, 40, 40)), (1.092, 414, 2, 3.6)), "40 = la misión 256 (1.092, 414, 2, 3.6)")
W, _ = cuenta_crear("corredor", hash_pass("x"))
db_create_char(W, {"char_id": 130900, "gender": 0, "nick": "corredor", "parts": [G2]})
ok(M.patin_puesto(W) == G2, "el patín puesto sale de lo que tiene puesto")
w = St(W, room_id=RID, room_slot=3)
comando_chat(s, ".refresh off")
ok(M.cuerpo_go(RID, [w]) == bytes([0, 0]), "sala SIN refresh: el GO de siempre (todos iguales)")
salas.poner_refresh_sala(RID, True)
_g = M.cuerpo_go(RID, [w])
ok(_g[0] == 1 and _g[1] == 3 and _cerca(struct.unpack_from("<fiif", _g, 2), (1.0824, 371, 0, 3.12)) and _g[-1] == 0,
   "sala CON refresh, patín sin mejoras: su <Spec> (28) en el asiento 3")
M.poner_registro(W, G2, [100002, 669, 0, 0])
_g = M.cuerpo_go(RID, [w])
ok(_cerca(struct.unpack_from("<fiif", _g, 2), (1.06 + 0.0008 * 62, 360, 0, 2.68)),
   "con Refresh 100002 (61/25/14/17) + joya 669 (+1 Vel): 62/25/14/17")
ok(M.cuerpo_go(RID, [St(W, room_id=RID, room_slot=2, slot_espectador=7)]) == bytes([0, 0]), "⟲ el que mira no va")
salas.poner_refresh_sala(RID, False)

# ═══ §9 el aviso al entrar ═══
print("§9 · el aviso al entrar a la sala")
import time                                                                 # noqa: E402
salas.poner_refresh_sala(RID, True)
X, _ = cuenta_crear("entra", hash_pass("x"))
db_create_char(X, {"char_id": 130900, "gender": 0, "nick": "entra", "parts": []})
x = St(X, room_id=RID)
salas.sentar_jugador(x, RID)
time.sleep(ajustes.REFRESH_AVISO_ESPERA_S + 0.4)
_av = [d for d in x.de(0x08) if b"Refresh" in d]
ok(len(_av) == 1, "sala CON refresh: al entrar le dice que usa Refresh")
salas.sentar_jugador(x, RID)
time.sleep(ajustes.REFRESH_AVISO_ESPERA_S + 0.4)
ok(len([d for d in x.de(0x08) if b"Refresh" in d]) == 1, "⟲ cambiar de asiento no lo repite")
salas.poner_refresh_sala(RID, False)
y = St(jugador("otro"), room_id=RID)
salas.sentar_jugador(y, RID)
time.sleep(ajustes.REFRESH_AVISO_ESPERA_S + 0.4)
ok(not [d for d in y.de(0x08) if b"Refresh" in d], "⟲ sala SIN refresh: no dice nada")

# ═══ §10 poner una joya ═══
print("§10 · poner una joya de refuerzo")
J = jugador("joyera")
j = St(J)
db_add_inventory(J, G3, 0)
M.h_149_usar(j, 0x149, struct.pack("<IIB", G3, 670, 0))
ok(j.de(0x149)[-1][0] == M.JOYA_RES_SIN_JOYA, "⟲ sin la joya: res 21")
db_add_inventory(J, 670, 0, cant=5)
M.h_149_usar(j, 0x149, struct.pack("<IIB", G2, 670, 0))
ok(j.de(0x149)[-1][0] == 22 and cuantas(J, 670) == 5, "⟲ un patín que no tiene: res 22, no gasta")
j.mandados.clear()
M.h_149_usar(j, 0x149, struct.pack("<IIB", G3, 670, 0))
r = j.de(0x149)
ok(len(r) == 1 and r[0] == bytes([M.JOYA_RES_OK]) + struct.pack("<II4I", G3, 670, 0, 670, 0, 0),
   "res 1 (ventana 0x59) con el registro [0, 670, 0, 0]")
ok(M.registro(J, G3) == [0, 670, 0, 0] and cuantas(J, 670) == 4, "se guardó y se gastó UNA joya")
ok(struct.unpack_from("<IH", j.de(0x69)[-1], 1) == (670, 4), "FF69 con las que quedan (4)")
M.poner_registro(J, G3, [200001, 670, 0, 0])
M.h_149_usar(j, 0x149, struct.pack("<IIB", G3, 670, 0))
ok(M.registro(J, G3) == [200001, 670, 670, 0], "la segunda va al hueco siguiente; el Refresh no se toca")
ok(M.stats_de(J, G3) == (30, 34, 30, 30), f"las stats suman las joyas ({M.stats_de(J, G3)})")
M.h_149_usar(j, 0x149, struct.pack("<IIB", G3, 670, 0))
M.h_149_usar(j, 0x149, struct.pack("<IIB", G3, 670, 0))
ok(j.de(0x149)[-1][0] == M.JOYA_RES_SIN_HUECO and cuantas(J, 670) == 2, "⟲ con los 3 huecos llenos: res 25, no gasta")
j.mejoras_ocultas = True
M.h_149_usar(j, 0x149, struct.pack("<IIB", G3, 670, 0))
ok(j.de(0x149)[-1][0] == 23 and cuantas(J, 670) == 2, "⟲ en sala sin Refresh: res 23, no gasta")

# ═══ §11 los precios fijos ═══
print("§11 · los precios fijos del server")
from servidor import lobby_tienda                                           # noqa: E402
ok(lobby_tienda.precio_de_compra(666, 6)[0] == ajustes.PRECIOS_FIJOS[666] == 100_000, "el Refresh cuesta 100 000")
ok(ajustes.PRECIOS_FIJOS[667] == ajustes.PRECIOS_FIJOS[712] == 50_000, "las cápsulas de joyas 1 y 2: 50 000")
ok(lobby_tienda.precio_de_compra(668, 6)[0] == 3600, "⟲ lo que no está en la lista no cambia")

print()
print("TODO BIEN" if not FALLAS else f"{len(FALLAS)} FALLA(S):\n  - " + "\n  - ".join(FALLAS))
sys.exit(1 if FALLAS else 0)
