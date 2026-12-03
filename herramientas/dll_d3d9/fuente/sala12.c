/* sala12.c — «MODO DE 12 JUGADORES» en la ventana de CREAR SALA (el 6vs6, 10-oct-2026)
 *
 *   anonimo03 (10-oct, con un paint): una tercera casilla en la caja de la derecha, debajo de «Modo de Ítem». Con
 *   Batalla en Equipo = el 6vs6; con Batalla Personal = 12 todos contra todos; ⛔ con Relevo no.
 *   Investigación: documentacion/MODO_6VS6.md §11. Lo que se VE lo arma herramientas/sala12_crear.py
 *   (rnr_ui_sala12.pak: el .rui con `Image_mode12` / `Image_check12` / `Base_mode12`, el fondo y el rótulo).
 *
 *   La ventana es cCreateRoomRegular (vtable 0x879694). Su entrada [3] (0x4BCB10, thiscall, ret 0x10) es la que
 *   atiende el mouse: hace el hit-test del diálogo (`0x686530(&msg 0x931198, &flags 0x9313B4)`, el control tocado
 *   queda en [0x9313BC]) y compara su NOMBRE (`0x688650`). Un nombre nuevo no lo atiende nadie ⇒ esta entrada se
 *   desvía a s12_mensaje, que:
 *     · clic en Base_mode12 → prende/apaga (al prender: si estaba Relevo pasa a Equipo `0x4BC560(0)`, y si estaba
 *       Colaboración o Jefe `[+0x14]` 4/5 pasa a Velocidad `0x4BC340(2)`)
 *     · ⛔ Relevo con el 12 prendido → se deshace en la misma vuelta (anonimo03: «que no se pueda marcar relevo»)
 *     · si después de todo quedó Colaboración o Jefe → el 12 se apaga
 *     · pinta la tilde (`0x686A10` visible) y el rótulo (`0x686A30` corte 1 encendido / 2 normal) en cada vuelta
 *   Los modos de la ventana: [+0x10] 0 equipo · 1 personal · 2 relevo · [+0x14] 1 ítem · 2 velocidad · 4 colab · 5 jefe.
 *
 *   EL AVISO AL SERVER: el FF10 lo arma 0x5C6AF0 (thiscall, 7 args, el 1.º = los flags del modo: 0x01 velocidad,
 *   0x02 equipo, 0x10 relevo — `0x46BC60`). El bit 0x80 no lo usa nadie: con el 12 prendido va 0x80 (las dos llamadas
 *   de la ventana, 0x4BC2BD y 0x4BC31F). El server lo saca del modo y prende la carrera grande de la sala.
 *   [sala12] activo=0 lo apaga.
 *
 *   ★ 15-oct · LOS 4 EQUIPOS (EQUIPOS_4.md). anonimo03: «el modo 12 jugadores pasará a ser el TÍTULO, y el check será elegir
 *   entre "2 equipos", "4 equipos"» · «agregar tercera casilla "solo": si el modo individual está marcado, esa también
 *   lo esté (es diseño de UI que veremos mañana)» · «el relevo sólo podrá marcar "4 equipos"» · el cooperativo, nada.
 *   La casilla única pasa a ser 3 casillas EXCLUYENTES (`g_s12`: 0 ninguna · 2 «2 equipos» · 4 «4 equipos» · 1 «solo»):
 *     · tocar una marcada la desmarca (sala de 6, como antes)
 *     · «2 equipos» / «4 equipos» con Batalla Personal marcada → pasa a Batalla en Equipo; «solo» → a Batalla Personal
 *     · con Relevo marcado sólo vale «4 equipos» (tocar las otras no hace nada)
 *     · y al revés, si el jugador cambia la columna de la izquierda: Personal → «solo» · Equipo con «solo» → «2 equipos»
 *       · Relevo → «4 equipos» · Colaboración / Jefe → ninguna
 *   Al server: 0x80 con cualquiera, y 0x40 con «4 equipos» (en relevo va igual: el relevo de 12 siempre es de 4).
 *
 *   ★ 03-dic · LA VENTANA NUEVA CON DÚO (Eñeños eligió la maqueta A3: «sí, está bien»). La ventana entera se rehizo
 *   (_trabajo/duo/ventana/ventana_real.py → rnr_ui_sala12.pak + ventana_datos.h): JUGADORES (6 / 12) y EQUIPOS
 *   (2 / 4 / DÚO) son dos grupos de casillas; las de «solo» se fueron (Personal + 12 = todos contra todos). Ver
 *   s12w_* abajo y docs/MODO_DUO.md.
 */
#include "sala12_datos.h"
#include "ventana_datos.h"                  /* ★ 03-dic: la ventana nueva con DÚO (ventana_real.py) */

#define S12V(x) (g_s12_base + ((DWORD)(x) - 0x400000))
#define S12_FLAG 0x80
#define S12_FLAG_CUATRO 0x40                /* ★ 15-oct: «4 equipos» */
#define S12_FLAG_DUO 0x20                   /* ★ 03-dic: «DÚO» (equipos de 2, docs/MODO_DUO.md) */

static BYTE *g_s12_base = NULL;
static int   g_s12_relevo = 1;                /* ★ 14-oct: el relevo con el 12 prendido ([sala12] relevo) */
static int   g_s12_item = 1;               /* ★ 13-oct: 12 + ÍTEM permitido ([sala12] item=0 lo vuelve a prohibir) */
static DWORD g_s12_orig = 0;               /* 0x4BCB10 */

typedef int  (__fastcall *F_S12_MSG)(BYTE *self, void *nada, int a, int b, int c, int d);
typedef int  (__fastcall *F_S12_HIT)(BYTE *dlg, void *nada, void *msg, void *flags);
typedef BYTE (__fastcall *F_S12_ES)(void *ctl, void *nada, const char *nombre);
typedef void (__fastcall *F_S12_INT)(void *self, void *nada, int v);
typedef void (__fastcall *F_S12_NOMBRE)(void *dlg, void *nada, const char *nombre, int v);
typedef void (__fastcall *F_S12_FF10)(void *red, void *nada, int flags, int a1, int a2, int a3, int a4, int a5, int a6);

static int s12_tocado(const char *nombre)
{
    void *ctl = *(void **)S12V(0x9313BC);
    return ctl && ((F_S12_ES)S12V(0x688650))(ctl, NULL, nombre);
}

/* ★ 03-dic · LA VENTANA NUEVA (la maqueta A3 de Eñeños, docs/MODO_DUO.md): JUGADORES = «sala de 6» / «sala de 12» y
 *   EQUIPOS = «2 equipos» / «4 equipos» / «DÚO», dos grupos de casillas excluyentes (siempre hay una marcada en cada
 *   uno; las que no valen se ven APAGADAS, no se esconden) + la línea de resumen con los patines (un corte por
 *   combinación, S12W_RESUMEN). Lo de la columna de la izquierda (tipo) y MODO lo sigue manejando el juego.
 *   Las reglas (las mismas que ventana_real.normalizar, que arma la tabla):
 *     · Colaboración → JUGADORES y EQUIPOS apagados (va sin 0x80/0x40/0x20)
 *     · ★ Batalla de Jefes (Eñeños, 03-dic: «que se pueda seleccionar junto a 6 o 12»): JUGADORES sí (12 = 0x80),
 *       EQUIPOS apagado (rojo contra azul con capitanes; nunca 0x40 ni 0x20)
 *     · Personal → EQUIPOS apagado (12 = todos contra todos)
 *     · «4 equipos» sólo en 12 (tocarlo con la de 6 pasa a 12)
 *     · Relevo + 12 → «4 equipos» o DÚO («2 equipos» apagado); [sala12] relevo=0 → relevo sólo de 6
 *   Al server (FF10): 12 = 0x80 · «4 equipos» = 0x40 · DÚO = 0x20 (sala de 6 dúo = sólo 0x20). */
static int g_s12w_jug = 0;                 /* 0 sala de 6 · 1 sala de 12 */
static int g_s12w_eq = 0;                  /* 0 «2 equipos» · 1 «4 equipos» · 2 DÚO */
static int g_s12w_tipo = 0;                /* lo último pintado: 0 equipo · 1 personal · 2 relevo · 3 colab · 4 jefe */

static int s12w_tipo(BYTE *self)           /* [+0x10] 0 equipo · 1 personal · 2 relevo · [+0x14] 4 colab · 5 jefe */
{
    int m = *(int *)(self + 0x14), lado = *(int *)(self + 0x10);
    if (m == 4) return 3;
    if (m == 5) return 4;
    return lado == 1 ? 1 : lado == 2 ? 2 : 0;
}

static int s12w_apagada(int k, int tipo)
{
    if (tipo == 3) return k >= 2;                              /* colaboración: ★ 03-dic 6 o 12 (Eñeños), sin equipos */
    if (k == 1 && tipo == 2 && !g_s12_relevo) return 1;          /* relevo de 12 apagado por el ini */
    if (k >= 2 && (tipo == 1 || tipo == 4)) return 1;           /* personal / jefe: sin equipos */
    if (k == 3 && !g_s12w_jug) return 1;                        /* «4 equipos» sólo en 12 */
    if (k == 2 && tipo == 2 && g_s12w_jug) return 1;            /* relevo de 12: 4 equipos o dúo */
    return 0;
}

static void s12w_normalizar(int tipo)
{
    if (tipo == 2 && !g_s12_relevo) g_s12w_jug = 0;
    if (!g_s12w_jug && g_s12w_eq == 1) g_s12w_eq = 0;
    if (tipo == 2 && g_s12w_jug && g_s12w_eq == 0) g_s12w_eq = 1;
}

static void s12_pintar(BYTE *self)
{
    BYTE *dlg = self + 0xDC;
    int tipo = s12w_tipo(self), modo = *(int *)(self + 0x14) == 1 ? 1 : 0;
    g_s12w_tipo = tipo;
    for (int k = 0; k < S12W_N; k++) {
        int off = s12w_apagada(k, tipo);
        int si = !off && (k < 2 ? g_s12w_jug == k : g_s12w_eq == k - 2);
        ((F_S12_NOMBRE)S12V(0x686A10))(dlg, NULL, S12W_RUI_TILDE[k], si);
        ((F_S12_NOMBRE)S12V(0x686A30))(dlg, NULL, S12W_RUI_ROTULO[k], S12W_CORTE[k][off ? 2 : si ? 1 : 0]);
    }
    ((F_S12_NOMBRE)S12V(0x686A30))(dlg, NULL, S12W_RUI_RESUMEN, S12W_RESUMEN[modo][tipo][g_s12w_jug][g_s12w_eq]);
}

/* ⛔ 1.ª vuelta (anonimo03, 10-oct): «sí marca, pero quedé atascado, sin poder cancelar». Hacía el hit-test del diálogo
 *   YO, antes que el juego, y el juego lo volvía a hacer: los BOTONES (OK / Cancelar) manejan su apretado/soltado en
 *   el hit-test, y dos veces por vuelta se les perdía el clic. ⇒ Ahora NO se toca el hit-test: se deja trabajar al
 *   juego y DESPUÉS se mira qué tocó ([0x9313BC] y el bit 2 de [0x9313B4], que el propio hit-test pone en 0 al
 *   empezar: si no tocó nada de esta ventana, el bit no está).
 *   Y el «arranca en la de 6» va en la APERTURA de la ventana (`0x4A15E0: jmp 0x4BC8B0`, ver s12_abrir). */
static int __fastcall s12_mensaje(BYTE *self, void *nada, int a, int b, int c, int d)
{
    (void)nada;
    int r = ((F_S12_MSG)g_s12_orig)(self, NULL, a, b, c, d);
    int clic = (*(BYTE *)S12V(0x9313B4) & 2) != 0;
    int k = -1;
    for (int q = 0; clic && q < S12W_N && k < 0; q++)
        if (s12_tocado(S12W_RUI_BASE[q])) k = q;
    if (k >= 0) {
        int tipo = s12w_tipo(self), vale = 1;
        if ((tipo == 3 || tipo == 4) && k >= 2) {              /* colaboración o jefe tocando EQUIPOS: a Velocidad */
            ((F_S12_INT)S12V(0x4BC340))(self, NULL, 2);
            tipo = s12w_tipo(self);
        }
        if (k >= 2 && tipo == 1) {                             /* un equipo desde Personal: pasa a Equipo */
            ((F_S12_INT)S12V(0x4BC560))(self, NULL, 0);
            tipo = s12w_tipo(self);
        }
        if (k == 1 && tipo == 2 && !g_s12_relevo) {
            apuntar("  [sala12] relevo de 12 apagado ([sala12] relevo=0)");
            vale = 0;
        } else if (k == 2 && tipo == 2 && g_s12w_jug) {
            apuntar("  [sala12] relevo de 12: «4 equipos» o DÚO");
            vale = 0;
        } else if (k == 3 && tipo == 2 && !g_s12_relevo) {
            apuntar("  [sala12] relevo de 12 apagado ([sala12] relevo=0)");
            vale = 0;
        }
        if (vale) {
            ((F_S12_INT)S12V(0x40B800))(*(void **)S12V(0x9314E4), NULL, 3);      /* el sonido del clic */
            if (k < 2) g_s12w_jug = k;
            else {
                g_s12w_eq = k - 2;
                if (k == 3) g_s12w_jug = 1;                    /* «4 equipos» → sala de 12 */
            }
            s12w_normalizar(tipo);
            apuntar("  [sala12] sala de %d · %s", g_s12w_jug ? 12 : 6,
                    g_s12w_eq == 2 ? "DÚO" : g_s12w_eq == 1 ? "4 equipos" : "2 equipos");
        }
    }
    s12w_normalizar(s12w_tipo(self));
    /* ⛔ 12 + ÍTEM ([sala12] item=0): «empieza sin audio y crashea a los segundos» (anonimo03, 10-oct) */
    if (g_s12w_jug && *(int *)(self + 0x14) == 1 && !g_s12_item) ((F_S12_INT)S12V(0x4BC340))(self, NULL, 2);
    s12_pintar(self);
    return r;
}

/* la ventana se abre (0x4A15E0 hace `jmp 0x4BC8B0` con ecx = la ventana): arranca en sala de 6, «2 equipos» */
typedef void (__fastcall *F_S12_ABRIR)(BYTE *self);
static void __fastcall s12_abrir(BYTE *self)
{
    g_s12w_jug = 0;
    g_s12w_eq = 0;
    ((F_S12_ABRIR)S12V(0x4BC8B0))(self);
    s12w_normalizar(s12w_tipo(self));
    s12_pintar(self);
}

/* los bits del FF10 según la ventana (aparte, para la prueba del banco) */
static int s12w_bits(int flags, int tipo, int jug, int eq)
{
    if (tipo == 3) return jug ? flags | S12_FLAG : flags;     /* colaboración: ★ 03-dic de 6 o de 12, sin equipos */
    if (jug) flags |= S12_FLAG;
    if (tipo != 1 && tipo != 4 && (flags & 0x12)) {           /* equipo (0x02) o relevo (0x10); jefe NO */
        if (eq == 2) flags |= S12_FLAG_DUO;
        else if (eq == 1 && jug) flags |= S12_FLAG_CUATRO;
    }
    return flags;
}

/* las dos llamadas al FF10 de la ventana (0x4BC2BD sin clave, 0x4BC31F con clave) */
static void __fastcall s12_ff10(void *red, void *nada, int flags, int a1, int a2, int a3, int a4, int a5, int a6)
{
    (void)nada;
    int f = s12w_bits(flags, g_s12w_tipo, g_s12w_jug, g_s12w_eq);
    if (f != flags)
        apuntar("  [sala12] crear sala: modo 0x%02X → 0x%02X (sala de %d%s)", flags & 0xFF, f & 0xFF,
                g_s12w_jug ? 12 : 6, (f & S12_FLAG_DUO) ? ", DÚO" : (f & S12_FLAG_CUATRO) ? ", 4 equipos" : "");
    g_s12w_jug = 0;
    g_s12w_eq = 0;
    ((F_S12_FF10)S12V(0x5C6AF0))(red, NULL, f, a1, a2, a3, a4, a5, a6);
}

static int s12_escribir(DWORD va, const void *b, int n)
{
    DWORD viejo = 0;
    if (!VirtualProtect(S12V(va), n, PAGE_EXECUTE_READWRITE, &viejo)) return 0;
    CopyMemory(S12V(va), b, n);
    VirtualProtect(S12V(va), n, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), S12V(va), n);
    return 1;
}

static void sala12_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("sala12", "activo", 1, ini)) {
        apuntar("  [sala12] apagado ([sala12] activo=0)");
        return;
    }
    g_s12_base = (BYTE *)GetModuleHandleA(NULL);
    g_s12_item = (int)GetPrivateProfileIntA("sala12", "item", 1, ini);
    /* ★ 14-oct: el RELEVO DE 12 (4 equipos de 3, RELEVO_12.md) — el server arma la sala con DOCE_RELEVO */
    g_s12_relevo = (int)GetPrivateProfileIntA("sala12", "relevo", 1, ini);
    static const DWORD LLAMA_FF10[2] = { 0x4BC2BD, 0x4BC31F };
    /* la guarda: la entrada [3] de la vtable, los nombres de la ventana y las dos llamadas al FF10 */
    if (*(DWORD *)S12V(0x8796A0) != (DWORD)S12V(0x4BCB10) || lstrcmpA((const char *)S12V(0x879760), "Base_relay") != 0) {
        apuntar("  [sala12] ⛔ la ventana de crear sala no es la esperada: no se toca nada");
        return;
    }
    for (int i = 0; i < 2; i++) {
        BYTE *c = S12V(LLAMA_FF10[i]);
        if (c[0] != 0xE8 || (DWORD)(c + 5 + *(int *)(c + 1)) != (DWORD)S12V(0x5C6AF0)) {
            apuntar("  [sala12] ⛔ la llamada al FF10 (0x%06X) no es la esperada: no se toca nada", LLAMA_FF10[i]);
            return;
        }
    }
    {
        BYTE *c = S12V(0x4A15E0);
        if (c[0] != 0xE9 || (DWORD)(c + 5 + *(int *)(c + 1)) != (DWORD)S12V(0x4BC8B0)) {
            apuntar("  [sala12] ⛔ la apertura de la ventana (0x4A15E0) no es la esperada: no se toca nada");
            return;
        }
    }
    g_s12_orig = (DWORD)S12V(0x4BCB10);
    {
        int rel = (int)((DWORD)s12_abrir - ((DWORD)S12V(0x4A15E0) + 5));
        s12_escribir(0x4A15E0 + 1, &rel, 4);
    }
    DWORD p = (DWORD)s12_mensaje;
    s12_escribir(0x8796A0, &p, 4);
    for (int i = 0; i < 2; i++) {
        int rel = (int)((DWORD)s12_ff10 - ((DWORD)S12V(LLAMA_FF10[i]) + 5));
        s12_escribir(LLAMA_FF10[i] + 1, &rel, 4);
    }
    apuntar("  [sala12] listo: crear sala con JUGADORES (6 / 12) y EQUIPOS (2 / 4 / DÚO) — vtable 0x8796A0,"
            " FF10 con 0x80 / 0x40 / 0x20");
}
