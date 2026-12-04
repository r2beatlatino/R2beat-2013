/* refresh_sala.c — el icono del Refresh en la lista de salas (04-dic-2026)
 *
 *   El server (servidor/mejoras.py, salas.py) marca el nombre de las salas que juegan CON Refresh con «[R] » adelante
 *   (ajustes.REFRESH_MARCA_LISTA). Acá, al dibujar el nombre en la lista, se cambia esa marca por un icono (dos flechas
 *   en un círculo azul): sin la dll se sigue viendo «[R] », que también sirve.
 *
 *   DÓNDE: la fila de la lista la dibuja 0x4A2320 (R2BEAT_RESEARCH/evidence/functions/lista_salas/rango_4a0000.c). El
 *   nombre (fila + 2) va por 0x63B620, cdecl de 8 (fuente [0x93149c], x, y, color, 0, letra [fila+0x113], "%s", texto),
 *   desde 3 lugares: 0x4A2A81 (la lista de siempre), 0x4A280C y 0x4A2639 (las otras dos vistas de la misma función).
 *   Se desvían esos 3 `call` a rfs_nombre; si el texto no empieza con «[R] » se llama al original con lo mismo.
 *   CÓMO SE DIBUJA: una textura nuestra de 32×32 (refresh_icono_datos.h) con pb_quad_tam (pausa_barra.c).
 *   ⚠ CUÁNDO: 0x63B620 sólo ENCOLA el texto; el juego lo dibuja al vaciar la cola (0x639780), DESPUÉS de los fondos de
 *     las filas. Dibujado en el momento, el fondo de la fila tapaba el icono (probado el 04-dic: «no se nota»). Por eso
 *     el texto se encola con el color RFS_MARCA y el icono se dibuja cuando sale ese texto, en los ganchos del dibujo
 *     de verdad de estilos_texto.c (rfs_en_texto), que le devuelven su color negro. Sin esos ganchos, se dibuja en el
 *     momento (como antes) para no dejar la letra de un color raro.
 *
 *   ⛔ [refresh_sala] activo=0 lo apaga (se ve «[R] »). tam= el lado del icono en px (18), dy= cuánto se corre en y (-3).
 *   ⚠ Se incluye DESPUÉS de pausa_barra.c (usa pb_dispositivo y pb_quad_tam) y de estilos_texto.c / calculadora.c.
 */
#include "refresh_icono_datos.h"

#define RFS_MARCA 0xFEA5C01Fu         /* el color del texto con icono: fuera de los estilos de estilos_texto.c (n 31) */
#define RFS_COLOR 0xFF000000u         /* el color que tenía (el del nombre en la lista) */
#define RFS_SEP 4                      /* px entre el icono y el nombre */
#define RFSV(va) ((BYTE *)GetModuleHandleA(NULL) + ((DWORD)(va) - 0x400000))
typedef void (__cdecl *F_RFS_TXT)(DWORD fuente, int x, int y, DWORD color, int z, int letra, const void *fmt,
                                  const char *s);                                    /* 0x63B620, cdecl de 8 */

static void *g_rfs_tex = NULL, *g_rfs_dev = NULL;
static int   g_rfs_fallo = 0, g_rfs_pool = 1, g_rfs_tam = 18, g_rfs_dy = -3;

static int rfs_textura(void *dev)
{
    if (g_rfs_tex && dev == g_rfs_dev) return 1;
    if (g_rfs_fallo) return 0;
    void **vt = *(void ***)dev;
    g_rfs_tex = NULL;
    g_rfs_pool = g_dispositivo_es_ex ? 0 : 1;                /* el 9Ex no tiene MANAGED: DEFAULT + DYNAMIC */
    long hr = ((D_CREARTEX)vt[23])(dev, RFI_N, RFI_N, 1, g_rfs_pool ? 0 : 0x200, 21 /* A8R8G8B8 */, (DWORD)g_rfs_pool,
                                   &g_rfs_tex, NULL);
    if (hr != 0 || !g_rfs_tex) {
        apuntar("  [refresh_sala] ⛔ no pude crear la textura (hr=%08lX): queda «[R] »", (unsigned long)hr);
        g_rfs_fallo = 1;
        return 0;
    }
    void **tv = *(void ***)g_rfs_tex;
    CALC_BLOQUEO b;
    if (((T_BLOQUEAR)tv[19])(g_rfs_tex, 0, &b, NULL, g_rfs_pool ? 0 : 0x2000 /* DISCARD */) != 0) {
        ((C_SOLTAR)tv[2])(g_rfs_tex);
        g_rfs_tex = NULL;
        g_rfs_fallo = 1;
        apuntar("  [refresh_sala] ⛔ no pude llenar la textura: queda «[R] »");
        return 0;
    }
    for (int y = 0; y < RFI_N; y++) CopyMemory((BYTE *)b.pBits + y * b.Pitch, g_rfi_px + y * RFI_N, RFI_N * 4);
    ((T_SOLTAR)tv[20])(g_rfs_tex, 0);
    g_rfs_dev = dev;
    return 1;
}

static int rfs_icono(int x, int y)
{
    void *dev = pb_dispositivo();
    if (!dev || !rfs_textura(dev)) return 0;
    g_pb_quad_sw = RFI_N; g_pb_quad_sh = RFI_N; g_pb_quad_suave = 1;
    pb_quad_tam(dev, g_rfs_tex, x, y + g_rfs_dy, g_rfs_tam, g_rfs_tam, RFI_N, RFI_N);
    return 1;
}

/* el dibujo de verdad del texto (estilos_texto.c): si es un nombre con icono, el icono va a su izquierda */
static void rfs_en_texto(int x, int y, DWORD *col)
{
    if (*col != RFS_MARCA) return;
    *col = RFS_COLOR;
    rfs_icono(x - g_rfs_tam - RFS_SEP, y);
}

static void __cdecl rfs_nombre(DWORD fuente, int x, int y, DWORD color, int z, int letra, const void *fmt, const char *s)
{
    F_RFS_TXT real = (F_RFS_TXT)RFSV(0x63B620);
    if (s && s[0] == '[' && s[1] == 'R' && s[2] == ']' && s[3] == ' ') {
        if (g_est_ganchos == 5 && color == RFS_COLOR) {          /* el icono, cuando salga el texto */
            real(fuente, x + g_rfs_tam + RFS_SEP, y, RFS_MARCA, z, letra, fmt, s + 4);
            return;
        }
        if (rfs_icono(x, y)) {                                      /* sin esos ganchos: en el momento */
            real(fuente, x + g_rfs_tam + RFS_SEP, y, color, z, letra, fmt, s + 4);
            return;
        }
    }
    real(fuente, x, y, color, z, letra, fmt, s);
}

static int rfs_desviar(DWORD va, const char *que)
{
    BYTE esp[5] = { 0xE8 }, nue[5] = { 0xE8 };
    DWORD r1 = 0x63B620 - (va + 5);
    DWORD r2 = (DWORD)rfs_nombre - (DWORD)(RFSV(va) + 5);
    for (int i = 0; i < 4; i++) { esp[1 + i] = (BYTE)(r1 >> (8 * i)); nue[1 + i] = (BYTE)(r2 >> (8 * i)); }
    return escribir_bytes(va, esp, nue, 5, que);
}

static void refresh_sala_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("refresh_sala", "activo", 1, ini)) {
        apuntar("  [refresh_sala] APAGADO ([refresh_sala] activo=0): las salas con Refresh dicen «[R] »");
        return;
    }
    g_rfs_tam = GetPrivateProfileIntA("refresh_sala", "tam", 18, ini);
    if (g_rfs_tam < 8 || g_rfs_tam > 32) g_rfs_tam = 18;
    g_rfs_dy = GetPrivateProfileIntA("refresh_sala", "dy", -3, ini);
    if (g_rfs_dy < -16 || g_rfs_dy > 16) g_rfs_dy = -3;
    static const DWORD SITIOS[3] = { 0x4A2A81, 0x4A280C, 0x4A2639 };
    int ok = 1;
    for (int i = 0; i < 3; i++) ok &= rfs_desviar(SITIOS[i], "refresh_sala: nombre de la sala en la lista");
    if (ok) apuntar("  [refresh_sala] ★ las salas con Refresh llevan su icono en la lista (%d px, dy %d, %s)", g_rfs_tam, g_rfs_dy,
                    g_est_ganchos == 5 ? "con el texto" : "en el momento: sin los ganchos de estilos_texto");
}
