#!/usr/bin/env python3
# -*- coding: utf-8 -*-
r"""probar_ventana_duo — la ventana de CREAR SALA con DÚO (docs/MODO_DUO.md, 03-dic-2026): JUGADORES (6 / 12) y
EQUIPOS (2 / 4 / DÚO) en la dll (`sala12.c`, s12w_*), con su hoja y su tabla de resúmenes (`ventana_datos.h`).

    §1 la tabla de resúmenes: un corte por sala distinta, el mismo para       ⟲ dos entradas cambiadas: lo caza
       las combinaciones que son la misma sala (las reglas de la ventana)
    §2 las reglas de la dll (compiladas con Zig de sala12.c, sin copiar):     ⟲ sala12.c con DÚO → «4 equipos»:
       lo apagado, lo que se corrige solo y los bits del FF10, LEÍDOS POR         el server lee otra sala
       EL SERVER (pide_doce / pide_cuatro / pide_duo) = la sala elegida
       (sin Zig — ni ZIG ni en el PATH — §2 se salta y lo dice; `--exigir-c` lo vuelve error, como en la CI)

    python pruebas/probar_ventana_duo.py [--exigir-c]
"""
import itertools
import os
import re
import shutil
import subprocess
import sys
import tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, RAIZ)
try:
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")
except Exception:                                                # noqa: BLE001
    pass
_TMP = tempfile.mkdtemp(prefix="r2_ventana_")
os.environ["R2_BASE"] = os.path.join(_TMP, "datos.db")            # ⛔ ANTES de importar el server
os.environ["R2_LOG"] = os.path.join(_TMP, "servidor.log")
os.environ["R2_SESIONES"] = os.path.join(_TMP, "sesiones.json")
from servidor.lobby_salas import pide_cuatro, pide_doce, pide_duo      # noqa: E402

FUENTE = os.path.join(RAIZ, "herramientas", "dll_d3d9", "fuente")
TIPOS = ["equipo", "personal", "relevo", "colab", "jefe"]
FALLAS = []


def ok(cond, txt):
    print(("  ✅ " if cond else "  ❌ ") + txt)
    if not cond:
        FALLAS.append(txt)
    return cond


# ═══ la ESPECIFICACIÓN (lo que pidió Eñeños con la maqueta A3): qué sala sale de cada combinación ═══════════════════
def sala_de(tipo, jug, eq, relevo12=True):
    """(tipo, 6|12, equipos) de la sala que se crea: equipos = 'duo' | 2 | 4 | None (personal / colab / jefe)"""
    if tipo == "colab":                             # ★ 03-dic (Eñeños): «que el cooperativo permita marcar 6 y 12»
        return tipo, jug, None
    if tipo == "jefe":                              # ★ 03-dic (Eñeños): Batalla de Jefes con 6 o 12, sin «equipos»
        return tipo, jug, None
    if tipo == "relevo" and not relevo12:
        jug = 6
    if tipo == "personal":
        return tipo, jug, None
    if eq == "duo":
        return tipo, jug, "duo"
    if jug == 12 and (eq == 4 or tipo == "relevo"):
        return tipo, 12, 4
    return tipo, jug, 2


# ═══ §1 la tabla de resúmenes ═════════════════════════════════════════════════════════════════════════════════════
def leer_tabla(texto):
    m = re.search(r"S12W_RESUMEN\[2\]\[5\]\[2\]\[3\] = \{(.*?)\};", texto, re.S)
    nums = [int(n) for n in re.findall(r"\d+", m.group(1))]
    assert len(nums) == 60, len(nums)
    return {k: nums[i] for i, k in enumerate(itertools.product(range(2), range(5), range(2), range(3)))}


def leer_textos(texto):
    return {int(n): s.strip() for n, s in re.findall(r"corte (\d+): (.+)", texto)}


def texto_esperado(m, t, j, e):
    """lo que tiene que decir el resumen de esa combinación (la sala que de verdad se crea)"""
    tipo, jug, eqs = sala_de(TIPOS[t], (6, 12)[j], (2, 4, "duo")[e])
    nom_t = {"equipo": "Equipo", "relevo": "Relevo", "personal": "Personal", "colab": "Colaboración",
             "jefe": "Batalla de Jefes"}[tipo]
    if tipo == "jefe" and jug == 12:                # ★ 03-dic (Eñeños): «12 jugadores 4 equipos», un capitán por equipo
        return f"Sala de 12 · 4 equipos · {nom_t}"
    if tipo in ("colab", "jefe"):
        return f"Sala de {jug} · {nom_t}"
    modo = ("Velocidad", "Ítem")[m]
    if eqs is None:
        return f"Sala de {jug} · {nom_t} · {modo}"
    return f"Sala de {jug} · {'DÚO' if eqs == 'duo' else f'{eqs} equipos'} · {nom_t} · {modo}"


def errores_tabla(tabla, textos):
    return [f"{k}: corte {n} dice «{textos.get(n)}», tiene que decir «{texto_esperado(*k)}»"
            for k, n in tabla.items() if textos.get(n) != texto_esperado(*k)]


def s1():
    print("§1 la tabla de resúmenes (ventana_datos.h)")
    h = open(os.path.join(FUENTE, "ventana_datos.h"), encoding="utf-8").read()
    tabla, textos = leer_tabla(h), leer_textos(h)
    mal = errores_tabla(tabla, textos)
    for m in mal[:5]:
        print("     ·", m)
    ok(not mal, f"las 60 combinaciones muestran el resumen de la sala que se crea ({len(set(tabla.values()))} distintos)")
    ok(len(set(tabla.values())) == 26 == len(textos),
       "son 26 salas (11 por modo + colaboración y jefe de 6 y de 12), cada una con su texto")
    malo = dict(tabla)
    a, b = (1, 0, 1, 2), (1, 2, 1, 2)                     # ítem: dúo de 12 en equipo ↔ dúo de 12 en relevo
    malo[a], malo[b] = tabla[b], tabla[a]
    ok(bool(errores_tabla(malo, textos)), "⟲ el revés: con dos entradas cambiadas la tabla NO pasa")


# ═══ §2 las reglas de la dll, compiladas ══════════════════════════════════════════════════════════════════════════
def funcion(src, nombre):
    m = re.search(r"static (?:int|void) %s\([^)]*\)\s*\{.*?\n\}\n" % nombre, src, re.S)
    if not m:
        raise SystemExit(f"⛔ no encuentro {nombre} en sala12.c")
    return m.group(0)


ARNES = r"""
#include <stdio.h>
#define S12_FLAG 0x80
#define S12_FLAG_CUATRO 0x40
#define S12_FLAG_DUO 0x20
static int g_s12_relevo = 1, g_s12w_jug = 0, g_s12w_eq = 0;
%s
%s
%s
int main(void) {
    static const int BASE[5] = { 0x02, 0x00, 0x10, 0x00, 0x02 };   /* el FF10: equipo 0x02 · relevo 0x10 · jefe con 0x02 (el peor caso) */
    for (int rel = 0; rel < 2; rel++) for (int t = 0; t < 5; t++) for (int j = 0; j < 2; j++) for (int e = 0; e < 3; e++) {
        g_s12_relevo = rel; g_s12w_jug = j; g_s12w_eq = e;
        s12w_normalizar(t);
        int off = 0;
        for (int k = 0; k < 5; k++) off |= s12w_apagada(k, t) << k;
        printf("%%d %%d %%d %%d %%d %%d %%d %%d\n", rel, t, j, e, g_s12w_jug, g_s12w_eq, off,
               s12w_bits(BASE[t] | 0x01, t, g_s12w_jug, g_s12w_eq));
    }
    return 0;
}
"""


def zig():
    z = os.environ.get("ZIG") or shutil.which("zig")
    return z if z and os.path.exists(z) else None


def correr_c(src, z):
    c = ARNES % (funcion(src, "s12w_apagada"), funcion(src, "s12w_normalizar"), funcion(src, "s12w_bits"))
    d = tempfile.mkdtemp(prefix="r2_s12w_")
    p = os.path.join(d, "arnes.c")
    exe = os.path.join(d, "arnes.exe")
    open(p, "w", encoding="utf-8").write(c)
    r = subprocess.run([z, "cc", "-O0", "-o", exe, p], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(f"⛔ el arnés no compila:\n{r.stderr}")
    out = subprocess.run([exe], capture_output=True, text=True).stdout
    return [tuple(int(v) for v in l.split()) for l in out.splitlines() if l.strip()]


def errores_c(filas):
    """cada combinación: lo que lee el SERVER del FF10 = la sala de la especificación; lo apagado coherente"""
    mal = []
    for rel, t, j, e, jn, en, off, bits in filas:
        tipo = TIPOS[t]
        esp = sala_de(tipo, (6, 12)[j], (2, 4, "duo")[e], bool(rel))
        d = bytes([bits])
        doce, cuatro, duo = pide_doce(d), pide_cuatro(d), pide_duo(d)
        lee = (tipo, 12 if doce else 6, "duo" if duo else 4 if cuatro else (2 if tipo in ("equipo", "relevo") else None))
        if tipo == "colab":
            lee = (tipo, 12 if doce else 6, None) if not (cuatro or duo) else ("MAL", bits)
        if tipo == "jefe":
            lee = (tipo, 12 if doce else 6, None) if not (cuatro or duo) else ("MAL", bits)
        if lee != esp:
            mal.append(f"{tipo} {(6, 12)[j]} eq{e} relevo12={rel}: el server lee {lee}, se pidió {esp}")
        # lo marcado nunca queda apagado
        marcadas = ({0, 1} - {1 - jn}) | ({2 + en} if tipo in ("equipo", "relevo") else set())
        if any(off >> k & 1 for k in marcadas):
            mal.append(f"{tipo} {(6, 12)[j]} eq{e}: una casilla marcada se ve apagada (off={off:05b})")
    return mal


def s2(exigir):
    print("§2 las reglas de la dll (sala12.c → Zig) leídas por el server")
    z = zig()
    if not z:
        if exigir:
            ok(False, "no hay Zig (ZIG o PATH) y se pidió --exigir-c")
        else:
            print("  ⏭ sin Zig (ni ZIG ni en el PATH): §2 se salta — la CI lo corre con --exigir-c")
        return
    src = open(os.path.join(FUENTE, "sala12.c"), encoding="utf-8").read()
    filas = correr_c(src, z)
    ok(len(filas) == 60, f"el arnés recorre las {len(filas)} combinaciones (2 relevo × 5 tipos × 2 × 3)")
    mal = errores_c(filas)
    for m in mal[:5]:
        print("     ·", m)
    ok(not mal, "el FF10 de cada combinación es, para el server, la sala de la especificación")
    duo6 = [f for f in filas if f[0] == 1 and f[1] == 0 and f[2] == 0 and f[3] == 2][0][7]
    duo12 = [f for f in filas if f[0] == 1 and f[1] == 0 and f[2] == 1 and f[3] == 2][0][7]
    ok(duo6 == 0x23 and duo12 == 0xA3, f"dúo de 6 = 0x{duo6:02X} (0x23) · dúo de 12 = 0x{duo12:02X} (0xA3, lo medido en el espejo)")
    roto = src.replace("if (eq == 2) flags |= S12_FLAG_DUO;", "if (eq == 2) flags |= S12_FLAG_CUATRO;")
    ok(roto != src, "(el revés encontró la línea del DÚO en sala12.c)")
    ok(bool(errores_c(correr_c(roto, z))), "⟲ el revés: con DÚO → «4 equipos» en la dll, el server lee otra sala")
    roto2 = src.replace("tipo != 1 && tipo != 4 && (flags & 0x12)", "tipo != 1 && (flags & 0x12)")
    ok(roto2 != src, "(el revés encontró la regla de Jefe en sala12.c)")
    ok(bool(errores_c(correr_c(roto2, z))), "⟲ el revés: si Jefe dejara pasar los bits de equipos, el server leería un DÚO")
    roto3 = src.replace("if (tipo == 3) return jug ? flags | S12_FLAG : flags;", "if (tipo == 3) return flags;")
    ok(roto3 != src, "(el revés encontró la regla de Colaboración en sala12.c)")
    ok(bool(errores_c(correr_c(roto3, z))), "⟲ el revés: la colaboración de antes (siempre de 6) no da la de 12 que se pidió")


def main():
    s1()
    s2("--exigir-c" in sys.argv)
    print()
    if FALLAS:
        print(f"❌ {len(FALLAS)} falla(s)")
        return 1
    print("✅ la ventana de crear sala con DÚO: todo bien")
    return 0


if __name__ == "__main__":
    sys.exit(main())
