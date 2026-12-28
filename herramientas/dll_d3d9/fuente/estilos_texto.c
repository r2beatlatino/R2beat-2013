/* estilos_texto.c — LOS ESTILOS DE LETRA de los crayones (23-oct-2026) · CRAYONES_MAZINO.md §5
 *
 * anonimo03: «los estéticos — ignorá los adornos, enfocate en la fuente: color, estilo, grosor; el de arcoíris debe hacer
 * animación fluida, como nuestro ícono de sol arcoíris»; «para círculo y para apodo».
 *
 * Un estilo viaja como un COLOR MARCA — alfa 0xFE, firma A5C0, el número de estilo en el byte bajo — por los mismos
 * caminos que un color: la tabla del apodo (crayones.c, colores 13..21) y la letra de la marca del círculo
 * (circulo_color.c, letras 7..15). El color llega intacto hasta el DIBUJO de verdad del texto, que pasa al vaciar la
 * cola de pedidos (0x639780): según las banderas del pedido va a
 *     0x6364B0  con borde   thiscall(fuentes, x, y, texto, color, borde, b80, recorte, b48)   ret 0x20 · desde 0x639BD4
 *     0x6355D0  sin borde   thiscall(fuentes, x, y, texto, color, b80, recorte, b48)          ret 0x1C · desde 0x639B8E
 *     0x635A30  con borde, con UNA de tres fuentes (los pedidos 0x20/0x100/0x400)
 *               thiscall(fuentes, fuente, x, y, texto, color, borde, recorte)                  ret 0x1C · desde 0x635DF2/E22/E52
 * Esas 5 llamadas pasan por acá: si el color es una marca de estilo, el texto se dibuja varias veces —un CONTORNO
 * GRUESO del color del brillo (8 copias corridas 1 px y 4 a 2 px, más tenues) y encima la letra con su borde— y los
 * animados calculan su color según la hora (por cuadro: fluido). Cualquier otro color pasa derecho.
 * ⚠ El borde del juego es de 1 px: el «grosor» y el brillo son esas copias. Sin la dll, la marca se vería de un
 *   verde agua (A5C0xx) — por eso los estilos van con la dll.   [estilos_texto] activo=0 lo apaga. */

#define EST_MARCA(n) (0xFEA5C000u | (DWORD)(n))
#define EST_ES(c) (((c) & 0xFFFFFFE0u) == 0xFEA5C000u)
#define EST_N 28                 /* len(crayon_crear.ESTILOS) */

#include "letras_fenix.c"        /* ★ 17-dic: la letra de fuego (anim 7) */
#include "letras_electricas.c"   /* ★ 28-dic: la letra eléctrica (anim 8) */
#include "letras_rapidas.c"      /* ★ 28-dic: las mismas letras, pintadas rápido */

/* ★ 24-oct (anonimo03: «los colores, 1 a 1 con los slot ID Mazino y los últimos que añadimos; la única excepción el
 *   arcoíris»): 0..8 = un color por slot (los 6 de la Bruma / Slot Mazino y azul, verde, magenta de la Flama) — el
 *   BRILLO es el color del slot, la letra ese color aclarado —, 9 y 10 los arcoíris. ⚠ El orden es el de crayon_crear.
 * (letra, brillo, borde, animación: 0 quieto · 1 arcoíris neón · 3 arcoíris) — la tabla de las copias corridas (109) */
static const struct { DWORD letra, brillo, borde; int anim; } g_est[EST_N] = {
    { 0xFFFFECB6, 0xFFFFD45C, 0xFF3F3517, 0 },   /* 0 Neón Dorado   */
    { 0xFFFDA5D8, 0xFFFB37A9, 0xFF3E0D2A, 0 },   /* 1 Neón Rosa     */
    { 0xFF8CFFEC, 0xFF00FFD5, 0xFF003F35, 0 },   /* 2 Neón Turquesa */
    { 0xFFFFFFFF, 0xFFFFFFFF, 0xFF3F3F3F, 0 },   /* 3 Neón Blanco   */
    { 0xFFD2A0F1, 0xFF9B2CE0, 0xFF260B38, 0 },   /* 4 Neón Violeta  */
    { 0xFFFF9D9D, 0xFFFF2626, 0xFF3F0909, 0 },   /* 5 Neón Rojo     */
    { 0xFF9ED0FF, 0xFF2896FF, 0xFF0A253F, 0 },   /* 6 Neón Azul     */
    { 0xFFA7FFB0, 0xFF3CFF50, 0xFF0F3F14, 0 },   /* 7 Neón Verde    */
    { 0xFFF6B0FF, 0xFFEB50FF, 0xFF3A143F, 0 },   /* 8 Neón Magenta  */
    { 0xFFFFFFFF, 0xFFFF30C0, 0xFF40002A, 1 },   /* 9 Arcoíris Neón */
    { 0xFFFF5050, 0x00000000, 0xFF000000, 3 },   /* 10 Arcoíris (sin brillo: la letra cambia de color) */
    /* ★ R2 Banner Studio: anim 4 = degradé de g_est_pal que recorre la palabra; 5 = el brillo late (pal[0] -> brillo) */
    { 0xFFE6D6FF, 0xFF9B2CE0, 0xFF1A0B38, 4 },   /* 11 Galaxia */
    { 0xFFFFE8B0, 0xFFFF6A00, 0xFF3F1205, 4 },   /* 12 Fuego */
    { 0xFFF0FCFF, 0xFF5FD8FF, 0xFF0A2A3F, 4 },   /* 13 Hielo */
    { 0xFFFFF1B8, 0xFFFFC21A, 0xFF3F2C05, 5 },   /* 14 Oro Brillante */
    /* ★ R2 Wardrobe Studio: crayones propios */
    { 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFF2A2A, 6 },   /* 15 Crayón Ola Roja */
    { 0xFFFFFFFF, 0xFFFF2828, 0xFF3F0A0A, 6 },   /* 16 Crayón Zafira Rojo/Blanco (letra Forum, OFL) */
    { 0xFFEAF8FF, 0xFF1E9BFF, 0xFF07263F, 6 },   /* 17 Crayón Tecno Azul (letra R2 Tecno Black = Orbitron Black, OFL) */
    /* ★ 17-dic, el pedido «Fénix»: anim 7 = letras_fenix.c (acá van sólo los colores de repuesto, si la letra propia falla) */
    { 0xFFCDBBFF, 0xFF501EBE, 0xFF1A0648, 7 },   /* 18 Fénix, el nombre: morado azulado */
    { 0xFFFF6E6E, 0xFF96081A, 0xFF600410, 7 },   /* 19 Fénix, el círculo: rojo */
    /* ★ 28-dic, el pedido de los dos videos: anim 8 = letras_electricas.c (acá, los colores de repuesto) */
    { 0xFF9ED6FF, 0xFF1E78FF, 0xFF040C3E, 8 },   /* 20 Eléctrico Cursivo Azul, el nombre (letra Playball, OFL) */
    { 0xFFFF9CCE, 0xFFFF2C9C, 0xFF3E042C, 8 },   /* 21 Eléctrico Cursivo Rosa, el nombre */
    { 0xFF9ED6FF, 0xFF1E78FF, 0xFF040C3E, 8 },   /* 22 Eléctrico Medieval Azul, el nombre (letra MedievalSharp, OFL) */
    { 0xFFFF9CCE, 0xFFFF2C9C, 0xFF3E042C, 8 },   /* 23 Eléctrico Medieval Rosa, el nombre */
    { 0xFFFFFFFF, 0xFF1E78FF, 0xFF040C3E, 8 },   /* 24..27 los mismos cuatro, para el círculo */
    { 0xFFFFFFFF, 0xFFFF2C9C, 0xFF3E042C, 8 },
    { 0xFFFFFFFF, 0xFF1E78FF, 0xFF040C3E, 8 },
    { 0xFFFFFFFF, 0xFFFF2C9C, 0xFF3E042C, 8 },
};
static const DWORD g_est_pal[EST_N][3] = {
    [11] = { 0xFF9B2CE0, 0xFF2D5BFF, 0xFFD7A6FF },
    [12] = { 0xFFFF2A1A, 0xFFFF8A00, 0xFFFFE14D },
    [13] = { 0xFF5FD8FF, 0xFFFFFFFF, 0xFF8FB8FF },
    [14] = { 0xFF8A5A00, 0xFFFFC21A, 0xFFFFC21A },
    [15] = { 0xFFFF1A1A, 0xFFFFFFFF, 0xFFFFFFFF },
    [16] = { 0xFFFF8989, 0xFFFF2828, 0xFFFF2828 },
    [17] = { 0xFF83C8FF, 0xFF1E9BFF, 0xFF1E9BFF },
};

static DWORD est_paleta(int n, float t)
{
    t -= (float)(int)t;
    if (t < 0) t += 1;
    float p = t * 3.0f;
    int i = (int)p;
    if (i > 2) i = 2;
    DWORD a = g_est_pal[n][i], b = g_est_pal[n][(i + 1) % 3];
    float f = p - (float)i, out[3];
    for (int k = 0; k < 3; k++) {
        float x = (float)((a >> (16 - 8 * k)) & 0xFF), y = (float)((b >> (16 - 8 * k)) & 0xFF);
        out[k] = x + (y - x) * f;
    }
    return 0xFF000000u | ((DWORD)(out[0] + 0.5f) << 16) | ((DWORD)(out[1] + 0.5f) << 8) | (DWORD)(out[2] + 0.5f);
}

static float est_latido(float fase) { float v = 2.0f * fase; return v <= 1.0f ? v : 2.0f - v; }

/* ★ R2 Banner Studio: la LETRA de cada estilo (cara vacía = la del .ini; tam 0 = el del .ini) */
static const struct { const char *cara; int peso, tam; } g_est_letra[EST_N] = {
    [0] = { "", 0, 0 },
    /* ★ 29-nov · letras LIBRES (SIL OFL), dentro de la dll (fuentes_propias.h): las de la entrega (Safira March «personal
     *   use only» y Ethnocentric, sin permiso para juegos) se cambiaron por éstas, elegidas por Eñeños. */
    [16] = { "Forum", 400, 112 },
    [17] = { "R2 Tecno Black", 400, 75 },
    /* las más parecidas a las de la imagen entre las que trae Windows (medido: fenix/letras) */
    [18] = { "Segoe UI", 700, 124 },
    [19] = { "Franklin Gothic Medium", 400, 106 },
    [20] = { "Playball", 400, 136 }, [21] = { "Playball", 400, 136 }, [24] = { "Playball", 400, 136 }, [25] = { "Playball", 400, 136 },
    [22] = { "MedievalSharp", 400, 134 }, [23] = { "MedievalSharp", 400, 134 }, [26] = { "MedievalSharp", 400, 134 }, [27] = { "MedievalSharp", 400, 134 },
};
#include "fuentes_propias.h"
static const unsigned char g_est_lf[EST_N] = { [18] = 1, [19] = 2, };       /* anim 7: qué renglón de g_lf, + 1 */
static const unsigned char g_est_le[EST_N] = { [20] = 1, [21] = 3, [22] = 1, [23] = 3, [24] = 2, [25] = 4, [26] = 2, [27] = 4, };   /* anim 8: de g_le, + 1 */
/* anim 8: cuánto se engrosa la letra y el aire entre letras, en milésimas de su tamaño (en los videos van engrosadas) */
static const struct { short gordo, aire; } g_est_le_forma[EST_N] = {
    [20] = { 26, 24 }, [21] = { 26, 24 }, [24] = { 26, 24 }, [25] = { 26, 24 },
    [22] = { 27, 28 }, [23] = { 27, 28 }, [26] = { 27, 28 }, [27] = { 27, 28 },
};
static const unsigned char g_est_intenso[EST_N] = { [15] = 1, };   /* ★ Wardrobe: halo intenso */
static const struct { DWORD letra2, borde2; int ms; float ola; int respira, golpe; } g_est_alt[EST_N] = {
    [15] = { 0xFF141414, 0, 4500, 0.350f, 1, 0 },   /* 15 Crayón Ola Roja */
};   /* ★ Wardrobe: letra que alterna */
#define EST_ARCO_NEON 9
#define EST_ARCO 10
#define EST_MS_ARCOIRIS 3000     /* una vuelta de colores (como el sol arcoíris) */

static BYTE *g_est_base = NULL;
#define ESTV(x) (g_est_base + ((DWORD)(x) - 0x400000))
static LARGE_INTEGER g_est_hz;

static long long est_ms(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return g_est_hz.QuadPart ? t.QuadPart * 1000 / g_est_hz.QuadPart : (long long)GetTickCount();
}

static DWORD est_hsv(float h, float s, float v)          /* h en [0, 6) */
{
    int i = (int)h % 6;
    float f = h - (int)h, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    float r, g, b;
    switch (i) {
        case 0: r = v; g = t; b = p; break;
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        default: r = v; g = p; b = q; break;
    }
    return 0xFF000000u | ((DWORD)(r * 255) << 16) | ((DWORD)(g * 255) << 8) | (DWORD)(b * 255);
}

static DWORD est_mezcla(DWORD a, DWORD b, float t)
{
    DWORD out = 0;
    for (int k = 0; k < 32; k += 8) {
        float x = (float)((a >> k) & 0xFF) * (1 - t) + (float)((b >> k) & 0xFF) * t;
        out |= ((DWORD)(x + 0.5f) & 0xFF) << k;
    }
    return out;
}

/* los colores de este cuadro para el estilo n */
static void est_colores(int n, DWORD *letra, DWORD *brillo, DWORD *borde)
{
    *letra = g_est[n].letra;
    *brillo = g_est[n].brillo;
    *borde = g_est[n].borde;
    long long ms = est_ms();
    float h = (float)(ms % EST_MS_ARCOIRIS) * 6.0f / EST_MS_ARCOIRIS;
    if (g_est[n].anim == 1) {                                  /* arcoíris neón: el brillo da la vuelta */
        *brillo = est_hsv(h, 1.0f, 1.0f);
        *letra = est_mezcla(0xFFFFFFFF, *brillo, 0.22f);
        *borde = est_mezcla(0xFF000000, *brillo, 0.35f);
    } else if (g_est[n].anim == 3) {                           /* arcoíris: la letra da la vuelta */
        *letra = est_hsv(h, 0.85f, 1.0f);
    } else if (g_est[n].anim == 4) {                           /* R2 Banner Studio: degradé de 3 colores */
        *brillo = est_paleta(n, h / 6.0f);
        *letra = est_mezcla(0xFFFFFFFF, *brillo, 0.25f);
    } else if (g_est[n].anim == 5 || g_est[n].anim == 6) {                           /* R2 Banner Studio: latido */
        *brillo = est_mezcla(g_est_pal[n][0], g_est[n].brillo, est_latido(h / 6.0f));
    }
}

typedef void (__attribute__((thiscall)) *F_EST_BORDE)(void *, int, int, const char *, DWORD, DWORD, int, void *, int);
typedef void (__attribute__((thiscall)) *F_EST_SIN)(void *, int, int, const char *, DWORD, int, void *, int);
typedef void (__attribute__((thiscall)) *F_EST_FUENTE)(void *, void *, int, int, const char *, DWORD, DWORD, void *);

static const signed char g_est_aro1[8][2] = { {-1,0},{1,0},{0,-1},{0,1},{-1,-1},{1,-1},{-1,1},{1,1} };
static const signed char g_est_aro2[4][2] = { {-2,0},{2,0},{0,-2},{0,2} };

/* el contorno grueso (si el estilo tiene brillo) y la letra, con un dibujo con borde `d(x, y, color, borde)` */
#define EST_PINTAR(d)                                                                                            \
    do {                                                                                                         \
        DWORD le, br, bo;                                                                                        \
        est_colores(n, &le, &br, &bo);                                                                           \
        if (br >> 24) {                                                                                          \
            DWORD tenue = (br & 0x00FFFFFF) | 0x70000000;                                                        \
            for (int k = 0; k < 4; k++) d(x + g_est_aro2[k][0], y + g_est_aro2[k][1], tenue, tenue);             \
            for (int k = 0; k < 8; k++) d(x + g_est_aro1[k][0], y + g_est_aro1[k][1], br, br);                   \
        }                                                                                                        \
        d(x, y, le, bo);                                                                                         \
    } while (0)

/* ═══ 2 · ★ LA LETRA PROPIA (24-oct) · CRAYONES_MAZINO.md §6 ═══════════════════════════════════════════════════════
 *
 * anonimo03 vio (109): «no se parece la fuente a la del ejemplo, y el arcoíris parece un foco que cambia de color: los
 * colores deben recorrer la palabra … te pedí un 1 a 1». Así que con una marca de estilo la dll ya NO llama al dibujo
 * del juego: arma ELLA la imagen del nombre (lo mismo que `herramientas/estilos_letra_vista.py`) y la dibuja.
 *
 *   · la letra: GDI, la fuente de [estilos_texto] fuentes (la 1.ª; Ctrl+F8 pasa a la siguiente EN VIVO, para
 *     comparar), ×EL_SS, con las puntas redondeadas (suavizar y recortar), achicada a su tamaño;
 *   · las capas (relleno, brillo ancho y suave, filo claro pegado a la letra) se guardan por píxel, y el color se
 *     compone con la hora: los quietos UNA vez, los animados (arcoíris neón, fuego, arcoíris) en cada cuadro — el
 *     arcoíris con el tono según la x: el degradé RECORRE la palabra;
 *   · todo va a UNA textura nuestra de EL_LADO² con un caché por (texto, estilo, fuente, tamaño) y se dibuja con un
 *     DrawPrimitiveUP, guardando y devolviendo cada estado que toca;
 *   · el lugar: el juego escribe con un ID3DXFont arriba a la izquierda de (x, y) (`DrawTextA`, DT_NOCLIP); se mide el
 *     texto del juego con esa misma fuente (DT_CALCRECT) y el nuestro va CENTRADO sobre ese recuadro. El tamaño de la
 *     letra sale de la fuente del juego (GetDesc) × [estilos_texto] tamano (%);
 *   · el recorte del juego (las listas) es un viewport: acá, un scissor con el mismo rectángulo.
 *   Si algo falla (sin dispositivo, sin textura), vuelve SOLO a las copias corridas de (109).
 *   [estilos_texto] letra=0 la apaga (y quedan las copias de (109)). */
#define EL_SS 4                  /* la letra se arma ×4 y se achica: puntas redondeadas y bordes suaves   */
#define EL_PAD 4                 /* margen alrededor (px finales): ahí entra el brillo                     */
#define EL_LADO 512              /* la textura del caché                                                    */
#define EL_MAX 160               /* entradas del caché                                                      */
#define EL_FUENTES 10
#define EL_ANCHO_MAS 8           /* la letra de fuego: hasta cuántos px más ancha que la del juego         */

typedef struct {
    DWORD clave;
    int n, w, h;                 /* estilo y tamaño final (con el margen)                                  */
    int ax, ay;                  /* dónde está en la textura                                                */
    int tw, th;                  /* lo que ocupa el TEXTO (sin margen), para centrar                        */
    int dx;                      /* ★ Wardrobe: cuánto correr para centrar por la tinta (estilos nuevos)    */
    BYTE *capas;                 /* w×h×4: relleno, halo, 2.ª capa, 3.ª capa (según el brillo; 0..255)      */
    long long compuesto;         /* el ms del último compuesto (los animados se recomponen si cambió)      */
    int px, py;                  /* el margen a la izquierda y arriba (la letra de fuego lleva más)        */
    LF_FORMA *lf;                /* ★ la letra de fuego: de dónde nacen las llamas                         */
    int quieto;                  /* ★ 28-dic: para una imagen fija (la carrera): sin rayos ni resplandor    */
    LR_HORNO horno;              /* ★ 28-dic: lo que no cambia de un cuadro a otro (letras_rapidas.c)       */
    int c0, c1;                  /* las columnas del destello de la última vez (−1 = pintar todo)           */
    unsigned visto;              /* la última tanda en que se dibujó                                        */
} EL_ENT;

static EL_ENT g_elc[EL_MAX];
static int g_elc_n = 0, g_el_cx = 0, g_el_cy = 0, g_el_fila = 0;     /* el estante del empaquetado */
static DWORD g_el_px[EL_LADO * EL_LADO];                              /* la textura, en memoria        */
static RECT g_el_sucio = { EL_LADO, EL_LADO, 0, 0 };
static void *g_el_tex = NULL, *g_el_dev = NULL;
static int g_el_pool = 1;
static int g_el_estado = 0;      /* 0 sin probar · 1 listo · -1 apagado / falló (copias de (109))        */
static char g_el_fuente[EL_FUENTES][64];
static int g_el_peso[EL_FUENTES], g_el_nf = 0, g_el_cual = 0, g_el_tamano = 100, g_el_tecla = 0;
static int g_el_cara_vista = -1;                                  /* de qué fuente ya se anotó la cara real */

/* ★ 24-oct, EL BRILLO (anonimo03, después de ver 6 en el juego, CRAYONES_MAZINO.md §8): «me gusta mucho el D caramelo,
 *   lo quisiera con el efecto que recorre la palabra de "tubo con destello"» ⇒ el CARAMELO —halo del color, borde
 *   oscuro del color, la letra en degradé (clara arriba, el color abajo) y un reflejo blanco arriba— y encima un
 *   DESTELLO: una franja de luz inclinada que cruza la palabra (EL_MS_DESTELLO). El arcoíris liso queda como estaba. */
#define EL_MS_DESTELLO 3000

static void el_colores_fijos(int n, float *le, float *br)
{
    for (int k = 0; k < 3; k++) {
        le[k] = (float)((g_est[n].letra >> (16 - 8 * k)) & 0xFF);
        br[k] = (float)((g_est[n].brillo >> (16 - 8 * k)) & 0xFF);
    }
}

/* ★ 28-dic: TODOS los que están a la vista se pintan juntos, en una TANDA (el_tanda), y la textura se sube una vez: cada cuadro en la sala
 *   y ~30 por segundo en la CARRERA (nombres_carrera.c anota la hora), donde hay hasta 24 textos vivos y mandan los cuadros por segundo. */
static DWORD g_el_carrera = 0;
/* (con signo: la marca se anota `| 1`, y por un milisegundo puede quedar en el futuro; sin signo daba «no» y el nombre se armaba dos veces) */
static int el_en_carrera(void) { return g_el_carrera && (int)(GetTickCount() - g_el_carrera) < 1000; }
static int el_toca(const EL_ENT *e, long long ms)
{
    if (e->quieto) return 0;
    return ms - e->compuesto >= (e->lf ? LF_CADA : 1) || ms < e->compuesto;
}

/* un desenfoque de caja de radio 1 (3×3), `veces` pasadas, sobre bytes */
static void el_caja(BYTE *a, BYTE *tmp, int W, int H, int veces)
{
    for (int v = 0; v < veces; v++) {
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int s = a[y * W + x] * 2, c = 2;
                if (x > 0) { s += a[y * W + x - 1]; c++; }
                if (x < W - 1) { s += a[y * W + x + 1]; c++; }
                tmp[y * W + x] = (BYTE)((s + c / 2) / c);
            }
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int s = tmp[y * W + x] * 2, c = 2;
                if (y > 0) { s += tmp[(y - 1) * W + x]; c++; }
                if (y < H - 1) { s += tmp[(y + 1) * W + x]; c++; }
                a[y * W + x] = (BYTE)((s + c / 2) / c);
            }
    }
}

/* engordar (dil=1) o afinar (dil=0) con un disco de radio r (en px de ×EL_SS) */
static void el_morf(const BYTE *a, BYTE *o, int W, int H, int r, int dil)
{
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int v = dil ? 0 : 255;
            for (int dy = -r; dy <= r; dy++)
                for (int dx = -r; dx <= r; dx++) {
                    if (dx * dx + dy * dy > r * r + r) continue;
                    int yy = y + dy, xx = x + dx;
                    int q = (yy >= 0 && yy < H && xx >= 0 && xx < W) ? a[yy * W + xx] : 0;
                    if (dil ? q > v : q < v) v = q;
                }
            o[y * W + x] = (BYTE)v;
        }
}

/* de ×EL_SS al tamaño final (promedio) */
static void el_achicar(const BYTE *a, BYTE *o, int W, int w, int h)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int sm = 0;
            for (int j = 0; j < EL_SS; j++)
                for (int i = 0; i < EL_SS; i++) sm += a[(y * EL_SS + j) * W + x * EL_SS + i];
            o[y * w + x] = (BYTE)(sm / (EL_SS * EL_SS));
        }
}

/* un halo: la letra desenfocada (`pasadas` cajas: σ ≈ √(2·pasadas/3) px), × mult, con tope */
static void el_halo(BYTE *o, const BYTE *rel, BYTE *tmp, int w, int h, int pasadas, float mult, float tope)
{
    CopyMemory(o, rel, (SIZE_T)w * h);
    el_caja(o, tmp, w, h, pasadas);
    for (int i = 0; i < w * h; i++) {
        float v = o[i] * mult;
        if (v > tope * 255) v = tope * 255;
        o[i] = (BYTE)v;
    }
}

/* arma las capas del texto: 1 si salió */
static int el_armar(EL_ENT *e, const char *s, int alto, int ancho)
{
    WCHAR ws[256], cara[64];
    int nw = id_a_ancho(s, ws, 256);                    /* (126) UTF-8 o 1252, como el juego (antes 949 y la de Windows) */
    if (nw <= 1) return 0;
    nw--;
    const char *nom = (g_est_letra[e->n].cara && g_est_letra[e->n].cara[0]) ? g_est_letra[e->n].cara
                                                                             : g_el_fuente[g_el_cual];
    int peso = (g_est_letra[e->n].cara && g_est_letra[e->n].cara[0]) ? g_est_letra[e->n].peso : g_el_peso[g_el_cual];
    int tam = g_est_letra[e->n].tam ? g_est_letra[e->n].tam : g_el_tamano;
    MultiByteToWideChar(CP_ACP, 0, nom, -1, cara, 64);
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc) return 0;
    int lf = alto * tam / 100, elec = g_est_le[e->n], fuego = g_est_lf[e->n] ? g_est_lf[e->n] : elec, apretar = el_en_carrera();
    if (fuego || apretar) {                                 /* más grande que la del juego, pero sin pisar a los de al lado */
        /* la eléctrica, 1 px por lado: no pisa el ícono; en una imagen fija tiene que entrar ENTERA, con su tubo (o sale cortada) */
        /* en la carrera, cualquier estilo al ancho del nombre del juego: la tarjeta es angosta */
        int piso = e->quieto || apretar ? alto * 3 / 4 : alto, sobra = e->quieto ? -4 : elec || apretar ? 2 : EL_ANCHO_MAS;
        for (lf = (alto * tam + 50) / 100; lf > piso; lf--) {
            HFONT q = CreateFontW(-lf * EL_SS, 0, 0, 0, peso, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS,
                                  CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, cara);
            HGDIOBJ v = SelectObject(dc, q);
            SIZE z = { 0, 0 };
            if (elec) SetTextCharacterExtra(dc, (lf * EL_SS * g_est_le_forma[e->n].aire + 500) / 1000);
            GetTextExtentPoint32W(dc, ws, nw, &z);
            SelectObject(dc, v);
            DeleteObject(q);
            if (z.cx <= (ancho + sobra) * EL_SS) break;
        }
    }
    HFONT f = CreateFontW(-lf * EL_SS, 0, 0, 0, peso, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS,
                          CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, cara);
    HGDIOBJ viejo = SelectObject(dc, f);
    if (elec) SetTextCharacterExtra(dc, (lf * EL_SS * g_est_le_forma[e->n].aire + 500) / 1000);
    if (g_el_cara_vista != g_el_cual) {                       /* ⚠ si no la tiene, Windows pone OTRA sin avisar */
        WCHAR real[64];
        char real8[64];
        g_el_cara_vista = g_el_cual;
        GetTextFaceW(dc, 64, real);
        WideCharToMultiByte(CP_ACP, 0, real, -1, real8, 64, NULL, NULL);
        apuntar("  [estilos_texto] letra %d/%d «%s» → Windows usa «%s»%s", g_el_cual + 1, g_el_nf,
                nom, real8, lstrcmpiA(real8, nom) ? "  ⛔ NO ES LA PEDIDA" : "");
    }
    SIZE t = { 0, 0 };
    GetTextExtentPoint32W(dc, ws, nw, &t);
    e->px = fuego ? LF_PAD : EL_PAD;
    e->py = EL_PAD;                                          /* (la de fuego también: el renglón ya trae su aire arriba) */
    int pad = e->px * EL_SS, pady = e->py * EL_SS;
    int W = ((t.cx + 2 * pad + EL_SS - 1) / EL_SS) * EL_SS, H = ((t.cy + 2 * pady + EL_SS - 1) / EL_SS) * EL_SS;
    int w = W / EL_SS, h = H / EL_SS;
    if (t.cx <= 0 || w > EL_LADO || h > EL_LADO / 4) { SelectObject(dc, viejo); DeleteObject(f); DeleteDC(dc); return 0; }
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = W;
    bi.bmiHeader.biHeight = -H;                                /* de arriba hacia abajo */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    BYTE *m = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)W * H * 3);
    BYTE *capas = (BYTE *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)w * h * 5);
    if (!bm || !bits || !m || !capas) {
        if (bm) DeleteObject(bm);
        if (m) HeapFree(GetProcessHeap(), 0, m);
        if (capas) HeapFree(GetProcessHeap(), 0, capas);
        SelectObject(dc, viejo); DeleteObject(f); DeleteDC(dc);
        return 0;
    }
    HGDIOBJ vbm = SelectObject(dc, bm);
    ZeroMemory(bits, (SIZE_T)W * H * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    TextOutW(dc, pad, pady, ws, nw);
    GdiFlush();
    BYTE *tmp = m + W * H, *filo = m + 2 * W * H;
    for (int i = 0; i < W * H; i++) m[i] = ((BYTE *)bits)[i * 4 + 1];
    SelectObject(dc, vbm); DeleteObject(bm);
    SelectObject(dc, viejo); DeleteObject(f); DeleteDC(dc);

    if (fuego) {                                             /* ★ la letra de fuego arma sus propias capas */
        float *d1 = (float *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)W * H * 4), *d2 = (float *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)W * H * 4);
        e->lf = (LF_FORMA *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(LF_FORMA));
        int bien = d1 && d2 && e->lf;
        if (bien && elec) le_armar(e->lf, m, capas, d1, w, h, (float)(lf * g_est_le_forma[e->n].gordo) / 1000.0f, e->clave);
        else if (bien) lf_armar(e->lf, m, capas, d1, d2, w, h, fuego - 1, e->clave);
        if (d1) HeapFree(GetProcessHeap(), 0, d1);
        if (d2) HeapFree(GetProcessHeap(), 0, d2);
        HeapFree(GetProcessHeap(), 0, m);
        if (!bien) {
            if (e->lf) HeapFree(GetProcessHeap(), 0, e->lf);
            e->lf = NULL;
            HeapFree(GetProcessHeap(), 0, capas);
            return 0;
        }
        e->w = w; e->h = h;
        e->tw = t.cx / EL_SS; e->th = t.cy / EL_SS;
        e->dx = 0;
        e->capas = capas;
        return 1;
    }

    /* las puntas redondeadas: suavizar (≈ σ 0,32 px finales) y recortar lo que pasa el umbral, con borde suave */
    el_caja(m, tmp, W, H, 1);
    for (int i = 0; i < W * H; i++) {
        int v = (m[i] - 115) * 4;
        m[i] = (BYTE)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
    /* las capas del caramelo: c1 el halo (σ 2), c2 el borde (la letra engordada 0,8 px − la letra), c3 el núcleo
     *   (la letra afinada 0,4 px: ahí va el reflejo, sin tocar el borde) */
    BYTE *rel = capas, *c1 = capas + w * h, *c2 = capas + 2 * w * h, *c3 = capas + 3 * w * h, *tmp2 = capas + 4 * w * h;
    el_achicar(m, rel, W, w, h);
    el_morf(m, filo, W, H, (EL_SS * 8 + 5) / 10, 1);
    for (int k = 0; k < W * H; k++) filo[k] = (BYTE)(filo[k] - m[k]);
    el_achicar(filo, c2, W, w, h);
    el_morf(m, filo, W, H, (EL_SS * 4 + 5) / 10, 0);
    el_achicar(filo, c3, W, w, h);
    if (g_est_intenso[e->n]) el_halo(c1, rel, tmp2, w, h, 12, 2.4f, 0.95f);   /* ★ Wardrobe: halo intenso */
    else el_halo(c1, rel, tmp2, w, h, 6, 1.3f, 0.70f);
    HeapFree(GetProcessHeap(), 0, m);
    e->w = w; e->h = h;
    e->tw = t.cx / EL_SS; e->th = t.cy / EL_SS;
    e->dx = 0;
    if (e->n >= 15) {                                       /* ★ Wardrobe: centrar por lo que se ve */
        int x0 = w, x1 = -1;
        for (int yy = 0; yy < h; yy++) for (int xx = 0; xx < w; xx++)
            if (rel[yy * w + xx] > 40) { if (xx < x0) x0 = xx; if (xx > x1) x1 = xx; }
        if (x1 >= x0) e->dx = (x0 + x1 + 1) / 2 - (EL_PAD + e->tw / 2);
    }
    e->capas = capas;
    return 1;
}

static void el_ensuciar(const EL_ENT *e, int c0, int c1)
{
    if (e->ax + c0 < g_el_sucio.left) g_el_sucio.left = e->ax + c0;
    if (e->ay < g_el_sucio.top) g_el_sucio.top = e->ay;
    if (e->ax + c1 + 1 > g_el_sucio.right) g_el_sucio.right = e->ax + c1 + 1;
    if (e->ay + e->h > g_el_sucio.bottom) g_el_sucio.bottom = e->ay + e->h;
}

/* compone el color de la entrada en la textura en memoria, para el ms `ms` (premultiplicado: ONE / INVSRCALPHA)
 * ★ la cuenta LARGA, entera en cada cuadro: el patrón, y la de repuesto de el_componer_rapido */
static void el_componer_largo(EL_ENT *e, long long ms)
{
    if (e->lf) {                                              /* ★ la letra de fuego */
        static float luz[EL_LADO * (EL_LADO / 4) * 2];
        if (g_est_le[e->n]) le_componer(e->lf, e->capas, g_est_le[e->n] - 1, e->quieto ? -1 : ms, luz, (unsigned *)&g_el_px[e->ay * EL_LADO + e->ax], EL_LADO);
        else lf_componer(e->lf, e->capas, g_est_lf[e->n] - 1, ms, luz, (unsigned *)&g_el_px[e->ay * EL_LADO + e->ax], EL_LADO);
        goto listo;
    }
    float le[3], br[3];
    el_colores_fijos(e->n, le, br);
    float fase = (float)(ms % EST_MS_ARCOIRIS) / EST_MS_ARCOIRIS;
    int arco = e->n == EST_ARCO_NEON || e->n == EST_ARCO;
    float destello = (float)(ms % EL_MS_DESTELLO) / EL_MS_DESTELLO * 1.6f - 0.3f;   /* de −0,3 a 1,3: cruza entera */
    const BYTE *rel = e->capas, *c1 = e->capas + e->w * e->h, *c2 = e->capas + 2 * e->w * e->h,
               *c3 = e->capas + 3 * e->w * e->h;
    for (int x = 0; x < e->w; x++) {
        float col[3] = { br[0], br[1], br[2] };
        float xn = (float)x / (float)(e->w > 1 ? e->w - 1 : 1);
        if (arco) {                                            /* el degradé RECORRE la palabra */
            float h = xn * 1.2f - fase;
            h -= (float)(int)h;
            if (h < 0) h += 1;
            DWORD c = est_hsv(h * 6.0f, 1.0f, 1.0f);
            col[0] = (float)((c >> 16) & 255); col[1] = (float)((c >> 8) & 255); col[2] = (float)(c & 255);
        } else if (g_est[e->n].anim == 4) {                    /* R2 Banner Studio: el degradé recorre la palabra */
            DWORD c = est_paleta(e->n, xn * 0.9f - fase);
            col[0] = (float)((c >> 16) & 255); col[1] = (float)((c >> 8) & 255); col[2] = (float)(c & 255);
        } else if (g_est[e->n].anim == 5 || g_est[e->n].anim == 6) {                    /* R2 Banner Studio: latido */
            DWORD c = est_mezcla(g_est_pal[e->n][0], g_est[e->n].brillo, est_latido(fase));
            col[0] = (float)((c >> 16) & 255); col[1] = (float)((c >> 8) & 255); col[2] = (float)(c & 255);
        }
        float k_alt = 0;                                        /* ★ Wardrobe: letra que alterna */
        if (g_est[e->n].anim == 6 && g_est_alt[e->n].ms > 0) {
            float f2 = (float)(ms % g_est_alt[e->n].ms) / (float)g_est_alt[e->n].ms - xn * g_est_alt[e->n].ola;
            f2 -= (float)(int)f2;
            if (f2 < 0) f2 += 1;
            k_alt = est_latido(f2);
            k_alt = k_alt * k_alt * (3 - 2 * k_alt);                   /* suave: más tiempo en cada punta */
            if (g_est_alt[e->n].golpe) k_alt = k_alt * k_alt * (3 - 2 * k_alt);
            DWORD c = est_mezcla(g_est_pal[e->n][0], g_est[e->n].brillo, k_alt);
            col[0] = (float)((c >> 16) & 255); col[1] = (float)((c >> 8) & 255); col[2] = (float)(c & 255);
        }
        for (int y = 0; y < e->h; y++) {
            int i = y * e->w + x;
            float m = rel[i] / 255.0f, a1 = c1[i] / 255.0f, a2 = c2[i] / 255.0f, a3 = c3[i] / 255.0f;
            float yy = (float)y / (float)(e->h > 1 ? e->h - 1 : 1);
            float r = 0, g = 0, b = 0, a = 0, t[3];
#define EL_SOBRE(c, al)                                                                                         \
            do { float q = (al); if (q > 1) q = 1; r = (c)[0] * q + r * (1 - q); g = (c)[1] * q + g * (1 - q);    \
                 b = (c)[2] * q + b * (1 - q); a = q + a * (1 - q); } while (0)
#define EL_MEZ(o, c, k, d) do { for (int z = 0; z < 3; z++) (o)[z] = (c)[z] * (1 - (k)) + (d) * (k); } while (0)
            if (e->n == EST_ARCO) {                            /* el arcoíris liso: como estaba, con su borde oscuro */
                float osc[3] = { 20, 20, 20 };
                EL_SOBRE(osc, a2 * 0.9f);
                EL_MEZ(t, col, 0.2f, 255);
                EL_SOBRE(t, m);
            } else if (g_est[e->n].anim == 6) {               /* letra propia: halo del brillo, borde oscuro, letra */
                float bo[3] = { (float)((g_est[e->n].borde >> 16) & 255), (float)((g_est[e->n].borde >> 8) & 255),
                                (float)(g_est[e->n].borde & 255) };
                float l2[3] = { le[0], le[1], le[2] }, fz = 0.3f + 1.1f * (1 - est_latido(fase));   /* el brillo crece y se apaga */
                if (g_est_alt[e->n].ms > 0) {                  /* ★ Wardrobe: la letra (y el filo) alternan en contra del halo */
                    DWORD q2 = g_est_alt[e->n].letra2, b2 = g_est_alt[e->n].borde2;
                    float o2[3] = { (float)((q2 >> 16) & 255), (float)((q2 >> 8) & 255), (float)(q2 & 255) };
                    for (int z = 0; z < 3; z++) l2[z] = le[z] + (o2[z] - le[z]) * k_alt;
                    if (b2) {
                        float p2[3] = { (float)((b2 >> 16) & 255), (float)((b2 >> 8) & 255), (float)(b2 & 255) };
                        for (int z = 0; z < 3; z++) bo[z] += (p2[z] - bo[z]) * k_alt;
                    }
                    float d = 2 * k_alt - 1;
                    fz = g_est_alt[e->n].respira ? 0.5f + 0.7f * (d < 0 ? -d : d) : 1.0f;
                }
                EL_SOBRE(col, a1 * fz);
                EL_SOBRE(bo, a2);
                for (int z = 0; z < 3; z++) t[z] = l2[z] * (0.82f + 0.18f * yy) + 255 * 0.18f * (1 - yy);
                EL_SOBRE(t, m);
            } else {                                           /* el caramelo */
                EL_SOBRE(col, a1);
                EL_MEZ(t, col, 0.6f, 0);
                EL_SOBRE(t, a2);
                for (int z = 0; z < 3; z++) t[z] = (col[z] * 0.45f + 140) * (1 - yy) + col[z] * yy;
                EL_SOBRE(t, m);
                float refl = yy > 0.18f ? 1 - (yy - 0.30f) / 0.12f : 0;
                refl = refl < 0 ? 0 : refl > 1 ? 1 : refl;
                float bl[3] = { 255, 255, 255 };
                EL_SOBRE(bl, a3 * refl * 0.75f);
                float d = (xn + yy * 0.25f - destello) / 0.06f, banda = 1 - d * d / 4;   /* el destello */
                if (banda > 0) EL_SOBRE(bl, m * banda * banda * 0.9f);
            }
#undef EL_SOBRE
#undef EL_MEZ
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            DWORD px = ((DWORD)(a * 255 + 0.5f) << 24) | ((DWORD)(r + 0.5f) << 16) | ((DWORD)(g + 0.5f) << 8) |
                       (DWORD)(b + 0.5f);
            g_el_px[(e->ay + y) * EL_LADO + e->ax + x] = px;
        }
    }
listo:
    el_ensuciar(e, 0, e->w - 1);
}

/* ★ 28-dic · la cuenta RÁPIDA (letras_rapidas.c): lo fijo se guarda una vez; en cada cuadro, sólo el color y el destello */
#define EL_FZ 1.4f                                             /* lo más que crece el halo de los de letra propia */
static int el_horno(EL_ENT *e)
{
    int n = e->w * e->h, anim = g_est[e->n].anim;
    if (e->lf && g_est_le[e->n]) return lr_electrica_horno(&e->horno, e->lf, e->capas, g_est_le[e->n] - 1);
    if (e->lf) return lr_fuego_horno(&e->horno, e->lf, e->capas, g_est_lf[e->n] - 1);
    if (g_est_alt[e->n].ms > 0 || !lr_pedir(&e->horno, n, 0)) return 0;
    for (int i = 0; i < n; i++) {
        float m = e->capas[i] / 255.0f, a1 = e->capas[n + i] / 255.0f, a2 = e->capas[2 * n + i] / 255.0f, a3 = e->capas[3 * n + i] / 255.0f;
        float yy = (float)(i / e->w) / (float)(e->h > 1 ? e->h - 1 : 1), k, f[3], a;      /* color = k × el del cuadro + f */
        if (e->n == EST_ARCO) {
            a = m + a2 * 0.9f * (1 - m);
            k = 0.8f * m;
            f[0] = f[1] = f[2] = 20 * a2 * 0.9f * (1 - m) + 51 * m;
        } else if (anim == 6) {                                /* acá `a` es sólo lo fijo: el halo pone lo suyo */
            a = m + a2 * (1 - m);
            k = a1 * EL_FZ * (1 - a2) * (1 - m);
            for (int z = 0; z < 3; z++) {
                float bo = (float)((g_est[e->n].borde >> (16 - 8 * z)) & 255), le = (float)((g_est[e->n].letra >> (16 - 8 * z)) & 255);
                f[z] = bo * a2 * (1 - m) + (le * (0.82f + 0.18f * yy) + 255 * 0.18f * (1 - yy)) * m;
            }
        } else {                                               /* el caramelo: halo, borde, letra y reflejo */
            float refl = yy > 0.18f ? 1 - (yy - 0.30f) / 0.12f : 0;
            refl = refl < 0 ? 0 : refl > 1 ? 1 : refl;
            refl *= a3 * 0.75f;
            k = a1 * (1 - a2) + 0.4f * a2;
            a = a1 * (1 - a2) + a2;
            k = (k * (1 - m) + (0.45f * (1 - yy) + yy) * m) * (1 - refl);
            a = (a * (1 - m) + m) * (1 - refl) + refl;
            f[0] = f[1] = f[2] = 140 * (1 - yy) * m * (1 - refl) + 255 * refl;
        }
        for (int z = 0; z < 3; z++) e->horno.fijo[4 * i + z] = lr_64(f[2 - z]);
        e->horno.fijo[4 * i + 3] = lr_64(a * 255);
        e->horno.parte[i] = lr_k(k);
    }
    return 1;
}

static void el_componer_rapido(EL_ENT *e, long long ms)
{
    static short col[EL_LADO * 4];
    static float luz[EL_LADO * (EL_LADO / 4) * 2];
    static const float blanco[4] = { 255, 255, 255, 255 };
    unsigned *sale = (unsigned *)&g_el_px[e->ay * EL_LADO + e->ax];
    int w = e->w, h = e->h, n = e->n, anim = g_est[n].anim, c0 = 0, c1 = w - 1;
    if (e->lf) {
        if (g_est_le[n]) lr_electrica(&e->horno, e->lf, g_est_le[n] - 1, ms, luz, sale, EL_LADO);
        else lr_fuego(&e->horno, e->lf, e->capas, g_est_lf[n] - 1, ms, luz, sale, EL_LADO);
        el_ensuciar(e, 0, w - 1);
        return;
    }
    float fase = (float)(ms % EST_MS_ARCOIRIS) / EST_MS_ARCOIRIS, ancho = (float)(w > 1 ? w - 1 : 1), rgb[3];
    float destello = (float)(ms % EL_MS_DESTELLO) / EL_MS_DESTELLO * 1.6f - 0.3f;
    int brilla = anim != 6 && n != EST_ARCO, d0 = w, d1 = -1;   /* las columnas por donde pasa el destello */
    if (brilla) {
        d0 = (int)((destello - 0.25f - 0.12f) * ancho) - 1; d1 = (int)((destello + 0.12f) * ancho) + 1;
        if (d0 < 0) d0 = 0;
        if (d1 > w - 1) d1 = w - 1;
    }
    if (anim == 0 && e->c0 >= 0) {                             /* color quieto: sólo por donde pasa, y por donde pasó */
        c0 = d0 < e->c0 ? d0 : e->c0; c1 = d1 > e->c1 ? d1 : e->c1;
        if (d1 < d0) { c0 = e->c0; c1 = e->c1; }
        else if (e->c1 < e->c0) { c0 = d0; c1 = d1; }
    }
    e->c0 = d1 < d0 ? w : d0; e->c1 = d1 < d0 ? 0 : d1;
    if (c1 < c0) return;
    int salto = anim == 1 || anim == 3 || anim == 4 ? 4 : 0;   /* el degradé RECORRE la palabra: un color por columna */
    for (int x = c0; x <= (salto ? c1 : c0); x++) {
        DWORD c = g_est[n].brillo;
        float f = 1;
        if (anim == 1 || anim == 3) {
            float g = (float)x / ancho * 1.2f - fase;
            g -= (float)(int)g;
            if (g < 0) g += 1;
            c = est_hsv(g * 6.0f, 1.0f, 1.0f);
        } else if (anim == 4) c = est_paleta(n, (float)x / ancho * 0.9f - fase);
        else if (anim == 5 || anim == 6) c = est_mezcla(g_est_pal[n][0], c, est_latido(fase));
        if (anim == 6) f = (0.3f + 1.1f * (1 - est_latido(fase))) / EL_FZ;
        for (int z = 0; z < 3; z++) rgb[z] = (float)((c >> (16 - 8 * z)) & 255) * f;
        lr_color(salto ? col + 4 * x : col, rgb, anim == 6 ? 255 * f : 0);
    }
    for (int y = 0; y < h; y++) {
        lr_renglon(e->horno.fijo + 4 * (y * w + c0), e->horno.parte + y * w + c0, salto ? col + 4 * c0 : col, salto, sale + y * EL_LADO + c0, c1 - c0 + 1);
        if (!brilla) continue;
        float centro = destello - (float)y / (float)(h > 1 ? h - 1 : 1) * 0.25f;
        for (int x = d0; x <= d1; x++) {
            int m = e->capas[y * w + x];
            if (!m) continue;
            float d = ((float)x / ancho - centro) / 0.06f, banda = 1 - d * d / 4;
            if (banda > 0) sale[y * EL_LADO + x] = lr_encima(sale[y * EL_LADO + x], blanco, (float)m / 255.0f * banda * banda * 0.9f);
        }
    }
    el_ensuciar(e, c0, c1);
}

static int g_el_rapido = 1;      /* [estilos_texto] rapido=0: siempre la cuenta larga (para comparar) */
static void el_componer(EL_ENT *e, long long ms)
{
    if (g_el_rapido && !e->quieto && (e->horno.fijo || el_horno(e))) el_componer_rapido(e, ms);
    else el_componer_largo(e, ms);
    e->compuesto = ms;
}

static void el_vaciar(void)
{
    for (int i = 0; i < g_elc_n; i++) {
        if (g_elc[i].capas) HeapFree(GetProcessHeap(), 0, g_elc[i].capas);
        if (g_elc[i].lf) HeapFree(GetProcessHeap(), 0, g_elc[i].lf);
        if (g_elc[i].horno.fijo) HeapFree(GetProcessHeap(), 0, g_elc[i].horno.fijo);
    }
    g_elc_n = 0; g_el_cx = g_el_cy = g_el_fila = 0;
}

static DWORD el_clave(const char *s, int n, int alto)
{
    DWORD f = 2166136261u;
    for (const BYTE *p = (const BYTE *)s; *p; p++) { f ^= *p; f *= 16777619u; }
    f ^= (DWORD)n * 0x9E3779B1u ^ (DWORD)alto << 8 ^ (DWORD)g_el_cual << 20 ^ (DWORD)g_el_tamano << 24;
    return f;
}

static EL_ENT *el_buscar(const char *s, int n, int alto, int ancho, int quieto)
{
    DWORD k = el_clave(s, n, alto) ^ (quieto ? 0x5A17u : 0) ^ (el_en_carrera() ? 0x3C600000u : 0);
    for (int i = 0; i < g_elc_n; i++) if (g_elc[i].clave == k && g_elc[i].n == n) return &g_elc[i];
    EL_ENT nueva;
    ZeroMemory(&nueva, sizeof(nueva));
    nueva.clave = k;
    nueva.n = n;
    nueva.quieto = quieto;
    nueva.c0 = -1;
    if (!el_armar(&nueva, s, alto, ancho)) return NULL;
    /* el lugar en la textura: estantes; si no entra, se vacía todo (lo de pantalla se rearma solo) */
    if (g_el_cx + nueva.w > EL_LADO) { g_el_cx = 0; g_el_cy += g_el_fila; g_el_fila = 0; }
    if (g_elc_n >= EL_MAX || g_el_cy + nueva.h > EL_LADO) {
        el_vaciar();
        apuntar("  [estilos_texto] la textura de la letra se llenó: vuelvo a empezar");
    }
    nueva.ax = g_el_cx; nueva.ay = g_el_cy;
    g_el_cx += nueva.w + 1;
    if (nueva.h + 1 > g_el_fila) g_el_fila = nueva.h + 1;
    g_elc[g_elc_n] = nueva;
    EL_ENT *e = &g_elc[g_elc_n++];
    el_componer(e, est_ms());
    return e;
}

/* ── el dispositivo: el del juego ([0x931498]→+0x58) ── */
typedef void *(__attribute__((thiscall)) *F_EL_DEV)(void *);
typedef long (__stdcall *D_RS)(void *, DWORD, DWORD);
typedef long (__stdcall *D_GRS)(void *, DWORD, DWORD *);
typedef long (__stdcall *D_TSS)(void *, DWORD, DWORD, DWORD);
typedef long (__stdcall *D_GTSS)(void *, DWORD, DWORD, DWORD *);
typedef long (__stdcall *D_PTR)(void *, void *);
typedef long (__stdcall *D_GPTR)(void *, void **);
typedef long (__stdcall *D_TEX)(void *, DWORD, void *);
typedef long (__stdcall *D_GTEX)(void *, DWORD, void **);
typedef long (__stdcall *D_DW)(void *, DWORD);
typedef long (__stdcall *D_GDW)(void *, DWORD *);
typedef long (__stdcall *D_RECT)(void *, const RECT *);
typedef long (__stdcall *D_GRECT)(void *, RECT *);
typedef long (__stdcall *D_UP)(void *, DWORD, UINT, const void *, UINT);
typedef long (__stdcall *D_GSS)(void *, UINT, void **, UINT *, UINT *);
typedef long (__stdcall *D_SS)(void *, UINT, void *, UINT, UINT);
typedef long (__stdcall *D_CREARTEX)(void *, UINT, UINT, UINT, DWORD, DWORD, DWORD, void **, void *);
typedef ULONG (__stdcall *C_SOLTAR)(void *);

static void *el_dispositivo(void)
{
    void *envol = *(void **)ESTV(0x931498);
    if (!envol) return NULL;
    void **vt = *(void ***)envol;
    return ((F_EL_DEV)vt[0x58 / 4])(envol);
}

static int el_textura(void *dev)
{
    if (g_el_tex && dev == g_el_dev) return 1;
    void **vt = *(void ***)dev;
    g_el_tex = NULL;
    /* el 9Ex no tiene MANAGED: ahí DEFAULT + DYNAMIC, y se escribe entera con DISCARD */
    g_el_pool = g_dispositivo_es_ex ? 0 : 1;
    long hr = ((D_CREARTEX)vt[23])(dev, EL_LADO, EL_LADO, 1, g_el_pool ? 0 : 0x200 /* DYNAMIC */, 21 /* A8R8G8B8 */,
                                   (DWORD)g_el_pool, &g_el_tex, NULL);
    if (hr != 0 || !g_el_tex) {
        apuntar("  [estilos_texto] ⛔ no pude crear la textura de la letra (hr=%08lX): vuelvo a las copias de (109)",
                (unsigned long)hr);
        g_el_estado = -1;
        return 0;
    }
    g_el_dev = dev;
    el_vaciar();
    ZeroMemory(g_el_px, sizeof(g_el_px));
    g_el_sucio.left = g_el_sucio.top = 0; g_el_sucio.right = g_el_sucio.bottom = EL_LADO;
    apuntar("  [estilos_texto] ★ textura de la letra lista (%dx%d, pool %d)", EL_LADO, EL_LADO, g_el_pool);
    return 1;
}

static void el_subir(void)
{
    if (g_el_sucio.right <= g_el_sucio.left || g_el_sucio.bottom <= g_el_sucio.top) return;
    void **vt = *(void ***)g_el_tex;
    CALC_BLOQUEO b;
    RECT r = g_el_sucio;
    if (!g_el_pool) { r.left = r.top = 0; r.right = r.bottom = EL_LADO; }
    if (((T_BLOQUEAR)vt[19])(g_el_tex, 0, &b, g_el_pool ? &r : NULL, g_el_pool ? 0 : 0x2000 /* DISCARD */) != 0) return;
    for (int y = r.top; y < r.bottom; y++)
        CopyMemory((BYTE *)b.pBits + (y - (g_el_pool ? r.top : 0)) * b.Pitch, g_el_px + y * EL_LADO + r.left,
                   (SIZE_T)(r.right - r.left) * 4);
    ((T_SOLTAR)vt[20])(g_el_tex, 0);
    g_el_sucio.left = g_el_sucio.top = EL_LADO; g_el_sucio.right = g_el_sucio.bottom = 0;
}

/* dibuja la entrada en (x, y) de pantalla, con el recorte del juego (o sin) */
static void el_dibujar(void *dev, EL_ENT *e, int x, int y, const RECT *rec)
{
    void **vt = *(void ***)dev;
    D_RS srs = (D_RS)vt[57]; D_GRS grs = (D_GRS)vt[58];
    D_TSS stss = (D_TSS)vt[67]; D_GTSS gtss = (D_GTSS)vt[66];
    D_TSS ssam = (D_TSS)vt[69]; D_GTSS gsam = (D_GTSS)vt[68];
    static const DWORD rs[][2] = {
        { 27, 1 }, { 19, 2 }, { 20, 6 }, { 171, 1 }, { 15, 0 }, { 7, 0 }, { 14, 0 }, { 22, 1 }, { 137, 0 },
        { 28, 0 }, { 206, 0 }, { 168, 0xF }, { 194, 0 }, { 52, 0 }, { 174, 0 },
    };
    static const DWORD ts[][3] = {
        { 0, 1, 4 }, { 0, 2, 2 }, { 0, 3, 0 }, { 0, 4, 4 }, { 0, 5, 2 }, { 0, 6, 0 }, { 0, 11, 0 }, { 0, 24, 0 },
        { 1, 1, 1 }, { 1, 4, 1 },
    };
    static const DWORD sa[][2] = { { 1, 3 }, { 2, 3 }, { 5, 1 }, { 6, 1 }, { 7, 0 }, { 11, 0 } };
    enum { NRS = sizeof(rs) / sizeof(rs[0]), NTS = sizeof(ts) / sizeof(ts[0]), NSA = sizeof(sa) / sizeof(sa[0]) };
    DWORD vrs[NRS], vts[NTS], vsa[NSA], fvf = 0;
    void *tex0 = NULL, *vdecl = NULL, *vs = NULL, *ps = NULL, *vb = NULL;
    UINT vb_off = 0, vb_paso = 0;
    RECT tijera;
    for (int i = 0; i < NRS; i++) grs(dev, rs[i][0], &vrs[i]);
    for (int i = 0; i < NTS; i++) gtss(dev, ts[i][0], ts[i][1], &vts[i]);
    for (int i = 0; i < NSA; i++) gsam(dev, 0, sa[i][0], &vsa[i]);
    ((D_GTEX)vt[64])(dev, 0, &tex0);
    ((D_GDW)vt[90])(dev, &fvf);
    ((D_GPTR)vt[88])(dev, &vdecl);
    ((D_GPTR)vt[93])(dev, &vs);
    ((D_GPTR)vt[108])(dev, &ps);
    ((D_GSS)vt[101])(dev, 0, &vb, &vb_off, &vb_paso);
    ((D_GRECT)vt[76])(dev, &tijera);

    for (int i = 0; i < NRS; i++) srs(dev, rs[i][0], rs[i][1]);
    for (int i = 0; i < NTS; i++) stss(dev, ts[i][0], ts[i][1], ts[i][2]);
    for (int i = 0; i < NSA; i++) ssam(dev, 0, sa[i][0], sa[i][1]);
    if (rec) {
        ((D_RECT)vt[75])(dev, rec);
        srs(dev, 174, 1);
    }
    ((D_TEX)vt[65])(dev, 0, g_el_tex);
    ((D_PTR)vt[92])(dev, NULL);
    ((D_PTR)vt[107])(dev, NULL);
    ((D_DW)vt[89])(dev, 0x144);                                /* XYZRHW | DIFFUSE | TEX1 */
    struct { float x, y, z, w; DWORD c; float u, v; } q[4];
    float x0 = (float)x - 0.5f, y0 = (float)y - 0.5f, x1 = x0 + (float)e->w, y1 = y0 + (float)e->h;
    float u0 = (float)e->ax / EL_LADO, v0 = (float)e->ay / EL_LADO;
    float u1 = (float)(e->ax + e->w) / EL_LADO, v1 = (float)(e->ay + e->h) / EL_LADO;
    float px[4][4] = { { x0, y0, u0, v0 }, { x1, y0, u1, v0 }, { x0, y1, u0, v1 }, { x1, y1, u1, v1 } };
    for (int i = 0; i < 4; i++) {
        q[i].x = px[i][0]; q[i].y = px[i][1]; q[i].z = 0; q[i].w = 1;
        q[i].c = 0xFFFFFFFF; q[i].u = px[i][2]; q[i].v = px[i][3];
    }
    ((D_UP)vt[83])(dev, 5 /* TRIANGLESTRIP */, 2, q, sizeof(q[0]));

    /* devolver todo como estaba */
    for (int i = 0; i < NRS; i++) srs(dev, rs[i][0], vrs[i]);
    for (int i = 0; i < NTS; i++) stss(dev, ts[i][0], ts[i][1], vts[i]);
    for (int i = 0; i < NSA; i++) ssam(dev, 0, sa[i][0], vsa[i]);
    ((D_RECT)vt[75])(dev, &tijera);
    ((D_TEX)vt[65])(dev, 0, tex0);
    if (fvf || !vdecl) ((D_DW)vt[89])(dev, fvf); else ((D_PTR)vt[87])(dev, vdecl);
    ((D_PTR)vt[92])(dev, vs);
    ((D_PTR)vt[107])(dev, ps);
    ((D_SS)vt[100])(dev, 0, vb, vb_off, vb_paso);
    void *suelta[5] = { tex0, vdecl, vs, ps, vb };
    for (int i = 0; i < 5; i++) if (suelta[i]) ((C_SOLTAR)(*(void ***)suelta[i])[2])(suelta[i]);
}

/* ── la fuente del juego: su tamaño (GetDescA) y lo que mide el texto con ella (DrawTextA + DT_CALCRECT) ── */
typedef struct { INT Height; UINT Width, Weight, MipLevels; BOOL Italic; BYTE cs, op, q, pf; CHAR Face[32]; } EL_FDESC;
typedef long (__stdcall *X_DESC)(void *, EL_FDESC *);
typedef INT (__stdcall *X_TEXTO)(void *, void *, const char *, INT, RECT *, DWORD, DWORD);
typedef void *(__attribute__((thiscall)) *F_EL_FUENTE)(void *, int, int);

static void el_tecla(void)
{
    if (g_el_nf < 2) return;
    int baja = (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_F8) & 0x8000);
    if (baja && !g_el_tecla) {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        if (pid == GetCurrentProcessId()) {
            g_el_cual = (g_el_cual + 1) % g_el_nf;
            el_vaciar();
            apuntar("  [estilos_texto] Ctrl+F8 → la letra ahora es «%s» (peso %d)", g_el_fuente[g_el_cual],
                    g_el_peso[g_el_cual]);
        }
    }
    g_el_tecla = baja;
}

/* ★ 28-dic: ¿el juego está dibujando sobre una imagen chica, para usarla después? (los nombres de la carrera y su marcador: 0x4415A5,
 *   0x4434E3, 0x4F1F02, 0x552770, 0x689DA1). La dibuja UNA vez, del ancho justo del texto suyo, y el círculo lo pinta otra vez en
 *   negro como sombra: un rayo queda congelado, lo que asoma sale cortado y el resplandor se vuelve un recuadro negro. */
static int el_en_imagen(void *dev)
{
    void *s = NULL;
    DWORD d[8] = { 0 };                                        /* D3DSURFACE_DESC: Format Type Usage Pool MS MSQ Width Height */
    if (((D_GTEX)(*(void ***)dev)[38])(dev, 0, &s) != 0 || !s) return 0;          /* GetRenderTarget */
    long hr = ((D_PTR)(*(void ***)s)[12])(s, d);               /* GetDesc */
    ((C_SOLTAR)(*(void ***)s)[2])(s);
    return hr == 0 && d[6] > 0 && d[6] < 640;
}

/* [estilos_texto] medir=1: cada 5 s, cuánto se lleva la letra propia (componer, subir y dibujar) — para cuidar los cuadros por segundo */
static int g_el_medir = 0;
static LONGLONG g_el_parte[4];   /* medir el ancho · componer · subir · dibujar */
static int g_el_veces[4];
static LONGLONG el_reloj(void) { LARGE_INTEGER t; if (!g_el_medir) return 0; QueryPerformanceCounter(&t); return t.QuadPart; }
static LONGLONG el_parte(int k, LONGLONG t0) { LONGLONG t = el_reloj(); g_el_parte[k] += t - t0; g_el_veces[k]++; return t; }
static void el_anotar(LONGLONG t0)
{
    static LONGLONG suma = 0, desde = 0;
    static int textos = 0;
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    if (!desde) desde = t0;
    suma += t.QuadPart - t0;
    textos++;
    if (t.QuadPart - desde < 5 * g_est_hz.QuadPart) return;
    int us = (int)(suma * 1000000 / (t.QuadPart - desde));
    apuntar("  [estilos_texto] medir: %d textos por segundo, %d.%02d ms de cada segundo", (int)(textos * g_est_hz.QuadPart / (t.QuadPart - desde)), us / 1000, us % 1000 / 10);
    LONGLONG seg = t.QuadPart - desde;
    int m[4], v[4];
    for (int k = 0; k < 4; k++) { m[k] = (int)(g_el_parte[k] * 1000000 / seg); v[k] = (int)(g_el_veces[k] * g_est_hz.QuadPart / seg); g_el_parte[k] = 0; g_el_veces[k] = 0; }
    apuntar("  [estilos_texto] medir, us por segundo (veces): ancho %d (%d) · componer %d (%d) · subir %d (%d) · dibujar %d (%d)",
            m[0], v[0], m[1], v[1], m[2], v[2], m[3], v[3]);
    suma = 0; textos = 0; desde = t.QuadPart;
}

/* ★ 28-dic: lo que mide el texto con la fuente del juego. El DrawText de CALCRECT era CASI LA MITAD del costo, y el ancho de un nombre no
 *   cambia: se recuerda por (fuente, texto), en 64 cajones de 4 lugares; si el cajón está lleno, se pisa el que toca. */
static void el_medida(void *xfont, const EL_FDESC *d, const char *s, int *ancho, int *alto)
{
    static struct { DWORD a, b; int w, h; } guardado[64][4];
    static BYTE toca[64];
    DWORD a = 2166136261u, b = 5381;
    for (int k = 0; k < (int)sizeof(*d); k++) { a = (a ^ ((const BYTE *)d)[k]) * 16777619u; b = b * 33 + ((const BYTE *)d)[k]; }
    for (const BYTE *p = (const BYTE *)s; *p; p++) { a = (a ^ *p) * 16777619u; b = b * 33 + *p; }
    int c = (int)((a ^ a >> 16) & 63);
    for (int k = 0; k < 4; k++)
        if (guardado[c][k].a == a && guardado[c][k].b == b && guardado[c][k].w) { *ancho = guardado[c][k].w; *alto = guardado[c][k].h; return; }
    RECT r = { 0, 0, 0, 0 };
    ((X_TEXTO)(*(void ***)xfont)[14])(xfont, NULL, s, -1, &r, 0x400 /* CALCRECT */ | 0x100 /* NOCLIP */, 0xFFFFFFFF);
    int k = toca[c]++ & 3;
    guardado[c][k].a = a; guardado[c][k].b = b;
    *ancho = guardado[c][k].w = r.right - r.left; *alto = guardado[c][k].h = r.bottom - r.top;
}

/* ★ 28-dic: pintar juntos todos los que se están viendo, para subir la textura UNA vez por tanda y no una por nombre */
static unsigned g_el_tanda = 1;
static void el_tanda(EL_ENT *e, long long ms)
{
    static long long ultima = 0;
    unsigned antes = e->visto;
    e->visto = g_el_tanda;
    if (ms - ultima >= (el_en_carrera() ? 33 : 15) || ms < ultima) {
        ultima = ms;
        for (int i = 0; i < g_elc_n; i++) if (g_elc[i].visto == g_el_tanda && el_toca(&g_elc[i], ms)) el_componer(&g_elc[i], ms);
        e->visto = ++g_el_tanda;
        el_tecla();
    } else if (antes + 1 < g_el_tanda && el_toca(e, ms)) el_componer(e, ms);      /* vuelve a verse después de un rato: no espera */
}

/* ¿cae entero fuera de lo que se está dibujando? (un nombre sobre una cabeza que no se ve) */
static int el_afuera(void *dev, const EL_ENT *e, int x, int y)
{
    DWORD v[6];                                                /* D3DVIEWPORT9: X Y Width Height MinZ MaxZ */
    if (((D_PTR)(*(void ***)dev)[48])(dev, v) != 0) return 0;
    return x + e->w <= (int)v[0] || y + e->h <= (int)v[1] || x >= (int)(v[0] + v[2]) || y >= (int)(v[1] + v[3]);
}

/* 1 si lo dibujó la letra propia; 0 → que siga el camino de (109) */
static int el_texto_(void *xfont, int x, int y, const char *s, int n, const RECT *rec);
static int el_texto(void *xfont, int x, int y, const char *s, int n, const RECT *rec)
{
    if (!g_el_medir) return el_texto_(xfont, x, y, s, n, rec);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    int q = el_texto_(xfont, x, y, s, n, rec);
    el_anotar(t.QuadPart);
    return q;
}

static int el_texto_(void *xfont, int x, int y, const char *s, int n, const RECT *rec)
{
    if (g_el_estado < 0 || !xfont || !s || !*s) return 0;
    for (const char *p = s; *p; p++) if (*p == '\n' || *p == '\r') return 0;
    void *dev = el_dispositivo();
    if (!dev || !el_textura(dev)) return 0;
    g_el_estado = 1;
    void **fv = *(void ***)xfont;
    EL_FDESC d;
    ZeroMemory(&d, sizeof(d));
    if (((X_DESC)fv[4])(xfont, &d) != 0) return 0;
    int alto = d.Height < 0 ? -d.Height : d.Height;
    if (alto <= 0) return 0;
    static void *visto[8];
    int ya = 0;
    for (int i = 0; i < 8; i++) if (visto[i] == xfont) ya = 1;
    if (!ya) {
        for (int i = 7; i > 0; i--) visto[i] = visto[i - 1];
        visto[0] = xfont;
        apuntar("  [estilos_texto] fuente del juego %p: «%s» alto %d peso %u", xfont, d.Face, d.Height, d.Weight);
    }
    LONGLONG t = el_reloj();
    int tw, th;
    el_medida(xfont, &d, s, &tw, &th);
    t = el_parte(0, t);
    EL_ENT *e = el_buscar(s, n, alto, tw, g_est_le[n] && el_en_imagen(dev));
    if (!e) return 0;
    int gx = x + (tw - e->tw) / 2 - e->px - e->dx, gy = y + (th - e->th) / 2 - e->py;
    if (el_afuera(dev, e, gx, gy)) return 1;
    el_tanda(e, est_ms());
    t = el_parte(1, t);
    el_subir();
    t = el_parte(2, t);
    el_dibujar(dev, e, gx, gy, rec);
    el_parte(3, t);
    return 1;
}

/* ★ 04-dic: el icono del Refresh (refresh_sala.c) viaja como el color RFS_MARCA y se dibuja acá, junto con su texto */
static int g_est_ganchos = 0;                    /* cuántos de los 5 dibujos quedaron enganchados */
static void rfs_en_texto(int x, int y, DWORD *col);

static void __fastcall est_borde(void *f, void *nada, int x, int y, const char *s, DWORD col, DWORD borde, int b80,
                                 void *rec, int b48)
{
    (void)nada;
    F_EST_BORDE o = (F_EST_BORDE)ESTV(0x6364B0);
    rfs_en_texto(x, y, &col);
    if (!EST_ES(col) || (int)(col & 0x1F) >= EST_N) { o(f, x, y, s, col, borde, b80, rec, b48); return; }
    int n = (int)(col & 0x1F);
    if (el_texto(((F_EL_FUENTE)ESTV(0x6352E0))(f, b80, b48), x, y, s, n, (const RECT *)rec)) return;
#define EST_D(xx, yy, c, b) o(f, xx, yy, s, c, b, b80, rec, b48)
    EST_PINTAR(EST_D);
#undef EST_D
}

static void __fastcall est_sin(void *f, void *nada, int x, int y, const char *s, DWORD col, int b80, void *rec, int b48)
{
    (void)nada;
    rfs_en_texto(x, y, &col);
    if (!EST_ES(col) || (int)(col & 0x1F) >= EST_N) {
        ((F_EST_SIN)ESTV(0x6355D0))(f, x, y, s, col, b80, rec, b48);
        return;
    }
    int n = (int)(col & 0x1F);
    if (el_texto(((F_EL_FUENTE)ESTV(0x6352E0))(f, b80, b48), x, y, s, n, (const RECT *)rec)) return;
    F_EST_BORDE o = (F_EST_BORDE)ESTV(0x6364B0);                /* (con estilo, siempre con borde) */
#define EST_D(xx, yy, c, b) o(f, xx, yy, s, c, b, b80, rec, b48)
    EST_PINTAR(EST_D);
#undef EST_D
}

static void __fastcall est_fuente(void *f, void *nada, void *fuente, int x, int y, const char *s, DWORD col,
                                  DWORD borde, void *rec)
{
    (void)nada;
    F_EST_FUENTE o = (F_EST_FUENTE)ESTV(0x635A30);
    rfs_en_texto(x, y, &col);
    if (!EST_ES(col) || (int)(col & 0x1F) >= EST_N) { o(f, fuente, x, y, s, col, borde, rec); return; }
    int n = (int)(col & 0x1F);
    if (el_texto(fuente, x, y, s, n, (const RECT *)rec)) return;
#define EST_D(xx, yy, c, b) o(f, fuente, xx, yy, s, c, b, rec)
    EST_PINTAR(EST_D);
#undef EST_D
}

static void estilos_texto_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    g_est_base = (BYTE *)GetModuleHandleA(NULL);
    if (!GetPrivateProfileIntA("estilos_texto", "activo", 1, ini)) {
        apuntar("  [estilos_texto] APAGADO ([estilos_texto] activo=0): los estilos de letra salen de un color plano");
        return;
    }
    QueryPerformanceFrequency(&g_est_hz);
    for (int k = 0; k < (int)(sizeof(g_fuentes_propias_n) / sizeof(g_fuentes_propias_n[0])); k++) {   /* ★ fuentes del Wardrobe */
        DWORD cuantas = 0;
        HANDLE h = AddFontMemResourceEx((PVOID)g_fuentes_propias[k], g_fuentes_propias_n[k], NULL, &cuantas);
        apuntar("  [estilos_texto] fuente propia %d: %s", k + 1, h ? "cargada" : "⛔ NO se pudo cargar");
    }
    /* la letra propia (§2): las fuentes «Nombre:peso|Nombre:peso…»; Ctrl+F8 pasa de una a otra en vivo */
    if (!GetPrivateProfileIntA("estilos_texto", "letra", 1, ini)) {
        g_el_estado = -1;
        apuntar("  [estilos_texto] letra propia APAGADA ([estilos_texto] letra=0): copias corridas de (109)");
    }
    char lista[512], *p = lista;
    /* ★ 24-oct, anonimo03 eligió en el juego, entre 7 (CRAYONES_MAZINO.md §6.3): SEGOE UI SEMIBOLD. Viene con Windows. */
    GetPrivateProfileStringA("estilos_texto", "fuentes", "Segoe UI:600", lista, sizeof(lista), ini);
    g_el_tamano = (int)GetPrivateProfileIntA("estilos_texto", "tamano", 100, ini);
    g_el_medir = (int)GetPrivateProfileIntA("estilos_texto", "medir", 0, ini);
    g_el_rapido = (int)GetPrivateProfileIntA("estilos_texto", "rapido", 1, ini);
    if (g_el_tamano < 50 || g_el_tamano > 200) g_el_tamano = 100;
    while (*p && g_el_nf < EL_FUENTES) {
        char *fin = p;
        while (*fin && *fin != '|') fin++;
        char guardo = *fin;
        *fin = 0;
        char *dos = p;
        while (*dos && *dos != ':') dos++;
        int peso = 700;
        if (*dos == ':') { *dos = 0; peso = 0; for (char *q = dos + 1; *q >= '0' && *q <= '9'; q++) peso = peso * 10 + (*q - '0'); }
        while (*p == ' ') p++;
        if (*p) {
            lstrcpynA(g_el_fuente[g_el_nf], p, 64);
            g_el_peso[g_el_nf++] = peso ? peso : 700;
        }
        if (!guardo) break;
        p = fin + 1;
    }
    if (!g_el_nf) { lstrcpyA(g_el_fuente[0], "Segoe UI Black"); g_el_peso[0] = 900; g_el_nf = 1; }
    if (g_el_estado >= 0)
        apuntar("  [estilos_texto] ★ letra propia: «%s» (peso %d), tamaño %d %%, %d fuente(s) con Ctrl+F8",
                g_el_fuente[0], g_el_peso[0], g_el_tamano, g_el_nf);
    static const DWORD va[5] = { 0x639BD4, 0x639B8E, 0x635DF2, 0x635E22, 0x635E52 };
    static const DWORD dst[5] = { 0x6364B0, 0x6355D0, 0x635A30, 0x635A30, 0x635A30 };
    void *nuestra[5] = { (void *)est_borde, (void *)est_sin, (void *)est_fuente, (void *)est_fuente,
                         (void *)est_fuente };
    if (!bru_mirar(va, dst, 5, "estilos_texto")) return;      /* las 5 son las de fábrica, o no se toca nada */
    int ok = 0;
    for (int i = 0; i < 5; i++) ok += bru_desviar(va[i], dst[i], nuestra[i], "estilos_texto: el dibujo del texto");
    g_est_ganchos = ok;
    apuntar("  [estilos_texto] ★ %d estilos de letra (contorno grueso, arcoíris y fuego animados): %d de 5 dibujos",
            EST_N, ok);
}
