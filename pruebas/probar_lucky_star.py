#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_lucky_star — la LUCKY STAR (`servidor/lucky_star.py`, 27-nov-2026).

Contra una base TEMPORAL, con una conexión de mentira que guarda lo que se le manda:
    §1 ganarla: el FF28 con el byte 56 = 1 la acredita (+1 del 298) y el FFC6 [00] sale AL VOLVER, con el FF69
                                                                 ⟲ byte 56 = 0: nada · ⟲ un espectador o fuera de carrera: nada
    §2 el tope: con 10 sin abrir, FFC6 [01] y no suma            ⟲ el tope por día: FFC6 [02]
    §3 abrirla: FFC7 [llave] -> [00][llave][ícono][vence], −1 llave, −1 estrella, +Rcoin del tier, FFAB con el saldo
                                                                 ⟲ sin llave: [02] · sin estrella: [01] · una llave que no es llave: [02]
                                                                 ⟲ nada cambia en la base cuando no se abre
    §4 el tier de cada llave y la tabla (editable)              ⟲ un premio que no es Rcoin se rechaza; tier vacío: [03]
    §5 los enganches (despacho, FF28, FF13, cargas)
    §8 la garantía del set (oro): 8 de oro sin set -> la 9.ª es un set, del juego o del launcher
                                                                 ⟲ la 8.ª NO · ⟲ apagada (0) · ⟲ después de un set vuelve a 0
                                                                 ⟲ plata no cuenta · ⟲ sin sets de su sexo: sorteo normal
                                                                 ⟲ el log viejo (sin tier/tipo) se migra y no cuenta
    §9 los repetidos: prenda que ya tiene -> 5.000 Rcoin (cajita 151) · set entero que ya tiene -> 10.000 (152)
                                                                 ⟲ prenda nueva: la prenda · ⟲ set con una pieza que falta: el set
                                                                 ⟲ la tiene TEMPORAL y el premio es permanente: la prenda

    python pruebas/probar_lucky_star.py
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

_TMP = tempfile.mkdtemp(prefix="r2_lucky_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")

from servidor import catalogo, lucky_star as L, shop_catalog      # noqa: E402

# ★ El repo público no trae `shop_lt.txt` (es del server privado): una tienda CHICA con lo que esta prueba mira.
if not os.path.exists(shop_catalog.SHOP_LT):
    _shop = os.path.join(_TMP, "shop_lt.txt")
    with open(_shop, "w", encoding="cp1252") as _f:
        for _sh, _ix, _nm, _ef in (("0502", 293, "500 Rcoin", 0), ("0502", 294, "1,000 Rcoin", 0),
                                   ("0502", 295, "1,500 Rcoin", 0), ("0509", 298, "Lucky Star", 916),
                                   ("0509", 299, "Gold Key", 917), ("0509", 300, "Silver Key", 918),
                                   ("0509", 301, "Bronze Key", 919), ("0600", 776, "Gold Key S", 917),
                                   ("0600", 777, "Silver Key S", 918), ("0401", 220585, "Cabello", 0),
                                   ("0502", 151, "5,000 Rcoin", 0), ("0502", 152, "10,000 Rcoin", 0),
                                   ("1301", 756, "EXP Chest 1", 0), ("0302", 10310563, "Arriba chico", 0),
                                   ("0303", 10410302, "Abajo chico", 0), ("0402", 10320607, "Arriba chica", 0)):
            _f.write(f'<Item ShopIndex="{_sh}" Index="{_ix}" Name="{_nm}" ItemEffect="{_ef}" PN="3600"> </Item>' + chr(10))
    shop_catalog.load(_shop)
from servidor.basedatos import cuenta_crear, db_add_inventory, db_get_rcoin, hash_pass   # noqa: E402
from servidor.basedatos import db_get_char as _ch                  # noqa: E402
from servidor.misiones import db_create_char                       # noqa: E402

FALLAS = []


def ok(cond, texto):
    print(("   ✅ " if cond else "   ❌ ") + texto)
    if not cond:
        FALLAS.append(texto)


class St:
    def __init__(self, usn, **kw):
        self.usn, self.en_carrera, self.slot_espectador, self.mandados = usn, True, None, []
        self.__dict__.update(kw)

    def send_ff55(self, cmd, data=b"", name=""):
        self.mandados.append((cmd, bytes(data)))

    def de(self, cmd):
        return [d for c, d in self.mandados if c == cmd]


def ff28(estrella):
    d = bytearray(62)
    d[L.BYTE_FF28] = 1 if estrella else 0
    return bytes(d)


def jugador(nombre):
    u, _ = cuenta_crear(nombre, hash_pass("x"))
    db_create_char(u, {"char_id": 130900, "gender": 0, "nick": nombre, "parts": []})
    return u


U = jugador("corredora")

# ═══ §1 ganarla ═══
print("§1 · ganarla")
s = St(U)
ok(L.al_fin_de_carrera(s, ff28(False)) is None and L.cuantas(U, 298) == 0, "⟲ byte 56 = 0: no se da nada")
L.al_volver(s)
ok(not s.mandados, "⟲ y al volver no sale ningún FFC6")
ok(L.al_fin_de_carrera(St(U, slot_espectador=3), ff28(True)) is None and L.cuantas(U, 298) == 0,
   "⟲ un espectador con byte 56 = 1: nada")
ok(L.al_fin_de_carrera(St(U, en_carrera=False), ff28(True)) is None and L.cuantas(U, 298) == 0,
   "⟲ fuera de una carrera: nada")
ok(L.al_fin_de_carrera(s, ff28(True)) == L.GANO_OK and L.cuantas(U, 298) == 1, "byte 56 = 1: +1 Lucky Star en la base, YA")
ok(not s.de(0xC6), "el FFC6 NO sale en el FF28 (todavía está en el cartel)")
L.al_volver(s)
ok(s.de(0xC6) == [b"\x00"], f"al volver: FFC6 [00] ({s.de(0xC6)})")
f69 = s.de(0x69)
ok(len(f69) == 1 and struct.unpack_from("<IH", f69[0], 1) == (298, 1), "y el FF69 con el TOTAL de estrellas (1)")
ok(not s.de(0xCE), "⟲ sin FFCE (el cliente ya se la sumó: la contaría dos veces)")
s.mandados.clear()
L.al_volver(s)
ok(not s.mandados, "⟲ volver otra vez no la repite")

# ═══ §2 los topes ═══
print("§2 · los topes")
U2 = jugador("llena")
db_add_inventory(U2, 298, 0, cant=10)
s2 = St(U2)
ok(L.al_fin_de_carrera(s2, ff28(True)) == L.GANO_TIENE_10 and L.cuantas(U2, 298) == 10, "con 10 sin abrir: no suma")
L.al_volver(s2)
ok(s2.de(0xC6) == [b"\x01"] and not s2.de(0x69), "FFC6 [01] («ya tenés las 10»), sin FF69")
U3 = jugador("tramposa")
_tope = L.TOPE_POR_DIA
L.TOPE_POR_DIA = 2
for _ in range(2):
    L.al_fin_de_carrera(St(U3), ff28(True))
s3 = St(U3)
ok(L.al_fin_de_carrera(s3, ff28(True)) == L.GANO_ERROR and L.cuantas(U3, 298) == 2, "⟲ pasado el tope del día: no suma")
L.al_volver(s3)
ok(s3.de(0xC6) == [b"\x02"], "FFC6 [02] (error)")
L.TOPE_POR_DIA = _tope

# ═══ §3 abrirla ═══
print("§3 · abrirla")
U4 = jugador("abridora")
r0 = db_get_rcoin(U4)
s4 = St(U4)
L.abrir(s4, struct.pack("<I", 301))
ok(s4.de(0xC7) == [struct.pack("<BII", 2, 301, 0)] and db_get_rcoin(U4) == r0, "⟲ sin llave: FFC7 [02] y nada cambia")
db_add_inventory(U4, 301, 0, cant=2)
s4.mandados.clear()
L.abrir(s4, struct.pack("<I", 301))
ok(s4.de(0xC7) == [struct.pack("<BII", 1, 301, 0)] and L.cuantas(U4, 301) == 2, "⟲ sin estrella: FFC7 [01] y la llave queda")
s4.mandados.clear()
L.abrir(s4, struct.pack("<I", 298))
ok(s4.de(0xC7)[0][:1] == b"\x02", "⟲ mandar la estrella como «llave»: [02]")
s4.mandados.clear()
L.abrir(s4, b"\x01")
ok(s4.de(0xC7)[0][:1] == b"\x02", "⟲ un paquete corto: igual contesta ([02])")
db_add_inventory(U4, 298, 0, cant=3)
s4.mandados.clear()
_exp0 = int(_ch(U4).get("exp", 0) or 0)
L.abrir(s4, struct.pack("<I", 301))
c7 = s4.de(0xC7)
ok(len(c7) == 1 and len(c7[0]) == 13 and struct.unpack("<BIII", c7[0])[:3] == (0, 301, L.ICONO_EXP),
   f"FFC7 [00][301][ícono {L.ICONO_EXP} = EXP Chest][vence] ({c7[0].hex() if c7 else c7})")
_exp = int(_ch(U4).get("exp", 0) or 0)
ok(_exp - _exp0 in [v for _t, v, _c in L.PREMIOS_POR_DEFECTO["bronce"]] and db_get_rcoin(U4) == r0,
   f"bronce = EXP: +{_exp - _exp0} de exp (de la tabla por defecto) y el Rcoin no se toca")
ok(L.cuantas(U4, 301) == 1 and L.cuantas(U4, 298) == 2, "−1 llave y −1 estrella en la base")
ok(s4.de(0xB9) == [struct.pack("<I", _exp)] and not s4.de(0xAB), "FFB9 con la exp nueva (sin FFAB: no cambió el Rcoin)")
ok(sorted(struct.unpack_from("<I", d, 1)[0] for d in s4.de(0x69)) == [298, 301], "FF69 de la llave y de la estrella")
ok(sorted(v for _t, v, _c in L.PREMIOS_POR_DEFECTO["plata"]) == [4000, 5000, 10000]
   and all(t == "rcoin" for t, _v, _c in L.PREMIOS_POR_DEFECTO["plata"]), "plata = Rcoin de 4.000 a 10.000")
ok(L.PREMIOS_POR_DEFECTO["oro"] == [], "oro: la ropa NO viene en el repo (se carga la de la temporada)")
# una llave vieja SIN cargas (comprada antes) también abre, y se gasta entera
U5 = jugador("vieja")
from servidor.basedatos import db_get_char, db_save_uno           # noqa: E402
ch = db_get_char(U5)
ch["inventory"] = [{"id": 299, "exp": 0}, {"id": 298, "exp": 0, "cant": 1}]
db_save_uno(U5, ch)
r5 = db_get_rcoin(U5)
s5 = St(U5)
L.abrir(s5, struct.pack("<I", 299))
ok(s5.de(0xC7) == [struct.pack("<BII", 3, 299, 0)] and L.cuantas(U5, 299) == 1 and L.cuantas(U5, 298) == 1,
   "⟲ oro SIN ropa cargada: [03] y no gasta ni la llave ni la estrella")
L.poner_premios("oro", [{"tipo": "rcoin", "valor": 5000, "chance": 1}])
s5.mandados.clear()
L.abrir(s5, struct.pack("<I", 299))
ok(s5.de(0xC7)[0][:1] == b"\x00" and L.cuantas(U5, 299) == 0 and L.cuantas(U5, 298) == 0,
   "una llave guardada SIN cargas (de antes) abre y se gasta")
ok(db_get_rcoin(U5) == r5 + 5000 and s5.de(0xAB) == [struct.pack("<I", r5 + 5000)], "+5.000 Rcoin y FFAB con el saldo")
ok(struct.unpack("<BIII", s5.de(0xC7)[0])[2] == 151, "el popup con la cajita de 5.000 (151)")
ok(not s5.de(0x69), "⟲ con 0 no se manda FF69 (un count 0 el cliente lo lee como 1)")

# ═══ §4 tiers y tabla ═══
print("§4 · los tiers y la tabla")
ok(L.LLAVES == {776: "oro", 777: "plata", 299: "oro", 300: "plata", 301: "bronce"}, "las 5 llaves del exe, con su tier")
_efecto = {299: "917", 300: "918", 301: "919", 776: "917", 777: "918"}
shop_catalog.get(0)
ok(all(str((shop_catalog.CATALOG.get(k) or {}).get("effect")) == _efecto[k] for k in _efecto), "el tier coincide con el ItemEffect de la tienda (917 oro · 918 plata · 919 bronce)")
L.poner_premios("plata", [{"tipo": "rcoin", "valor": 200, "chance": 1}, {"tipo": "rcoin", "valor": 20000, "chance": 0}])
ok([f["valor"] for f in L.premios("plata")] == [200, 20000] and L.sortear("plata", random.Random(1))["valor"] == 200,
   "la tabla se edita; chance 0 nunca sale")
for _malo, _por in (({"tipo": "ropa", "valor": 1}, "un tipo que no existe"),
                    ({"tipo": "item", "item": 999999999}, "una prenda que no está en la tienda"),
                    ({"tipo": "set", "items": []}, "un set vacío"),
                    ({"tipo": "exp", "valor": 0}, "EXP 0"),
                    ({"tipo": "item", "item": 220585, "sexo": 7}, "un sexo raro")):
    try:
        L.poner_premios("oro", [_malo])
        ok(False, f"⟲ {_por} tendría que rechazarse")
    except ValueError:
        ok([f["valor"] for f in L.premios("oro")] == [5000], f"⟲ {_por}: rechazado, la tabla queda")
L.poner_premios("bronce", [])
U6 = jugador("sinpremio")
db_add_inventory(U6, 301, 0, cant=1)
db_add_inventory(U6, 298, 0, cant=1)
s6 = St(U6)
L.abrir(s6, struct.pack("<I", 301))
ok(s6.de(0xC7) == [struct.pack("<BII", 3, 301, 0)] and L.cuantas(U6, 301) == 1 and L.cuantas(U6, 298) == 1,
   "⟲ un tier sin premios: [03] (error) y no gasta nada")

# ═══ §4b la ropa del oro ═══
print("§4b · la ropa (prenda y set, por sexo)")
L.poner_premios("oro", [{"tipo": "item", "item": 10320607, "sexo": 1, "chance": 1}])
U7 = jugador("chico")                                               # (jugador() crea gender 0)
db_add_inventory(U7, 299, 0, cant=2)
db_add_inventory(U7, 298, 0, cant=2)
s7 = St(U7)
L.abrir(s7, struct.pack("<I", 299))
ok(s7.de(0xC7) == [struct.pack("<BII", 3, 299, 0)] and L.cuantas(U7, 298) == 2,
   "⟲ sólo hay ropa de chica y el personaje es chico: [03], no gasta nada")
L.poner_premios("oro", [{"tipo": "item", "item": 10320607, "sexo": 1, "chance": 1},
                        {"tipo": "set", "items": [10310563, 10410302], "sexo": 0, "chance": 1}])
s7.mandados.clear()
L.abrir(s7, struct.pack("<I", 299))
_inv = [int(e["id"]) for e in _ch(U7).get("inventory", [])]
ok(10310563 in _inv and 10410302 in _inv and 10320607 not in _inv, "el chico recibe el SET de chico (las 2 piezas), no la de chica")
ok(struct.unpack("<BIII", s7.de(0xC7)[0])[:3] == (0, 299, 10310563), "el popup con el ícono de la primera pieza")
ok(sorted(struct.unpack_from("<I", d, 0)[0] for d in s7.de(0xCE)) == [10310563, 10410302],
   "las piezas entran con su FFCE silencioso (el cartel es el del FFC7)")
ok(all(e.get("exp", 1) == 0 for e in _ch(U7)["inventory"] if int(e["id"]) in (10310563, 10410302)), "permanentes")
_r = L.premios("oro")
ok(L.piezas_de(_r[1]) == [10310563, 10410302] and L.piezas_de(_r[0]) == [10320607], "piezas_de: la prenda y las del set")
# si dar el premio falla, lo gastado vuelve
_orig = L._entregar
L._entregar = lambda *a, **k: (_ for _ in ()).throw(RuntimeError("se cayó"))
s7.mandados.clear()
_antes = (L.cuantas(U7, 299), L.cuantas(U7, 298))
L.abrir(s7, struct.pack("<I", 299))
L._entregar = _orig
ok(s7.de(0xC7)[0][:1] == b"\x03" and (L.cuantas(U7, 299), L.cuantas(U7, 298)) == _antes,
   "⟲ si dar el premio falla: [03] y la llave y la estrella vuelven")

# ═══ §4c el launcher (sin llave) ═══
print("§4c · desde el launcher (sin llave)")
L.poner_premios("plata", [{"tipo": "rcoin", "valor": 4000, "chance": 1}])
U8 = jugador("launcher")
ok(L.abrir_desde_launcher(U8, "plata") == {"res": L.RES_SIN_ESTRELLA}, "⟲ sin estrellas: res 1, nada cambia")
db_add_inventory(U8, 298, 0, cant=2)
r8 = db_get_rcoin(U8)
_l = L.abrir_desde_launcher(U8, "plata")
ok(_l["res"] == 0 and _l["tipo"] == "rcoin" and _l["valor"] == 4000 and db_get_rcoin(U8) == r8 + 4000,
   "plata SIN llave: +4.000 Rcoin")
ok(L.cuantas(U8, 298) == 1 and all(L.cuantas(U8, k) == 0 for k in L.LLAVES), "gasta UNA estrella y ninguna llave")
ok(L.abrir_desde_launcher(U8, "diamante") == {"res": L.RES_ERROR} and L.cuantas(U8, 298) == 1,
   "⟲ un tier que no existe: error, no gasta")
_e = L.estado(U8)
ok(_e["estrellas"] == 1 and [o["tier"] for o in _e["opciones"]] == ["oro", "plata", "bronce"]
   and {o["tier"]: o["da"] for o in _e["opciones"]} == {"bronce": "exp", "plata": "rcoin", "oro": "ropa"},
   "estado: cuántas estrellas y qué da cada opción")
# el candado: la última estrella, pedida dos veces a la vez (el juego y el launcher), se abre UNA sola vez
import threading                                                     # noqa: E402
_res = []
_hilos = [threading.Thread(target=lambda: _res.append(L.abrir_desde_launcher(U8, "plata")["res"])) for _ in range(4)]
for _h in _hilos:
    _h.start()
for _h in _hilos:
    _h.join()
ok(sorted(_res) == [0, 1, 1, 1] and L.cuantas(U8, 298) == 0 and db_get_rcoin(U8) == r8 + 8000,
   "⟲ 4 pedidos a la vez por la última estrella: UNO abre, los otros 3 dan «sin estrella»")

# ═══ §5 los enganches ═══
print("§5 · los enganches")
src = {n: open(os.path.join(RAIZ, "servidor", n), encoding="utf-8").read()
       for n in ("despacho.py", "lobby_carrera.py", "lobby_salas.py")}
ok("cmd == 0xC7, h_ffc7_lucky_star" in src["despacho.py"], "el despacho manda el FFC7 a lucky_star")
_i = src["lobby_carrera.py"].index("def h_21_ff28")
ok("lucky_star.al_fin_de_carrera(st, data)" in src["lobby_carrera.py"][_i:_i + 6000], "el FF28 mira la estrella")
_j = src["lobby_salas.py"].index("st.en_carrera = False")
ok("lucky_star.al_volver(st)" in src["lobby_salas.py"][_j:_j + 3000], "el FF13 de volver manda el FFC6")
ok(all(catalogo.tiene_cargas(i) for i in (298, 299, 300, 301, 776, 777)) and not catalogo.tiene_cargas(220585),
   "la estrella y las llaves van por cargas (⟲ una prenda no)")

# ═══ §6 la bandera de la pista (FF0C cola[18]) ═══
print("§6 · la bandera de la pista (FF0C)")
from servidor import paquetes as P                                 # noqa: E402
ok(P.FF0C_NOTAS_ESPECIALES is False, "⟲ de fábrica APAGADA (falta medir la sala en vivo con el byte de más)")
_occ = {"char_id": 130900, "slot": 1, "parts": [220585], "nick": "corredora", "exp": 0}
_sin = P.build_ff0c_2013_real(_occ)
P.FF0C_NOTAS_ESPECIALES = True
_con = P.build_ff0c_2013_real(_occ)
P.FF0C_NOTAS_ESPECIALES = False
_i = next((k for k in range(min(len(_sin), len(_con))) if _sin[k] != _con[k]), None)
# ★ 05-dic: SIN byte de más (con él, todo lo de atrás se corría UNO y los círculos salían «nivel 10» en la sala)
ok(len(_con) == len(_sin), "prendida: el FF0C mide LO MISMO (⟲ el 0 insertado corría todo lo de atrás un byte)")
ok(_i is not None and _con[_i] == 1 and _sin[_i] == 0, "sólo la bandera pasa de 0 a 1")
ok(_i is not None and _con[:_i] == _sin[:_i] and _con[_i + 1:] == _sin[_i + 1:],
   "todo lo de antes y lo de después, idéntico byte a byte")
_occ_c = dict(_occ, circulo_insignia=(7, 3))
P.FF0C_NOTAS_ESPECIALES = True
_con_c = P.build_ff0c_2013_real(_occ_c)
P.FF0C_NOTAS_ESPECIALES = False
_sin_c = P.build_ff0c_2013_real(_occ_c)
from servidor.circulos import tope_de                              # noqa: E402
_t = struct.pack("<I", tope_de(3))
ok(_t in _sin_c and _con_c.index(_t) == _sin_c.index(_t),
   "⟲ el tope del círculo (nivel 3) cae en el MISMO byte con la bandera (lo que se rompió en prod)")
ok(_i is not None and len(_sin) - _i == 48 - 18, "y cae en la cola, en el byte 18 (la cola mide 48 sin joyas ni texto)")
ok(P.build_ff0c_2013_real(_occ) == _sin, "⟲ apagada otra vez: el FF0C de siempre")
# ★ 02-dic: el interruptor es la variable R2_LUCKY_STAR (un proceso aparte: ajustes la lee al importarse)
import subprocess                                                  # noqa: E402
def _bandera(valor):
    env = {k: v for k, v in os.environ.items() if k != "R2_LUCKY_STAR"}
    if valor is not None:
        env["R2_LUCKY_STAR"] = valor
    r = subprocess.run([sys.executable, "-c", "from servidor import ajustes; print(ajustes.FF0C_NOTAS_ESPECIALES)"],
                       cwd=RAIZ, env=env, capture_output=True, text=True)
    return r.stdout.strip().splitlines()[-1] if r.stdout.strip() else r.stderr[-200:]
ok(_bandera("1") == "True", "R2_LUCKY_STAR=1 la prende")
ok(_bandera(None) == "False" and _bandera("0") == "False" and _bandera("si") == "False",
   "⟲ sin la variable, en 0 o con otra cosa: apagada")

# ═══ §7 la chance de la estrella (la semilla del FF25) ═══
print("§7 · la chance (el magic del FF25)")
from servidor import lucky_star as L                               # noqa: E402
ok(L.sorteo_del_cliente(100000) == 84 and L.sorteo_del_cliente(100005) == 0,
   "el sorteo del cliente (rand de MSVC): 100000 -> 84 (no sale), 100005 -> 0 (sale), leído del exe")
ok(not any(L.sale_con(m) for m in (0x79CC699F, 0x71F35DBE, 0xD2F92810)),
   "⟲ las 3 carreras del server de prueba del 02-dic (sin estrella en el juego) dan «no sale»")
ok(all(L.sale_con(L.elegir_magic(100)) for _ in range(300)), "chance 100: la estrella sale SIEMPRE")
ok(not any(L.sale_con(L.elegir_magic(0)) for _ in range(300)), "⟲ chance 0: no sale NUNCA")
_v = os.environ.pop("R2_LUCKY_STAR_CHANCE", None)
_n = sum(L.sale_con(L.elegir_magic()) for _ in range(4000))
ok(L.chance() is None and 1000 <= _n <= 1400, f"sin la variable: el sorteo natural del juego (~30 %: {_n / 40:.1f} %)")
for _val, _esp in (("100", 100), ("40", 40), ("150", 100), ("-5", 0), ("abc", None), ("", None)):
    os.environ["R2_LUCKY_STAR_CHANCE"] = _val
    ok(L.chance() == _esp, f"R2_LUCKY_STAR_CHANCE={_val!r} -> {_esp}")
os.environ.pop("R2_LUCKY_STAR_CHANCE", None)
if _v is not None:
    os.environ["R2_LUCKY_STAR_CHANCE"] = _v
ok("lucky_star.elegir_magic()" in src["lobby_carrera.py"] and "os.urandom(4))[0]" in src["lobby_carrera.py"],
   "el FF25 LOADGAME toma el magic de elegir_magic (y si falla, al azar como siempre)")

# ═══ §8 la garantía del set (oro) ═══
print("§8 · la garantía del set (oro)")
random.seed(20261202)
_g_env = os.environ.pop("R2_LUCKY_GARANTIA", None)
ok(L.GARANTIA_SET == 8 and L.garantia_set() == 8, "por defecto: 8 de oro sin set")
for _val, _esp in (("0", 0), ("3", 3), ("-2", 0), ("abc", 8), ("", 8)):
    os.environ["R2_LUCKY_GARANTIA"] = _val
    ok(L.garantia_set() == _esp, f"R2_LUCKY_GARANTIA={_val!r} -> {_esp}")
os.environ.pop("R2_LUCKY_GARANTIA", None)
# el set casi nunca sale por sorteo (1 en un millón): si sale, es la garantía
_SET_CHICO = [10310563, 10410302]
L.poner_premios("oro", [{"tipo": "rcoin", "valor": 4000, "chance": 1_000_000},
                        {"tipo": "set", "items": _SET_CHICO, "sexo": 0, "chance": 1}])
L.poner_premios("plata", [{"tipo": "rcoin", "valor": 4000, "chance": 1}])


def _oro_launcher(u):
    return L.abrir_desde_launcher(u, "oro")


G1 = jugador("garantia")
db_add_inventory(G1, 298, 0, cant=12)
_tipos = [_oro_launcher(G1)["tipo"] for _ in range(8)]
ok(_tipos == ["rcoin"] * 8 and L.oros_sin_set(G1) == 8, f"⟲ las primeras 8 de oro: sorteo normal, también la 8.ª ({_tipos})")
L.abrir_desde_launcher(G1, "plata")
ok(L.oros_sin_set(G1) == 8, "⟲ una de plata en el medio no cuenta (ni corta la racha)")
_9 = _oro_launcher(G1)
_inv = [int(e["id"]) for e in _ch(G1).get("inventory", [])]
ok(_9["tipo"] == "set" and _9["garantia"] is True and all(i in _inv for i in _SET_CHICO),
   "la 9.ª de oro: el SET (garantía), con sus piezas en el inventario")
ok(L.oros_sin_set(G1) == 0, "después del set la cuenta vuelve a 0")
_10 = _oro_launcher(G1)
ok(_10["tipo"] == "rcoin" and not _10["garantia"], "⟲ y la siguiente vuelve al sorteo normal")
# del juego (con llave) y del launcher (sin llave) cuentan juntas
G2 = jugador("mezcla")
db_add_inventory(G2, 298, 0, cant=10)
db_add_inventory(G2, 299, 0, cant=5)
db_add_inventory(G2, 776, 0, cant=5)
s_g = St(G2)
for _k in range(8):
    if _k % 2:
        _oro_launcher(G2)
    else:
        L.abrir(s_g, struct.pack("<I", 299 if _k % 4 else 776))
ok(L.oros_sin_set(G2) == 8 and not [i for i in _SET_CHICO if L.cuantas(G2, i)],
   "4 de oro en el juego (llaves 299 y 776) + 4 en el launcher = 8, sin set")
s_g.mandados.clear()
L.abrir(s_g, struct.pack("<I", 299))
_c7 = s_g.de(0xC7)
ok(_c7 and struct.unpack("<BIII", _c7[0])[:3] == (0, 299, _SET_CHICO[0]) and all(L.cuantas(G2, i) for i in _SET_CHICO),
   "la 9.ª, desde el JUEGO: el set (popup con su ícono)")
with L.almacen._lock:
    _fila = L._con().execute("SELECT llave, tier, tipo, premio FROM lucky_star_log WHERE uid=? AND que='abrio' "
                             "ORDER BY id DESC LIMIT 1", (G2,)).fetchone()
ok(_fila and (_fila["llave"], _fila["tier"], _fila["tipo"]) == (299, "oro", "set") and "garantía" in _fila["premio"],
   f"el log anota llave, tier, tipo y la garantía ({dict(_fila) if _fila else None})")
# apagada
os.environ["R2_LUCKY_GARANTIA"] = "0"
G3 = jugador("singarantia")
db_add_inventory(G3, 298, 0, cant=12)
_tipos = [_oro_launcher(G3)["tipo"] for _ in range(10)]
ok(_tipos == ["rcoin"] * 10, "⟲ R2_LUCKY_GARANTIA=0: 10 de oro sin set y nada la fuerza")
os.environ["R2_LUCKY_GARANTIA"] = "3"
_4 = _oro_launcher(G3)
ok(_4["tipo"] == "set" and _4["garantia"], "con R2_LUCKY_GARANTIA=3 (y 10 ya sin set) la siguiente es el set")
os.environ.pop("R2_LUCKY_GARANTIA", None)
# sin sets de su sexo: sorteo normal, y no se traba
GC = jugador("chicagarantia")
_chc = _ch(GC)
_chc["gender"] = 1
db_save_uno(GC, _chc)
db_add_inventory(GC, 298, 0, cant=10)
_tipos = [_oro_launcher(GC) for _ in range(9)]
ok([t["res"] for t in _tipos] == [0] * 9 and all(t["tipo"] == "rcoin" and not t["garantia"] for t in _tipos),
   "⟲ una chica sin sets de chica: la 9.ª sale del sorteo normal (sin error)")
# el log de antes (sin tier/tipo) se migra, y sus filas no cuentan
import sqlite3                                                     # noqa: E402
_vieja = sqlite3.connect(":memory:")
_vieja.row_factory = sqlite3.Row
_vieja.executescript("CREATE TABLE lucky_star_log (id INTEGER PRIMARY KEY AUTOINCREMENT, uid INTEGER NOT NULL, "
                     "cuando REAL NOT NULL, que TEXT NOT NULL, llave INTEGER NOT NULL DEFAULT 0, "
                     "premio TEXT NOT NULL DEFAULT '');")
_vieja.executemany("INSERT INTO lucky_star_log (uid, cuando, que, llave, premio) VALUES (7, 1, 'abrio', 299, 'rcoin 5000')",
                   [()] * 9)
_conectar = L.almacen.conectar
L.almacen.conectar = lambda: _vieja
try:
    L._con()
    _cols = {r[1] for r in _vieja.execute("PRAGMA table_info(lucky_star_log)").fetchall()}
    ok({"tier", "tipo"} <= _cols and L.oros_sin_set(7) == 0,
       "⟲ un log de antes: gana las columnas tier/tipo, y sus 9 filas viejas no cuentan para la garantía")
finally:
    L.almacen.conectar = _conectar
    L._tablas_ok.discard(id(_vieja))
if _g_env is not None:
    os.environ["R2_LUCKY_GARANTIA"] = _g_env

# ═══ §9 los repetidos -> Rcoin ═══
print("§9 · los repetidos (ropa que ya tiene -> Rcoin)")
ok((L.REPETIDO_RCOIN_ITEM, L.REPETIDO_RCOIN_SET) == (5000, 10000), "prenda repetida 5.000 · set repetido 10.000")
from servidor.cupon import iconos_rcoin                            # noqa: E402
ok(iconos_rcoin().get(5000) == 151 and iconos_rcoin().get(10000) == 152, "las cajitas: 5.000 -> 151 · 10.000 -> 152")
_PRENDA = 220585
L.poner_premios("oro", [{"tipo": "item", "item": _PRENDA, "chance": 1}])
R1 = jugador("repetida")
db_add_inventory(R1, 298, 0, cant=5)
db_add_inventory(R1, 299, 0, cant=5)
s_r = St(R1)
_r0 = db_get_rcoin(R1)
L.abrir(s_r, struct.pack("<I", 299))
ok(struct.unpack("<BIII", s_r.de(0xC7)[0])[:3] == (0, 299, _PRENDA) and L.cuantas(R1, _PRENDA) == 1
   and db_get_rcoin(R1) == _r0 and [struct.unpack_from("<I", d, 0)[0] for d in s_r.de(0xCE)] == [_PRENDA],
   "⟲ una prenda que NO tiene: la prenda (FFCE), sin Rcoin")
s_r.mandados.clear()
L.abrir(s_r, struct.pack("<I", 299))
_c7 = s_r.de(0xC7)
ok(_c7 and struct.unpack("<BIII", _c7[0])[:3] == (0, 299, 151), "la MISMA prenda otra vez: el popup con la cajita de 5.000 (151)")
ok(db_get_rcoin(R1) == _r0 + 5000 and s_r.de(0xAB) == [struct.pack("<I", _r0 + 5000)], "+5.000 Rcoin y su FFAB")
ok(not s_r.de(0xCE) and sum(1 for e in _ch(R1)["inventory"] if int(e["id"]) == _PRENDA) == 1,
   "y la prenda NO se duplica (ni FFCE ni otra entrada)")
with L.almacen._lock:
    _fila = L._con().execute("SELECT tipo, premio FROM lucky_star_log WHERE uid=? AND que='abrio' ORDER BY id DESC LIMIT 1",
                             (R1,)).fetchone()
ok(_fila and _fila["tipo"] == "item" and _fila["premio"].startswith(f"repetido item {_PRENDA} -> rcoin 5000"),
   f"el log lo anota como repetido ({dict(_fila) if _fila else None})")
# la tiene TEMPORAL y el premio es permanente: no es repetido (se la vuelve permanente)
R1b = jugador("temporal")
db_add_inventory(R1b, _PRENDA, int(L.time.time()) + 3 * 86400)
db_add_inventory(R1b, 298, 0, cant=1)
_rb = db_get_rcoin(R1b)
_l = L.abrir_desde_launcher(R1b, "oro")
_e = [e for e in _ch(R1b)["inventory"] if int(e["id"]) == _PRENDA]
ok(_l["tipo"] == "item" and _l["repetido"] is None and db_get_rcoin(R1b) == _rb and len(_e) == 1 and _e[0]["exp"] == 0,
   "⟲ la tenía por 3 días y el premio es permanente: la prenda (queda permanente), sin Rcoin")
# un premio temporal de algo que ya tiene permanente: repetido
L.poner_premios("oro", [{"tipo": "item", "item": _PRENDA, "dias": 30, "chance": 1}])
db_add_inventory(R1b, 298, 0, cant=1)
_l = L.abrir_desde_launcher(R1b, "oro")
ok(_l["tipo"] == "rcoin" and _l["valor"] == 5000 and _l["repetido"] == {"tipo": "item", "items": [_PRENDA]}
   and db_get_rcoin(R1b) == _rb + 5000, "la tiene permanente y sale por 30 días: repetida, 5.000 (launcher)")
# el set
L.poner_premios("oro", [{"tipo": "set", "items": _SET_CHICO, "sexo": 0, "chance": 1}])
R2 = jugador("setrepetido")
db_add_inventory(R2, _SET_CHICO[0], 0)
db_add_inventory(R2, 298, 0, cant=3)
_r2 = db_get_rcoin(R2)
_l = L.abrir_desde_launcher(R2, "oro")
ok(_l["tipo"] == "set" and _l["repetido"] is None and all(L.cuantas(R2, i) == 1 for i in _SET_CHICO)
   and db_get_rcoin(R2) == _r2, "⟲ un set al que le falta una pieza: el set entero (la que falta entra), sin Rcoin")
_l = L.abrir_desde_launcher(R2, "oro")
ok(_l["tipo"] == "rcoin" and _l["valor"] == 10000 and _l["icono"] == 152 and db_get_rcoin(R2) == _r2 + 10000
   and _l["repetido"] == {"tipo": "set", "items": _SET_CHICO}, "el set completo otra vez: 10.000 Rcoin, cajita 152")
ok(all(L.cuantas(R2, i) == 1 for i in _SET_CHICO), "y las piezas no se duplican")
ok(L.oros_sin_set(R2) == 0, "un set repetido también reinicia la garantía (salió un set)")
s_r2 = St(R2)
db_add_inventory(R2, 299, 0, cant=1)
L.abrir(s_r2, struct.pack("<I", 299))
ok(s_r2.de(0xC7) and struct.unpack("<BIII", s_r2.de(0xC7)[0])[:3] == (0, 299, 152) and not s_r2.de(0xCE),
   "desde el juego: el popup con la cajita de 10.000 (152), sin FFCE")
ok(not L.es_repetido(R2, {"tipo": "rcoin", "valor": 5000, "item": 0, "items": ""}),
   "⟲ Rcoin / EXP nunca son «repetidos»")

print()
if FALLAS:
    print(f"❌ {len(FALLAS)} falla(s)")
    sys.exit(1)
print("✅ TODO BIEN")
