/* tarjeta_bruma.c — LAS TARJETAS DE NOMBRE «BRUMA»: el humo que da vueltas, fluido (17-oct-2026) · TARJETA_BRUMA.md
 *
 * Las hojas, los íconos y las tablas los arma `herramientas/bruma_crear.py` (paks rnr_ui_lt_bruma / rnr_item_bruma +
 * namecard.xml/shop.bin/shop_lt.txt en rnr_script). Acá va lo del exe.
 * Se INCLUYE desde d3d9_proxy.c (después de `escribir_bytes`).
 *
 *   cNameCard ([0x93433C]) guarda sus hojas en un vector [nc+0xC .. nc+0x10] (`<sprite>` de namecard.xml, en orden) y
 *   dibuja la tarjeta con `0x683FB0(hoja, x, y, recorte, 0)` desde CUATRO lugares, todos adentro de cNameCard:
 *       0x48196C  la sala (0x4818D0, desde 0x5987FC)            recorte = roomcut
 *       0x4819F0  la lista de la sala (0x481980, desde 0x592421)  recorte = chatcut
 *       0x481A70  la mensajería (0x481A00, desde 0x481AA7)        recorte = messengercut
 *       0x481BE5  el asiento con el apodo (0x481B50)              recorte = roomcut
 *   Esos 4 `call` van a bru_dibujar: si la hoja es de una tarjeta de la TABLA (slots_tabla.c) y el recorte es el 1.º
 *   de una tanda (la sala, la charla, la mensajería), dibuja el cuadro de la hora y ENCIMA el siguiente con la transparencia de lo que falta
 *   (`0x64E710`, el color por recorte: alfa < 255 prende la mezcla) ⇒ se ve fluido a cualquier ritmo con N cuadros.
 *   Cualquier otra hoja (Nieve, Rubí…) pasa derecho.
 *
 *   ★ EL APODO EN BLANCO (las oscuras). En el asiento (0x481B50) el color del apodo sale de `0x484E90(crayón)`:
 *     sin crayón devuelve 0xFF505050 (gris oscuro), ilegible sobre negro. Sus 2 llamadas (0x481C8B y 0x481CBC, una u
 *     otra) van a bru_color: si lo último que se dibujó en ese asiento fue una bruma OSCURA y no hay crayón, blanco
 *     (el borde negro que le pone 0x63AC30 queda). Cuáles son oscuras lo dice la tabla («blanco»).
 *
 * §2 · EL «PACK DE SLOT MAZINO» (los ojos de la web, fondo del asiento; `herramientas/slot_mazino_crear.py`). Es un MARCO
 *   (slotpack.txt): el juego lo dibuja con recorte = BeginFrame + un contador (0..3) en TRES lugares, y antes busca la
 *   fila del marco por su número con `0x50F8C0(n)`:
 *       0x5AD730 busca · 0x5AD7F3 dibuja        0x5ADB17 busca · 0x5ADBF9 dibuja
 *       ★ 0x598499 busca · 0x59863F dibuja — EL ASIENTO DE LA SALA (0x598480; contador por asiento [sala+0x11F+n]).
 *         Faltaba en la 1.ª vuelta: anonimo03 vio los 4 cuadros de fábrica «a 1 o 2 por segundo». (0x5985BB es el de
 *         pareja, que lleva otra hoja: no se toca.)
 *   Las 3 búsquedas van a slm_fila (anota la línea de la tabla de ESE ítem: la fila trae su código en +4) y los 3 dibujos
 *   a slm_dibujar: si está en la tabla, el cuadro de la hora entre los suyos (recortes 1..cuadros) y encima el siguiente,
 *   mezclado — como las brumas. Otro marco pasa derecho. Sin la dll se ven los cuadros 1..4 con el contador de fábrica
 *   (late a saltos, no rompe).
 *
 * ★ 16-dic · TODO LO QUE ES DE CADA ÍTEM (cuántos cuadros, cuánto dura, cuánto asoma) está en la TABLA `d3d9_slots.ini`, una
 *   línea por ítem: antes eran ~70 #define y un `if` por familia, atados al número de marco y al orden de las hojas. Acá
 *   queda sólo el motor y las dos FORMAS de tarjeta. Un fondo o una tarjeta nueva = sus paks + una línea; sin compilar.
 *   [bruma] activo=0 en d3d9_proxy.ini lo apaga (se ve el cuadro 0 quieto, y el apodo gris). */
#include "slots_tabla.c"

#define BRU_N 24                 /* los cuadros de la charla y de la mensajería, en todas las tarjetas */
/* LAS DOS FORMAS DE TARJETA, en la sala:
 * · BRUMA: 108×51, MÁS GRANDE que la de fábrica (98×41) para TAPAR el recuadro del equipo (102×47). El juego la pone a
 *   (+2, +3) del recuadro en los dos dibujos del asiento ⇒ se corre (−2−M, −3−M), M = 2 (bruma_crear.SALA_MARGEN).
 * · FLAMA: 142×76, el brillo SOBRESALE del marco (anonimo03: «el marco tapa el slot y las flamas sobresalen»): la LÍNEA del
 *   marco va en (19, 13,5), de 103×48 ⇒ se corre (−20, −17) = flama_crear.SALA_DX/DY.
 *   ★ va SIN MEZCLA: mezclar es dibujar el cuadro y ENCIMA el siguiente medio transparente, y la luz de afuera es
 *   semitransparente ⇒ a mitad de cada paso queda más opaca y late (anonimo03, 23-oct: «un parpadeo no deseado»). La
 *   charla y la mensajería (opacas) van mezcladas, en las tandas que siguen. */
#define BRU_SALA_DX (-4)
#define BRU_SALA_DY (-5)
#define FLA_SALA_DX (-20)
#define FLA_SALA_DY (-17)
#define FLA_CORTE_W 142
#define FLA_CORTE_H 76
#define FLA_LINEA_X 19.0f
#define FLA_LINEA_Y 13.5f
#define FLA_LINEA_W 103.0f
#define FLA_LINEA_H 48.0f

typedef void  (__attribute__((thiscall)) *F_BRU_DIBUJAR)(void *hoja, int x, int y, int corte, int banderas); /* 0x683FB0 */
typedef void  (__attribute__((thiscall)) *F_BRU_COLOR)(void *hoja, int corte, DWORD argb);                   /* 0x64E710 */
typedef void  (__attribute__((thiscall)) *F_BRU_Z)(void *hoja, int corte, float z);                         /* 0x683F60 */
typedef BYTE *(__attribute__((thiscall)) *F_BRU_FILA)(void *nc, int n);                                    /* 0x481860 */
typedef DWORD (__stdcall *F_BRU_CRAYON)(DWORD crayon);                                                      /* 0x484E90 */

static BYTE *g_bru_base = NULL;
static int   g_bru_oscura = 0;   /* el último dibujo del ASIENTO fue una bruma oscura (lo consume bru_color) */
static LARGE_INTEGER g_bru_hz;
#define BRUV(x) (g_bru_base + ((DWORD)(x) - 0x400000))

/* la línea de la tabla que le toca a la hoja `h` de cNameCard, o NULL. Las filas de namecard.xml (0x481860(n), n en un byte)
 * dicen el ítem (+8) y la hoja de la sala (+0): con eso se arma UNA vez hoja → línea. Así el orden de las hojas no importa. */
static const SLOT_LINEA *g_bru_de_hoja[256];
static BYTE *g_bru_nc = NULL;
static int   g_bru_hojas = -1;

static const SLOT_LINEA *bru_linea(void *h)
{
    BYTE *nc = *(BYTE **)BRUV(0x93433C);
    if (!nc || !h) return NULL;
    void **ini = *(void ***)(nc + 0xC), **fin = *(void ***)(nc + 0x10);
    if (!ini || fin < ini) return NULL;
    int n = (int)(fin - ini);
    if (n > 256) n = 256;
    if (nc != g_bru_nc || n != g_bru_hojas) {
        int cuantas = 0;
        memset(g_bru_de_hoja, 0, sizeof g_bru_de_hoja);
        for (int i = 1; i < 256; i++) {
            BYTE *fila = ((F_BRU_FILA)BRUV(0x481860))(nc, i);
            const SLOT_LINEA *l = fila ? slots_buscar(SLOT_TARJETA, *(DWORD *)(fila + 8)) : NULL;
            if (l && fila[0] < n) { g_bru_de_hoja[fila[0]] = l; cuantas++; }
        }
        g_bru_nc = nc;
        g_bru_hojas = n;
        apuntar("  [bruma] %d tarjeta(s) de la tabla encontradas en namecard.xml (%d hojas)", cuantas, n);
    }
    for (int k = 0; k < n; k++)
        if (ini[k] == h) return g_bru_de_hoja[k];
    return NULL;
}

static void bru_mezclar(void *h, int x, int y, int primero, int zde, int n, int ms_vuelta, int banderas, int mezclar);

/* cuántos recortes tiene la hoja (lista de 0x50 B en [h+0x18 .. h+0x1C]) */
static int bru_cortes(void *h) { return (int)((*(DWORD *)((BYTE *)h + 0x1C) - *(DWORD *)((BYTE *)h + 0x18)) / 0x50); }

static void bru_pintar(void *h, int x, int y, int corte, int banderas, int asiento)
{
    F_BRU_DIBUJAR dib = (F_BRU_DIBUJAR)BRUV(0x683FB0);
    const SLOT_LINEA *l = bru_linea(h);
    if (asiento) g_bru_oscura = l && l->blanco;
    /* sus tandas: la sala desde el 1, la charla desde cuadros+1 y la mensajería BRU_N más adelante */
    int sala = corte == 1, otra = l && (corte == l->cuadros + 1 || corte == l->cuadros + BRU_N + 1);
    if (!l || (!sala && !otra) || bru_cortes(h) < l->cuadros + 2 * BRU_N + 1) {
        dib(h, x, y, corte, banderas);
        return;
    }
    if (!sala)
        bru_mezclar(h, x, y, corte, corte, BRU_N, l->ms, banderas, 1);
    else if (l->forma == SLOT_FLAMA)
        bru_mezclar(h, x + FLA_SALA_DX, y + FLA_SALA_DY, 1, 1, l->cuadros, l->ms, banderas, 0);
    else
        bru_mezclar(h, x + BRU_SALA_DX, y + BRU_SALA_DY, 1, 1, l->cuadros, l->ms, banderas, 1);
}

/* dibuja la tanda [primero .. primero+n) según la hora, el cuadro de ahora y (si `mezclar`) ENCIMA el siguiente con la
 * transparencia de lo que falta; la z, la del recorte `zde` (la que le puso el juego antes de llamar) */
static void bru_mezclar(void *h, int x, int y, int primero, int zde, int n, int ms_vuelta, int banderas, int mezclar)
{
    F_BRU_DIBUJAR dib = (F_BRU_DIBUJAR)BRUV(0x683FB0);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    long long ms = g_bru_hz.QuadPart ? (t.QuadPart * 1000 / g_bru_hz.QuadPart) : (long long)GetTickCount();
    int fase = (int)((ms % ms_vuelta) * n * 256 / ms_vuelta);      /* en 256avos de cuadro */
    int f = fase >> 8, resto = fase & 0xFF;
    int c1 = primero + f, c2 = primero + (f + 1) % n;
    float z = *(float *)(*(BYTE **)((BYTE *)h + 0x18) + zde * 0x50 + 0x10);
    F_BRU_Z pz = (F_BRU_Z)BRUV(0x683F60);
    F_BRU_COLOR col = (F_BRU_COLOR)BRUV(0x64E710);
    pz(h, c1, z);
    col(h, c1, 0xFFFFFFFF);
    dib(h, x, y, c1, banderas);
    if (mezclar && resto > 2) {
        pz(h, c2, z);
        col(h, c2, ((DWORD)resto << 24) | 0xFFFFFF);
        dib(h, x, y, c2, banderas);
    }
}

static void __fastcall bru_dibujar(void *h, void *nada, int x, int y, int corte, int banderas)
{
    (void)nada;
    bru_pintar(h, x, y, corte, banderas, 0);
}

static void __fastcall bru_dibujar_asiento(void *h, void *nada, int x, int y, int corte, int banderas)
{
    (void)nada;
    bru_pintar(h, x, y, corte, banderas, 1);
}

static DWORD __stdcall bru_color(DWORD crayon)
{
    DWORD c = ((F_BRU_CRAYON)BRUV(0x484E90))(crayon);
    if ((crayon & 0xFF) == 0 && g_bru_oscura) c = 0xFFFFFFFF;
    g_bru_oscura = 0;
    return c;
}

/* ── §2 · los Pack de Slot (el fondo del asiento) ── */
typedef void *(__attribute__((thiscall)) *F_SLM_FILA)(void *mgr, DWORD n);                                 /* 0x50F8C0 */
static const SLOT_LINEA *g_slm_linea = NULL;   /* la del marco que se acaba de buscar (la consume slm_dibujar) */
static const SLOT_LINEA *g_slm_puesto = NULL;  /* ★ 17-dic: el que se acaba de dibujar, y dónde (lo consume slm_licencia) */
static int g_slm_x, g_slm_y;
#define SLM_Z_PENACHO 0.5f                     /* la de la licencia: delante de la barra del título y detrás de las ventanas */

static void *__fastcall slm_fila(void *mgr, void *nada, DWORD n)
{
    (void)nada;
    BYTE *fila = (BYTE *)((F_SLM_FILA)BRUV(0x50F8C0))(mgr, n);
    g_slm_linea = fila ? slots_buscar(SLOT_ASIENTO, *(DWORD *)(fila + 4)) : NULL;
    return fila;
}

static void __fastcall slm_dibujar(void *h, void *nada, int x, int y, int corte, int banderas)
{
    (void)nada;
    const SLOT_LINEA *l = g_slm_linea;
    g_slm_linea = NULL;
    if (l && h && bru_cortes(h) > l->cuadros && corte >= 1 && corte <= l->cuadros) {
        bru_mezclar(h, x - l->asoma, y - l->asoma, 1, corte, l->cuadros, l->ms, banderas, 1);
        g_slm_puesto = l;
        g_slm_x = x;
        g_slm_y = y;
    } else
        ((F_BRU_DIBUJAR)BRUV(0x683FB0))(h, x, y, corte, banderas);
}

/* ★ 17-dic · EL ASIENTO DE LA SALA, además, con su PENACHO: la barra del título (hasta y = 40) se dibuja después y tapa lo que el
 *   fondo asoma por arriba. Si la hoja trae, detrás de sus cuadros, otros tantos recortes (la tira de arriba de cada uno: los
 *   mismos píxeles, sin más memoria), ésos van por delante de la barra. Las hojas sin ellos, como siempre. */
static void __fastcall slm_dibujar_asiento(void *h, void *nada, int x, int y, int corte, int banderas)
{
    const SLOT_LINEA *l = g_slm_linea;
    slm_dibujar(h, nada, x, y, corte, banderas);
    if (!l || g_slm_puesto != l || bru_cortes(h) <= 2 * l->cuadros) return;
    ((F_BRU_Z)BRUV(0x683F60))(h, 2 * l->cuadros, SLM_Z_PENACHO);
    bru_mezclar(h, x - l->asoma, y - l->asoma, l->cuadros + 1, 2 * l->cuadros, l->cuadros, l->ms, banderas, 1);
}

/* ★ 17-dic · LA LICENCIA (con su nivel) CORRIDA: algunos fondos tienen su lugar para ella (el Fénix, el pecho). En la sala
 *   cada asiento dibuja su fondo, su tarjeta y DESPUÉS la licencia en (x+0x4E, y+1) (0x598E82, licencias.c): si el fondo
 *   que se acaba de dibujar es el de ESE lugar y su línea lo pide, se corre. Se consume siempre: el asiento que sigue, o
 *   el mismo sin fondo, quedan como los de fábrica. `xy` = los dos números que se le pasan a 0x413B20. */
static void __cdecl slm_licencia(int *xy)
{
    const SLOT_LINEA *l = g_slm_puesto;
    g_slm_puesto = NULL;
    if (!l || xy[0] != g_slm_x + 0x4E || xy[1] != g_slm_y + 1) return;
    xy[0] += l->lic_x;
    xy[1] += l->lic_y;
}

/* el DIJE que se lleva puesto (0x598D89) va en (x+0x50, y+0x17), justo debajo de la licencia, y se dibuja antes: baja con ella */
static void __fastcall slm_dije(void *h, void *nada, int x, int y, int corte, int banderas)
{
    (void)nada;
    const SLOT_LINEA *l = g_slm_puesto;
    if (l && x == g_slm_x + 0x50 && y == g_slm_y + 0x17) { x += l->lic_x; y += l->lic_y; }
    ((F_BRU_DIBUJAR)BRUV(0x683FB0))(h, x, y, corte, banderas);
}

/* los `call` de una lista, a sus nuevos destinos: si alguno no es el esperado no se toca ninguno */
static int bru_mirar(const DWORD *va, const DWORD *dst, int n, const char *que)
{
    for (int i = 0; i < n; i++) {
        BYTE *c = BRUV(va[i]);
        if (c[0] != 0xE8 || (DWORD)(c + 5 + *(int *)(c + 1)) != (DWORD)BRUV(dst[i])) {
            apuntar("  [bruma] ⛔ %s: la llamada de 0x%06X no es la esperada: no se toca nada", que, va[i]);
            return 0;
        }
    }
    return 1;
}

/* `call destino` en va → `call nuevo`, con guarda */
static int bru_desviar(DWORD va, DWORD destino, void *nuevo, const char *que)
{
    BYTE esp[5] = { 0xE8 }, nue[5] = { 0xE8 };
    DWORD r1 = destino - (va + 5);
    DWORD r2 = (DWORD)nuevo - (DWORD)(BRUV(va) + 5);
    for (int i = 0; i < 4; i++) { esp[1 + i] = (BYTE)(r1 >> (8 * i)); nue[1 + i] = (BYTE)(r2 >> (8 * i)); }
    return escribir_bytes(va, esp, nue, 5, que);
}

/* ★ la TARJETA GRANDE de la sala de 12 (sala12_vista.c) estira el recorte de la sala a su barra (x, y, w, h). Con una
 *   flama / corazón (recorte de 142×76 con la línea adentro) quedaba chico y corrido (anonimo03, 23-oct: «el slot de id
 *   falla en el formato de 12 jugadores, la zona del mini char») ⇒ se estira para que la LÍNEA cubra la barra (el
 *   brillo asoma por fuera) y el recorte es el cuadro de la hora (sin mezcla, como en el asiento). 1 si lo cambió. */
static int bru_ajustar_grande(void *h, int *x, int *y, int *w, int *alto, int *corte)
{
    const SLOT_LINEA *l = g_bru_base ? bru_linea(h) : NULL;
    if (!l || l->forma != SLOT_FLAMA || *corte != 1 || bru_cortes(h) <= l->cuadros) return 0;
    float sx = *w / FLA_LINEA_W, sy = *alto / FLA_LINEA_H;
    *x -= (int)(FLA_LINEA_X * sx + 0.5f);
    *y -= (int)(FLA_LINEA_Y * sy + 0.5f);
    *w = (int)(FLA_CORTE_W * sx + 0.5f);
    *alto = (int)(FLA_CORTE_H * sy + 0.5f);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    long long ms = g_bru_hz.QuadPart ? (t.QuadPart * 1000 / g_bru_hz.QuadPart) : (long long)GetTickCount();
    *corte = 1 + (int)((ms % l->ms) * l->cuadros / l->ms);
    return 1;
}

/* ★ y las Brumas y TODOS los Pack de Slot en la tarjeta grande de la sala de 12 (anonimo03, 23-oct: «sólo se anima el set
 *   nuevo, el Mazino anterior no»): la tarjeta grande es nuestra y los dibuja directo (un cuadro / el contador de 4 de
 *   fábrica). Éstas le dicen qué par de cuadros mezclar a esta hora, como bru_mezclar. 1 si es nuestro. */
static void bru_par(int primero, int n, int ms_vuelta, int *c1, int *c2, int *resto)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    long long ms = g_bru_hz.QuadPart ? (t.QuadPart * 1000 / g_bru_hz.QuadPart) : (long long)GetTickCount();
    int fase = (int)((ms % ms_vuelta) * n * 256 / ms_vuelta);
    *c1 = primero + (fase >> 8);
    *c2 = primero + ((fase >> 8) + 1) % n;
    *resto = fase & 0xFF;
}

static int bru_par_tarjeta(void *h, int corte, int *c1, int *c2, int *resto)        /* una Bruma, recorte de la sala */
{
    const SLOT_LINEA *l = g_bru_base ? bru_linea(h) : NULL;
    if (!l || l->forma != SLOT_BRUMA || corte != 1 || bru_cortes(h) <= l->cuadros) return 0;
    bru_par(1, l->cuadros, l->ms, c1, c2, resto);
    return 1;
}

static int bru_par_marco(DWORD item, void *h, int *c1, int *c2, int *resto)        /* un Pack de Slot */
{
    const SLOT_LINEA *l = g_bru_base && h ? slots_buscar(SLOT_ASIENTO, item) : NULL;
    if (!l || bru_cortes(h) <= l->cuadros) return 0;
    bru_par(1, l->cuadros, l->ms, c1, c2, resto);
    return 1;
}

/* ★ y en la tarjeta grande de la sala de 12, donde el asiento va estirado: cuánto se corre, ya estirado */
static void bru_asoma_grande(DWORD item, void *h, int *x, int *y, int *w, int *alto)
{
    /* un fondo que asoma mucho (más de 8 px) no se aplasta dentro del recuadro: el asiento cubre el recuadro y lo que asoma, afuera */
    const SLOT_LINEA *l = g_bru_base && h ? slots_buscar(SLOT_ASIENTO, item) : NULL;
    if (!l || l->asoma <= 8 || bru_cortes(h) <= l->cuadros) return;
    float *tam = (float *)(*(BYTE **)((BYTE *)h + 0x18) + 0x50 + 0x14), sx = *w / 102.0f, sy = *alto / 95.0f;
    *x -= (int)(l->asoma * sx + 0.5f);
    *y -= (int)(l->asoma * sy + 0.5f);
    *w = (int)(tam[0] * sx + 0.5f);
    *alto = (int)(tam[1] * sy + 0.5f);
}

static void bru_licencia_grande(DWORD item, int w, int h, int *dx, int *dy)
{
    const SLOT_LINEA *l = g_bru_base ? slots_buscar(SLOT_ASIENTO, item) : NULL;
    *dx = l ? MulDiv(l->lic_x, w, 102) : 0;
    *dy = l ? MulDiv(l->lic_y, h, 95) : 0;
}

static void tarjeta_bruma_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    g_bru_base = (BYTE *)GetModuleHandleA(NULL);
    slots_cargar();
    if (!GetPrivateProfileIntA("bruma", "activo", 1, ini)) {
        apuntar("  [bruma] APAGADA ([bruma] activo=0): las brumas quedan quietas");
        return;
    }
    QueryPerformanceFrequency(&g_bru_hz);
    /* §2 primero (independiente): las 3 búsquedas y los 3 dibujos (de soltero) del marco del asiento */
    static const DWORD SLM_VA[6] = { 0x5AD730, 0x5ADB17, 0x598499, 0x5AD7F3, 0x5ADBF9, 0x59863F };
    static const DWORD SLM_DST[6] = { 0x50F8C0, 0x50F8C0, 0x50F8C0, 0x683FB0, 0x683FB0, 0x683FB0 };
    if (bru_mirar(SLM_VA, SLM_DST, 6, "Pack de Slot")) {
        int ok2 = 1;
        for (int i = 0; i < 6; i++)
            ok2 = ok2 && bru_desviar(SLM_VA[i], SLM_DST[i], i < 3 ? (void *)slm_fila : i == 5 ? (void *)slm_dibujar_asiento : (void *)slm_dibujar,
                                     i < 3 ? "Pack de Slot: búsqueda del marco" : "Pack de Slot: dibujo del marco");
        if (ok2) apuntar("  [bruma] ★ los Pack de Slot de la tabla se mueven");
        static const DWORD DIJE[1] = { 0x598D89 };
        if (ok2 && bru_mirar(DIJE, SLM_DST + 5, 1, "el dije")) bru_desviar(0x598D89, 0x683FB0, (void *)slm_dije, "el dije: baja con la licencia");
    }
    /* las brumas: los 6 se miran primero */
    static const DWORD DIB[4] = { 0x48196C, 0x4819F0, 0x481A70, 0x481BE5 };
    static const DWORD COL[2] = { 0x481C8B, 0x481CBC };
    static const DWORD DIB_DST[4] = { 0x683FB0, 0x683FB0, 0x683FB0, 0x683FB0 };
    static const DWORD COL_DST[2] = { 0x484E90, 0x484E90 };
    if (!bru_mirar(DIB, DIB_DST, 4, "bruma") || !bru_mirar(COL, COL_DST, 2, "bruma")) return;
    int ok = 1;
    for (int i = 0; i < 3; i++) ok &= bru_desviar(DIB[i], 0x683FB0, (void *)bru_dibujar, "bruma: dibujo de la tarjeta");
    ok &= bru_desviar(DIB[3], 0x683FB0, (void *)bru_dibujar_asiento, "bruma: dibujo del asiento");
    for (int i = 0; i < 2; i++) ok &= bru_desviar(COL[i], 0x484E90, (void *)bru_color, "bruma: color del apodo");
    if (ok) apuntar("  [bruma] ★ las tarjetas de la tabla se mueven y el apodo va en blanco sobre las oscuras");
}
