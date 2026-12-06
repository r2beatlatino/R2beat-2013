#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_gacha_codigo — las cápsulas Cupido y económicas (658/694/695/772) se ABREN (★ 06-dic-2026).

Eñeños: «los ítems sí existen: cada una trae un char f y m, y ítems que sí están en la tienda». El `index` del bombo viene
con el CÓDIGO DE PERÍODO de la tienda en la cifra de los miles (119203 = Eros 110203 + 9 · 1002379 = Profecía 97%
1000379 + 2 · 1205003 = Pack de Auto Impulsor 2 1200003 + 5). Sin las tablas del cliente (no viajan en este repo): una
tabla de gacha chica y un catálogo de mentira con la misma forma. Cada regla con su control al revés (⟲).

    python pruebas/probar_gacha_codigo.py
"""
import os
import sys
import tempfile
import time

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass
_TMP = tempfile.mkdtemp(prefix="r2_gachacod_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")
os.environ["R2_PANEL_DB"] = os.path.join(_TMP, "panel.db")
TABLA = os.path.join(_TMP, "gacha_machine.txt")
os.environ["R2_GACHA_TABLA"] = TABLA
open(TABLA, "w", encoding="cp1252").write("""
<machine Modelid="0" Capsule="695" IsNormal="Y">
	<item index="129180" Name="Afrodita" Type="RCOIN|CHARGACHA" Chance="200"> </item>
	<item index="1205003" Name="Pack de Auto Impursor x 200" Type="RCOIN|NORMAL" Chance="3000" Value="200"> </item>
	<item index="1002379" Name="Profecia 97%" Type="CASH|NORMAL" Chance="700"> </item>
	<item index="6152" Name="10,000 Rcoin" Type="RCOIN|MONEY" Chance="500" Value="10000"> </item>
</machine>
<machine Modelid="0" Capsule="999" IsNormal="Y">
	<item index="119999" Name="Un personaje que no existe" Type="RCOIN|CHARGACHA" Chance="200"> </item>
	<item index="1000379" Name="Profecia 97%" Type="CASH|NORMAL" Chance="700"> </item>
</machine>
<machine Modelid="0" Capsule="577">
	<item index="130031" Name="Dark Observador"> </item>
	<item index="1200003" Name="Pack de Auto Impulsor 2" Value="7"> </item>
</machine>
""")

FALLAS = []


def ok(cond, texto):
    print(("  ok   " if cond else "  ⛔   ") + texto)
    if not cond:
        FALLAS.append(texto)


from servidor import shop_catalog, gacha                          # noqa: E402
from servidor.misiones import db_create_char                     # noqa: E402
from servidor.basedatos import db_add_inventory, db_get_char     # noqa: E402


def item(idx, nombre, fam, dur, **extra):
    return dict({"index": idx, "name": nombre, "family": fam, "durations": dur, "pack_index": 0, "pack_count": 0,
                 "setitem": None, "shop_index": "0503", "effect": 0, "cash": False}, **extra)


shop_catalog.CATALOG.clear()
shop_catalog.CATALOG.update({
    120180: item(120180, "Afrodita", "hero_mode", {"PI": 3600}),
    130031: item(130031, "Dark Observador", "hero_mode", {"PI": 3600}),
    1000379: item(1000379, "Profecía 97%", "prophecy", {"P3": 3600, "P7": 3600, "P30": 3600}),
    1200003: item(1200003, "Pack de Auto Impulsor 2", "booster", {"P": 3600}, pack_index=1000999, pack_count=200),
    1000999: item(1000999, "Auto Impulsor", "booster", {"PN": 3600}),
    152: item(152, "10,000 Rcoin", "rcoin", {"PN": 3600}),
})
shop_catalog._LOADED = True

print("§1 · cargar: la máquina con el código ya NO es incompleta")
gacha.cargar()
ok(695 in gacha.MAQUINAS and 695 not in gacha.MAQUINAS_INCOMPLETAS, "695 (Cupido 2) se puede abrir")
ok(gacha.se_puede_abrir(695)[0], "se_puede_abrir(695) = sí")
ok(999 in gacha.MAQUINAS_INCOMPLETAS, "⟲ un CHARGACHA cuyo personaje NO está en la tienda sigue dejando la máquina incompleta")

print("§2 · item_real: se saca el código de los miles sólo si hace falta")
ok(gacha.item_real({"item": 129180}) == 120180, "129180 → Afrodita 120180 (código 9)")
ok(gacha.item_real({"item": 1002379}) == 1000379, "1002379 → Profecía 97% 1000379 (código 2)")
ok(gacha.item_real({"item": 1205003}) == 1200003, "1205003 → Pack de Auto Impulsor 2 1200003 (código 5)")
ok(gacha.item_real({"item": 130031}) == 130031, "⟲ un ítem que SÍ está en la tienda queda igual")
ok(gacha.item_real({"item": 119999}) == 119999, "⟲ si sin el código tampoco existe, queda igual")

print("§3 · la entrega: como una compra de la tienda con ese período")
db_create_char(7, {"char_id": 130900, "nick": "prueba", "parts": []})
p = {x["item"]: x for x in gacha.premios_de(695)}
real, txt = gacha.entregar(7, p[129180], db_add_inventory)
inv = {e["id"]: e for e in db_get_char(7)["inventory"] if isinstance(e, dict)}
ok(real == 120180 and 120180 in inv and int(inv[120180].get("exp", 0)) == 0, f"Afrodita entra permanente ({txt})")
real, txt = gacha.entregar(7, p[1002379], db_add_inventory)
inv = {e["id"]: e for e in db_get_char(7)["inventory"] if isinstance(e, dict)}
dias = (int(inv[1000379].get("exp", 0)) - time.time()) / 86400
ok(real == 1000379 and 29.5 < dias < 30.5, f"la Profecía 97% dura 30 días ({dias:.1f}) — código 2 = P30")
real, txt = gacha.entregar(7, p[1205003], db_add_inventory)
inv = {e["id"]: e for e in db_get_char(7)["inventory"] if isinstance(e, dict)}
ok(real == 1000999 and int(inv[1000999].get("cant", 0)) == 200 and 1200003 not in inv,
   f"el pack se abre: 200 cargas de Auto Impulsor, como al comprarlo ({txt})")
p577 = {x["item"]: x for x in gacha.premios_de(577)}
real, txt = gacha.entregar(8, p577[1200003], db_add_inventory) if db_create_char(8, {"char_id": 130900, "nick": "otro", "parts": []}) is None else (0, "")
inv = {e["id"]: e for e in db_get_char(8)["inventory"] if isinstance(e, dict)}
ok(real == 1200003 and int(inv[1200003].get("cant", 0)) == 7, "⟲ una máquina de siempre: el premio entra como antes (crudo, con su Value)")

print()
print("todo bien" if not FALLAS else f"⛔ {len(FALLAS)} falla(s)")
sys.exit(1 if FALLAS else 0)
