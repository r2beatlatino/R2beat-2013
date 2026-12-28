/* nombres_carrera.c — LOS NOMBRES CON CRAYÓN, VIVOS EN LA CARRERA (28-dic-2026) · CRAYONES_MAZINO.md
 *
 * Eñeños: «en sala todos los crayones o nombres salen correctos, pero en el slot de carreras en gameplay salen planos o sin efectos».
 *
 * La tarjeta del marcador (0x500FA0) y el nombre sobre la cabeza (0x5009D0) no escriben el nombre: pegan un renglón de una imagen que
 * 0x4F1B90 pinta UNA vez al cargar la carrera («idtex», cGame+0x1C; el nombre en el corte del corredor, el círculo en el de más abajo).
 * Por eso el efecto quedaba congelado, lo que asoma salía cortado y el resplandor se volvía un recuadro negro.
 *
 * Pero las dos funciones que lo pegan traen de fábrica OTRO camino: si esa imagen no tiene cortes, escriben el nombre y el círculo como
 * texto, en el mismo lugar y centrados igual (0x4EE041 y 0x4EE292). Ese texto pasa por estilos_texto.c como en la sala: vivo y entero.
 * ⇒ sólo para el corredor que lleva un ESTILO en el nombre, o un crayón en el círculo, se le muestra la imagen vacía mientras dura la
 *   llamada. Los demás, y los crayones de color liso del nombre, siguen exactamente igual que antes.
 * [nombres_carrera] activo=0 en d3d9_proxy.ini lo apaga. */

typedef void (__attribute__((thiscall)) *F_NC_A)(void *g, DWORD i, int x, int y, float z, DWORD c);              /* 0x4EDF20, ret 0x14 */
typedef void (__attribute__((thiscall)) *F_NC_B)(void *g, DWORD i, int x, int y, float z, DWORD c, DWORD d);     /* 0x4EE1A0, ret 0x18 */
typedef int (__attribute__((thiscall)) *F_NC_COLOR)(void *padron, DWORD i);                                       /* 0x4ECC40 */
typedef const char *(__attribute__((thiscall)) *F_NC_TEXTO)(void *padron, DWORD i);                               /* 0x44F100 */
static int g_nc_vistos = 0;

/* ¿el corredor `i` lleva un estilo de letra en el nombre, o un crayón en el círculo? */
static int nc_con_estilo(DWORD i)
{
    void *padron = *(void **)ESTV(0x931660);
    if (!padron) return 0;
    int c = ((F_NC_COLOR)ESTV(0x4ECC40))(padron, i) & 0xFF;
    if (c >= 1 && c <= CRA_COLORES && EST_ES(g_cra_tabla[c - 1])) return 1;
    const char *t = ((F_NC_TEXTO)ESTV(0x44F100))(padron, i);
    if (!t || t[0] != CC_MARCA || t[1] < 'A' || t[1] >= 'A' + CC_TOTAL) return 0;
    /* ★ el círculo de color LISO también: sobre la cabeza el juego multiplica su imagen por el color del equipo (turquesa × rojo = negro) */
    return g_cc_colores[t[1] - 'A'] != 0xFFFFFFFF;
}

/* la imagen «sin cortes» mientras dura la llamada: el fin de su lista = el principio */
#define NC_VIVO(g, llamada)                                                                                       \
    do {                                                                                                          \
        DWORD *fin = (DWORD *)((BYTE *)(g) + 0x38), era = *fin;                                                   \
        int vivo = nc_con_estilo(i);                                                                              \
        g_el_carrera = GetTickCount() | 1;                                                                        \
        if (vivo) *fin = *(DWORD *)((BYTE *)(g) + 0x34);                                                          \
        llamada;                                                                                                  \
        if (vivo) *fin = era;                                                                                     \
        if (vivo && !g_nc_vistos++) apuntar("  [nombres_carrera] ★ corredor %u con estilo: nombre vivo", i);      \
    } while (0)

static void __fastcall nc_nombre(void *g, void *nada, DWORD i, int x, int y, float z, DWORD c)
{
    (void)nada;
    NC_VIVO(g, ((F_NC_A)ESTV(0x4EDF20))(g, i, x, y, z, c));
}

static void __fastcall nc_nombre_color(void *g, void *nada, DWORD i, int x, int y, float z, DWORD c, DWORD d)
{
    (void)nada;
    /* ⚠ como texto, ésta mide un nombre de más de 88 px con la letra chica y lo escribe con la grande (sale corrido); la otra lo hace bien
     *   y toma el color del crayón ella misma ⇒ el nombre vivo va siempre por la otra */
    if (nc_con_estilo(i)) { nc_nombre(g, NULL, i, x, y, z, d); return; }
    ((F_NC_B)ESTV(0x4EE1A0))(g, i, x, y, z, c, d);
}

static void nombres_carrera_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!g_est_base || g_el_estado < 0 || !g_est_ganchos || !GetPrivateProfileIntA("nombres_carrera", "activo", 1, ini)) {
        apuntar("  [nombres_carrera] apagado: en la carrera los nombres salen de la imagen de siempre");
        return;
    }
    static const DWORD va[5] = { 0x500AA6, 0x501045, 0x5010C8, 0x500A50, 0x50109F };
    static const DWORD dst[5] = { 0x4EDF20, 0x4EDF20, 0x4EDF20, 0x4EE1A0, 0x4EE1A0 };
    if (!bru_mirar(va, dst, 5, "nombres_carrera")) return;
    int ok = 0;
    for (int k = 0; k < 5; k++) ok += bru_desviar(va[k], dst[k], k < 3 ? (void *)nc_nombre : (void *)nc_nombre_color, "nombres_carrera: el nombre del corredor");
    apuntar("  [nombres_carrera] ★ los nombres con estilo, vivos en la carrera (%d de 5)", ok);
}
