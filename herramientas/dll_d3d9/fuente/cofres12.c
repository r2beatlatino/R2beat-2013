/* cofres12.c — LOS 12 COFRES DEL COOPERATIVO DE 12 (03-dic-2026)
 *
 *   Eñeños: «que el modo cooperativo permita marcar 6 y 12 jugadores … los jugadores hicieron un bug para hacer que
 *   funcione, me dijeron que solamente no pagaba el cofre» · «rediseñar el cartel de resultado, como hicimos con el de
 *   12 … con 12 cofres … o lo que sea más barato».
 *
 *   Por qué no pagaba: el aplicador de premios del cliente (0x57D140) sólo suma si la caja es SUYA (0x57ABD0: la caja
 *   existe en la lista de la pantalla y su dueño == mi asiento), y la lista tiene 6 cajas. Con 12 corredores, del 7.º
 *   en adelante no queda caja ⇒ en su pantalla no cobra nada (documentacion/GORILA_CAJAS_DE_PREMIO.md §1).
 *
 *   Lo más barato y de fábrica: la pantalla arma sus cajas en 0x57DFC0 con un ciclo de 6 (`cmp esi,6` en 0x57E1EB) y
 *   cada caja es un modelo 3D puesto en una grilla de 3×2 que sale de una tabla de la pila (x −220 / 0 / 220,
 *   y 40 / −80; [esp+esi*8+0x48/+0x4C]). El resto (el clic, el dueño, el premio, el pago) recorre la LISTA, sea del
 *   largo que sea. ⇒ En la sala de 12 (g_gr_sala == 12) el ciclo va hasta 12 y las posiciones salen de una tabla
 *   nuestra (4 × 3 por defecto, [cofres12] en el ini para acomodarla sin compilar). En la de 6, todo de fábrica.
 *
 *   ★ Y LOS DATOS DEL GORILA: 0x568118 elige la fila de npcitemtable/itemappear por la cantidad de jugadores, y sólo
 *   las hay para 6/5/4/3 (`cmp al,6 · jne` …): con 12 no cargaba ninguna. El `jne` de 0x56812D pasa a `jb` ⇒ 6 o más
 *   usan la fila de 6 (la más parecida). Con 3..6, igual que siempre.
 *
 *   ⚠ La guarda: los sitios con sus bytes de fábrica; si uno no calza, no se toca nada (el del gorila va aparte).
 */
#define CF12V(x) (g_cf12_base + ((DWORD)(x) - 0x400000))

static BYTE *g_cf12_base = NULL;
static float g_cf12_pos[12][2];                 /* x, y de cada caja en la sala de 12 */
static DWORD g_cf12_n = 6;                       /* cuántas cajas arma la pantalla AHORA (lo pone la cueva) */
static int g_cf12_avisado = 0;

/* lo llama la cueva al principio de cada caja (esi = la caja): ¿sala de 12? → 12 y nuestra tabla */
static int g_cf12_cajas12 = 0;                 /* [cofres12] cajas12 (1 de fábrica desde el 04-dic): las 12 cajas */
static int __cdecl cf12_doce(int caja)
{
    /* ⛔ 03-dic, medido: la pantalla de fábrica NO es sólo la lista — 6 retratos arriba, los números 1..6 en lugares
     *   fijos y arreglos internos de 6: con 12 cajas se veía rota y el cliente se cayó (0x57D08B: la tabla de 6 teclas
     *   leída hasta la 12.ª). ★ 04-dic: la pantalla de 12 (más abajo, cf_r_* / cf_u_*) cambia esa geometría. */
    int doce = g_gr_sala == 12 && g_cf12_cajas12;
    if (g_gr_sala == 12) g_k12_cofres_de = g_gr_carreras;
    g_cf12_n = doce ? 12 : 6;
    if (doce && caja == 0 && g_cf12_avisado++ < 20)
        apuntar("  [cofres12] la pantalla de premios del cooperativo de 12: 12 cajas (grilla nuestra)");
    return doce;
}

/* ★ 03-dic · EL GORILA CON 12 (Eñeños: «la distancia del mono se ve 0 para el que está cerca» · «los ataques del mono no
 *   les llegan a los 12»). Medido en el exe (_trabajo/duo/_re_coop/gorila):
 *     · 0x54D890 distancia(asiento) empieza con `cmp dl,6 · jb · xor eax,eax · ret`: del 7.º en adelante, 0 m — y esa
 *       distancia decide también cuánto pega cada ataque (0x571D00) y la música de tensión. → `cmp dl,12`.
 *     · los ataques los decide el ANFITRIÓN (0x569710): la máscara de víctimas (0x5683F0) se arma en un BYTE (`mov al,1 ·
 *       shl al,cl · or bl,al`: del 9.º en adelante no entran), viaja en el FF4E 0x26 como A = máscara<<16 | tipo (el server
 *       releva el u32 entero), se guarda en [gorila+0x224] como byte y se recorre hasta 6 (0x56CFC5). → la máscara de 16
 *       bits de punta a punta (bts en vez de shl de 8; movzx de word; mov word en +0x224, el +0x225 no lo usa nadie) y el
 *       recorrido hasta 12. ⚠ Todos los clientes con esta dll: uno viejo lee los 8 de abajo (como hoy).
 *     · las tablas por cantidad de jugadores (6/5/4/3): 0x56CA8E fila de 6 con 6 o más (como 0x56812B); 0x56C916 el
 *       puesto (0..11) se escala a 0..5 dentro de la fila de 6 (el puesto 11 caía en la fila de 5). */
static int g_gor12_hechos = 0;
static void gor12_pisar(DWORD va, const BYTE *fab, int n, const BYTE *nuevo, const char *que)
{
    DWORD viejo;
    if (memcmp(CF12V(va), fab, n)) { apuntar("  [cofres12] ⚠ gorila: 0x%06X (%s) no es el de fábrica", va, que); return; }
    VirtualProtect(CF12V(va), n, PAGE_EXECUTE_READWRITE, &viejo);
    CopyMemory(CF12V(va), nuevo, n);
    VirtualProtect(CF12V(va), n, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), CF12V(va), n);
    g_gor12_hechos++;
}

/* ★ 04-dic · EL POLVO DEL GORILA EN LA PISTA ANCHA (Eñeños: «el polvo no cubre nuestro lugar»). Leído
 *   (_re_coop/gorila/GRITO_Y_POLVO_12.md §2): el polvo (0x1D / 0x20, «아이템-고릴라모래» 0x87C2F4) es LOCAL (sólo lo crea la
 *   víctima, 0x52F600) y se pone SIEMPRE en el medio de la pista (pos[0] = 0, 0x52F86E/0x52F8AD); su ancho es el del
 *   asset (girilla_sand_all.pfx, ~6 carriles). En la de 12 ANCHA (12 carriles de 223,5) tapaba sólo los del medio.
 *   ⇒ En el `call 0x52F360` común (0x52F8FD) el polvo se corre hacia MI carril, sin salirse de la pista (límite
 *   ±(carriles·paso/2 − medio ancho de la nube)). En la de 6 y en la de 12 apretada el límite es 0: igual que siempre. */
typedef void (TCK *F_PV_CREAR)(void *fx, const char *nombre, int asiento, float *pos, float *rot, int a5);  /* ret 0x14 */
static float g_pv_medio = 670.5f;                 /* [cofres12] polvo_medio: medio ancho que tapa la nube */
static int pv_es_polvo(const char *n)
{
    const char *m = (const char *)CF12V(0x87C2F4);
    while (*n && *n == *m) { n++; m++; }
    return *n == *m;
}
static void TCK pv_crear(void *fx, const char *nombre, int asiento, float *pos, float *rot, int a5)
{
    if (g_gr_puesto > 6 && pos && pos[0] == 0.0f && nombre && pv_es_polvo(nombre)) {
        double lim = g_gr_puesto * g_gr_paso / 2.0 - g_pv_medio;
        if (lim > 0.0) {
            double x = ((BYTE)asiento - g_gr_mitad + 0.5) * g_gr_paso;     /* = 0x501690: mi carril */
            if (x < -lim) x = -lim;
            if (x > lim) x = lim;
            pos[0] = (float)x;
            static int avisos = 0;
            if (avisos++ < 6) apuntar("  [cofres12] el polvo del gorila hacia mi carril: asiento %d → x %d (límite %d)",
                                      (BYTE)asiento, (int)x, (int)lim);
        }
    }
    ((F_PV_CREAR)(void *)CF12V(0x52F360))(fx, nombre, asiento, pos, rot, a5);
}

static void gorila12_iniciar(void)
{
    static const BYTE f1[3] = { 0x80, 0xFA, 0x06 }, n1[3] = { 0x80, 0xFA, 0x0C };                 /* distancia */
    static const BYTE f2[2] = { 0x32, 0xDB }, n2[2] = { 0x33, 0xDB };                             /* xor ebx,ebx */
    static const BYTE f3[10] = { 0x8A, 0x0C, 0x32, 0xB0, 0x01, 0xD2, 0xE0, 0x46, 0x0A, 0xD8 };
    static const BYTE n3[10] = { 0x0F, 0xB6, 0x0C, 0x32, 0x0F, 0xAB, 0xCB, 0x46, 0x90, 0x90 };   /* movzx ecx · bts ebx,ecx */
    static const BYTE f4[2] = { 0x8A, 0xC3 }, n4[2] = { 0x8B, 0xC3 };                             /* mov eax,ebx */
    static const BYTE f5[3] = { 0x0F, 0xB6, 0xF0 }, n5[3] = { 0x0F, 0xB7, 0xF0 };                 /* movzx esi,ax */
    static const BYTE f6[7] = { 0x0F, 0xB6, 0x96, 0x24, 0x02, 0x00, 0x00 }, n6[7] = { 0x0F, 0xB7, 0x96, 0x24, 0x02, 0x00, 0x00 };
    static const BYTE f7[5] = { 0x0F, 0xB6, 0x44, 0x24, 0x34 }, n7[5] = { 0x0F, 0xB7, 0x44, 0x24, 0x34 };
    static const BYTE f8[2] = { 0x3C, 0x06 }, n8[2] = { 0x3C, 0x0C };                             /* el recorrido: 12 */
    static const BYTE f9[2] = { 0x3C, 0x06 }, n9a[1] = { 0x72 };
    gor12_pisar(0x54D894, f1, 3, n1, "la distancia");
    gor12_pisar(0x568551, f2, 2, n2, "la máscara: el cero");
    gor12_pisar(0x568566, f3, 10, n3, "la máscara: el bit");
    gor12_pisar(0x5685D0, f4, 2, n4, "la máscara: el retorno");
    gor12_pisar(0x569765, f5, 3, n5, "la máscara: al paquete");
    gor12_pisar(0x5679FA, f6, 7, n6, "la máscara: de +0x224");
    gor12_pisar(0x56CEF0, f7, 5, n7, "la máscara: al recorrido");
    gor12_pisar(0x56CFC5, f8, 2, n8, "el recorrido hasta 12");
    if (!memcmp(CF12V(0x56CA8E), f9, 2) && CF12V(0x56CA90)[0] == 0x75) {
        static const BYTE f10[1] = { 0x75 };
        gor12_pisar(0x56CA90, f10, 1, n9a, "la fila de la tabla: 6 o más");
    }
    {   /* el polvo hacia mi carril: 0x52F8FD call 0x52F360 → pv_crear (guardas: el sitio y los dos pos[0] = 0) */
        static const BYTE f_call[5] = { 0xE8, 0x5E, 0xFA, 0xFF, 0xFF }, f_cero[4] = { 0xD9, 0xEE, 0xD9, 0x1F };
        if (!memcmp(CF12V(0x52F86E), f_cero, 4) && !memcmp(CF12V(0x52F8AD), f_cero, 2)) {
            BYTE n[5] = { 0xE8 };
            *(int *)(n + 1) = (int)((DWORD)pv_crear - ((DWORD)CF12V(0x52F8FD) + 5));
            gor12_pisar(0x52F8FD, f_call, 5, n, "el polvo hacia mi carril");
        } else
            apuntar("  [cofres12] ⚠ el polvo (0x52F86E/0x52F8AD) no es el esperado: queda en el medio");
    }
    BYTE *k = (BYTE *)VirtualAlloc(NULL, 96, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!k) return;
    {   /* 0x568678 (6 B): mov byte [esi+0x224],bl → mov word [esi+0x224],bx · jmp 0x56867E */
        static const BYTE f[6] = { 0x88, 0x9E, 0x24, 0x02, 0x00, 0x00 };
        int i = 0;
        k[i++] = 0x66; k[i++] = 0x89; k[i++] = 0x9E; *(DWORD *)(k + i) = 0x224; i += 4;
        k[i++] = 0xE9; *(int *)(k + i) = (int)((DWORD)CF12V(0x56867E) - (DWORD)(k + i + 4)); i += 4;
        BYTE p[6] = { 0xE9, 0, 0, 0, 0, 0x90 };
        *(int *)(p + 1) = (int)((DWORD)k - ((DWORD)CF12V(0x568678) + 5));
        gor12_pisar(0x568678, f, 6, p, "la máscara: a +0x224 (word)");
    }
    {   /* 0x56C916 (9 B): cmp al,6 · jne 0x56C91F · movzx ecx,bl · jmp 0x56C953  →  con 6 o más: el puesto escalado a
         *   0..5 (puesto × 6 / cantidad) en la fila de 6; con menos, el camino de 5/4/3 de siempre */
        static const BYTE f[9] = { 0x3C, 0x06, 0x75, 0x05, 0x0F, 0xB6, 0xCB, 0xEB, 0x34 };
        BYTE *c = k + 32;
        int i = 0, a_menos, a_fin;
        c[i++] = 0x3C; c[i++] = 0x06;                                   /* cmp al,6 */
        c[i++] = 0x72; a_menos = i++;                                   /* jb menos */
        c[i++] = 0x0F; c[i++] = 0xB6; c[i++] = 0xCB;                    /* movzx ecx,bl */
        c[i++] = 0x74; a_fin = i++;                                     /* je fin (6: como siempre) */
        c[i++] = 0x52; c[i++] = 0x50;                                   /* push edx · push eax */
        c[i++] = 0x6B; c[i++] = 0xC1; c[i++] = 0x06;                    /* imul eax,ecx,6 */
        c[i++] = 0x0F; c[i++] = 0xB6; c[i++] = 0x0C; c[i++] = 0x24;     /* movzx ecx,byte [esp] (la cantidad) */
        c[i++] = 0x33; c[i++] = 0xD2;                                   /* xor edx,edx */
        c[i++] = 0xF7; c[i++] = 0xF1;                                   /* div ecx */
        c[i++] = 0x8B; c[i++] = 0xC8;                                   /* mov ecx,eax */
        c[i++] = 0x58; c[i++] = 0x5A;                                   /* pop eax · pop edx */
        c[a_fin] = (BYTE)(i - (a_fin + 1));
        c[i++] = 0xE9; *(int *)(c + i) = (int)((DWORD)CF12V(0x56C953) - (DWORD)(c + i + 4)); i += 4;
        c[a_menos] = (BYTE)(i - (a_menos + 1));
        c[i++] = 0xE9; *(int *)(c + i) = (int)((DWORD)CF12V(0x56C91F) - (DWORD)(c + i + 4)); i += 4;
        BYTE p[9] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90 };
        *(int *)(p + 1) = (int)((DWORD)c - ((DWORD)CF12V(0x56C916) + 5));
        gor12_pisar(0x56C916, f, 9, p, "la tabla por puesto: escalado");
    }
    apuntar("  [cofres12] ★ el gorila con 12: distancia, máscara de víctimas de 16 bits, tablas por cantidad y polvo (%d de 12)",
            g_gor12_hechos);
}

/* ═══════════════════════════════════════════════════════════════════════════════════════════════════════════════════
 * ★ 04-dic · LA PANTALLA DE 12 COFRES (Eñeños eligió la «pantalla nueva de 12 cofres»; maqueta aprobada:
 *   _trabajo/duo/_re_coop/cofres/maqueta_cofres12b.png). El mapa de la de fábrica: MAPA_PANTALLA.md, y lo medido cuadro
 *   a cuadro: ANIMACION_NATIVA.md (los dos en esa carpeta).
 *
 *   La de fábrica (cResultGroupTeam, [0x9D4384]) tiene el CEREBRO de N (datos, turnos, red, pago, tiempos, sonidos,
 *   cajas 3D) y la CARA de 6 (dónde se dibuja cada cosa). ⇒ Se queda todo lo de fábrica y en la sala de 12 (la pantalla
 *   con más de 6 cajas) se cambian SÓLO las funciones con geometría:
 *     · el render 0x57C9F0 llama a 7 de dibujo: sus `call` van a las nuestras (cf_r_*), que en la de 6 llaman a la de
 *       fábrica. Las piezas son los MISMOS cuadros de fábrica, achicados (0x64DB90 cambia el tamaño de un cuadro: lo
 *       usa el juego para sus números) — y del 7.º al 12.º, las insignias y las teclas de nuestra hoja (cofres12.tga).
 *     · el update: 0x57CEE0 (elegir con teclado/mouse: 12 teclas y la grilla de 2×6 — ⛔ el cuelgue de 0x57D08B era su
 *       tabla de 6 teclas leída hasta la 12.ª) y 0x579C20 (a qué columna vuela cada cofre: 2 bandas de 6).
 *     · y 0x57DFC0 (arriba): las 12 cajas en 2×6.
 *   Lo que se ve: 2 filas de 6 retratos (en el orden de la fila del FF28 = el de los turnos), 2×6 cofres con su tecla
 *   1..12, y el revelado en 2 bandas de 6 columnas (la de arriba es de la fila de arriba). Cabe en el panel de fábrica
 *   (682×523): hay modo 800×600.
 * ═══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */
#include "cofres12_datos.h"

typedef void  (TCK *F_CF_DIB)(void *img, int x, int y, int n, int f);                    /* 0x683FB0, ret 0x10 */
typedef void  (TCK *F_CF_POS)(void *img, int n, int x, int y);                           /* 0x64D990 */
typedef void  (TCK *F_CF_TAM)(void *img, int n, int w, int h);                           /* 0x64DB90 */
typedef void  (TCK *F_CF_COL)(void *img, int n, DWORD argb);                             /* 0x64E710 */
typedef void  (TCK *F_CF_Z)(void *img, int n, float z);                                  /* 0x64DB30 */
typedef void  (TCK *F_CF_ALFA)(void *img, int n, int alfa);                              /* 0x64E9B0 */
typedef void  (TCK *F_CF_DRAW)(void *img, int n, int f);                                 /* 0x64EE40 */
typedef int   (TCK *F_CF_REC)(void *img, float x, float y, int u, int v, int w, int h, float z);  /* 0x64EC40 */
typedef void *(TCK *F_CF_CREAR)(void *img);                                              /* 0x64E560 */
typedef int   (TCK *F_CF_CARGAR)(void *img, const char *ruta, const char *pref);          /* 0x64E1E0 */
typedef void  (__cdecl *F_CF_TXT)(void *mgr, int x, int y, int color, int a, int b, int c, const char *s); /* 0x63AA70 */
typedef int   (TCK *F_CF_NUM)(void *padre, void *img, int x, int y, int w, int h, int valor, int base, int alin,
                              int alfa);                                                 /* 0x575860, ret 0x24 */
typedef int   (TCK *F_CF_COLDE)(void *padre, int slot);                                  /* 0x575E70 */
typedef void  (TCK *F_CF_MONEDA)(void *p, int x, int y, int a, int alfa, float esc, int anc);   /* 0x64F240 */
typedef void  (TCK *F_CF_T)(void *t);                                                    /* las de la pantalla */
typedef void  (TCK *F_CF_PJ)(void *pj, float esc);                                       /* 0x500E80 */
typedef void  (TCK *F_CF_ELEGIR)(void *t, int slot, int caja);                           /* 0x5799F0 */
typedef BYTE  (TCK *F_CF_AUTO)(void *t);                                                 /* 0x57CB60 */
typedef BYTE  (__cdecl *F_CF_ENCIMA)(int x, int y, int w, int h);                        /* 0x409780 */
typedef void  (TCK *F_CF_SON)(void *s, int id);                                          /* 0x40B800 */
typedef BYTE *(TCK *F_CF_MOD)(void *mgr, int id);                                        /* 0x413000 */
typedef void  (TCK *F_CF_MODDIB)(void *r, void *m, int a, int b, int c);                 /* 0x637D10 */
typedef void *(TCK *F_CF_V0)(void *o);                                                   /* el envoltorio del device */
typedef void  (TCK *F_CF_V4)(void *o, float a, float b, float c, float d);
typedef void  (TCK *F_CF_V3)(void *o, float a, float b, float c);
typedef long  (__stdcall *F_CF_VP)(void *dev, const void *vp);                           /* SetViewport (vt 47) */

#define CFV(x) ((void *)CF12V(x))
#define CF_F(a) (*(float *)CF12V(a))
#define CF_D(a) (*(double *)CF12V(a))

/* ── la geometría de la de 12 (relativa al panel: X0 = [t+0x80], Y0 = [t+0x84]) ── */
#define CF_COL_X(c)   (23 + 107 * (c))                     /* las 6 columnas (las de fábrica: 23 + 107·i) */
#define CF_COL_W      101
#define CF_CARTA_Y(r) (110 + 84 * (r))                     /* los retratos: 2 filas */
#define CF_CARTA_H    80
#define CF_CARA_H     52                                   /* la cara: entre la insignia y la placa */
#define CF_PLACA_Y    54                                   /* la placa del nombre, dentro de la carta */
#define CF_PLACA_H    26
#define CF_CELDA_Y(r) (280 + 116 * (r))                    /* los cofres para elegir: 2×6 */
#define CF_CELDA_H    110
#define CF_BANDA_Y(b) (294 + 112 * (b))                    /* el revelado: 2 bandas de 6 columnas */
#define CF_BANDA_H    108
#define CF_CENTRO_X   346.0f                               /* (x 3D 0 = X0+346 · y 3D 0 = Y0+373.5, medido con las de fábrica) */
#define CF_CENTRO_Y   373.5f
#define CF_ESC_ELEGIR 0.5f                                 /* el tamaño de los cofres 3D (fábrica 1.0 → 0.6) */
#define CF_ESC_FIN    0.45f

static int   g_cf12_doce12 = 0;                            /* [cofres12] cajas12: la pantalla de 12 */
static int   g_cf12_cara_zoom = 150;                       /* % que se aleja la cámara de la cara (la carta es más baja) */
static void *g_cf_real[8];                                 /* las de fábrica (por sitio) */
static BYTE *g_cf_tramp_elegir = NULL, *g_cf_tramp_destinos = NULL;
static BYTE  g_cf_hoja[0x100];                             /* cofres12.tga (insignias 7P..12P y teclas 7..12) */
static int   g_cf_hoja_ok = 0;                             /* 0 sin cargar · 1 lista · -1 no está el pak */
static int   g_cf_k_insig[6], g_cf_k_tecla[6];
static void *g_cf_reg_s2 = NULL, *g_cf_reg_s3 = NULL;      /* los recortes que agregamos a las hojas de fábrica */
static int   g_cf_reg_n2 = -1, g_cf_reg_n3 = -1;
static int   g_cf_k_clara[3], g_cf_k_oscura[3], g_cf_k_mia[3];
static int   g_cf_avisos = 0;

static int cf_n(BYTE *t) { return (int)((*(DWORD *)(t + 0x70) - *(DWORD *)(t + 0x6C)) / 0x68); }
static int cf_es12(BYTE *t) { return g_cf12_doce12 && t && cf_n(t) > 6; }
static BYTE *cf_caja(BYTE *t, int i) { return *(BYTE **)(t + 0x6C) + i * 0x68; }
static BYTE *cf_padre(BYTE *t) { return *(BYTE **)(t + 0x108); }
static int cf_njug(BYTE *t)
{
    BYTE *p = cf_padre(t);
    return (int)((*(DWORD *)(p + 0x90) - *(DWORD *)(p + 0x8C)) / 0xA8);
}
static BYTE *cf_fila(BYTE *t, int i) { return *(BYTE **)(cf_padre(t) + 0x8C) + i * 0xA8; }
static const char *cf_str(BYTE *datos, DWORD cap) { return cap >= 0x10 ? *(const char **)datos : (const char *)datos; }
static int cf_yo(void) { BYTE *u = *(BYTE **)CF12V(0x931660); return u ? u[0x40] : 0xFF; }
static int cf_ncuadros(void *img) { BYTE *i = (BYTE *)img; return i ? (int)((*(DWORD *)(i + 0x1C) - *(DWORD *)(i + 0x18)) / 0x50) : 0; }
static int cf_col(BYTE *t, int slot) { return ((F_CF_COLDE)CFV(0x575E70))(cf_padre(t), slot); }

/* un cuadro de una hoja en (x, y), a w×h (0 = su tamaño) y con alfa (-1 = el que tenga): lo deja como estaba */
static void cf_dib(void *img, int n, int x, int y, int w, int h, int alfa)
{
    if (!img || n < 0 || n >= cf_ncuadros(img)) return;
    BYTE *f = *(BYTE **)((BYTE *)img + 0x18) + n * 0x50;
    float ow = *(float *)(f + 0x14), oh = *(float *)(f + 0x18);
    DWORD oc = *(DWORD *)(f + 0x30);
    if (w > 0) ((F_CF_TAM)CFV(0x64DB90))(img, n, w, h);
    ((F_CF_POS)CFV(0x64D990))(img, n, x, y);
    if (alfa >= 0) ((F_CF_COL)CFV(0x64E710))(img, n, ((DWORD)(alfa & 0xFF) << 24) | 0xFFFFFF);
    ((F_CF_DRAW)CFV(0x64EE40))(img, n, 0);
    if (w > 0) ((F_CF_TAM)CFV(0x64DB90))(img, n, (int)ow, (int)oh);
    if (alfa >= 0) ((F_CF_COL)CFV(0x64E710))(img, n, oc);
}
static void cf_z(void *img, int n, DWORD va) { ((F_CF_Z)CFV(0x64DB30))(img, n, CF_F(va)); }

/* tres recortes (izquierda · medio estirable · derecha) para achicar a lo ancho sin aplastar las esquinas */
static void cf_tres(void *img, int *k, int x, int y, int w, int h, int borde, int alfa)
{
    int b = borde * h / 110 > borde ? borde : borde * h / 110;
    if (b < 6) b = 6;
    cf_dib(img, k[0], x, y, b, h, alfa);
    cf_dib(img, k[1], x + b, y, w - 2 * b, h, alfa);
    cf_dib(img, k[2], x + w - b, y, b, h, alfa);
}
static float cf_zde(void *img, int n)          /* la profundidad (+0x10) que tiene un cuadro de fábrica */
{
    if (!img || n >= cf_ncuadros(img)) return 0.1f;
    return *(float *)(*(BYTE **)((BYTE *)img + 0x18) + n * 0x50 + 0x10);
}
static void cf_hoja(void);
static void cf_registrar(BYTE *t)
{
    F_CF_REC rec = (F_CF_REC)CFV(0x64EC40);
    void *s2 = *(void **)t, *s3 = *(void **)(t + 4);
    if (s2 && (s2 != g_cf_reg_s2 || cf_ncuadros(s2) != g_cf_reg_n2)) {
        /* el corte 0x11 (clara, 207×107 en 7,397) y el 0x12 (oscura, 209×109 en 223,396) de groupracing_result_02
         *   ⛔ con la PROFUNDIDAD del cuadro de fábrica (+0x10): con 0.1 las celdas tapaban a los cofres 3D (medido) */
        float z = cf_zde(s2, 0x11);
        g_cf_k_clara[0] = rec(s2, 0, 0, 7, 397, 24, 107, z);
        g_cf_k_clara[1] = rec(s2, 0, 0, 31, 397, 159, 107, z);
        g_cf_k_clara[2] = rec(s2, 0, 0, 190, 397, 24, 107, z);
        z = cf_zde(s2, 0x12);
        g_cf_k_oscura[0] = rec(s2, 0, 0, 223, 396, 24, 109, z);
        g_cf_k_oscura[1] = rec(s2, 0, 0, 247, 396, 161, 109, z);
        g_cf_k_oscura[2] = rec(s2, 0, 0, 408, 396, 24, 109, z);
        g_cf_reg_s2 = s2;
        g_cf_reg_n2 = cf_ncuadros(s2);
    }
    if (s3 && (s3 != g_cf_reg_s3 || cf_ncuadros(s3) != g_cf_reg_n3)) {
        /* el marco «es mía» (corte 1 de groupracing_result_03: 220×121 en 2,2) */
        float z = cf_zde(s3, 1);
        g_cf_k_mia[0] = rec(s3, 0, 0, 2, 2, 26, 121, z);
        g_cf_k_mia[1] = rec(s3, 0, 0, 28, 2, 168, 121, z);
        g_cf_k_mia[2] = rec(s3, 0, 0, 196, 2, 26, 121, z);
        g_cf_reg_s3 = s3;
        g_cf_reg_n3 = cf_ncuadros(s3);
    }
    cf_hoja();
}
static int g_cf_k_mg[2];
static void cf_hoja(void)
{
    F_CF_REC rec = (F_CF_REC)CFV(0x64EC40);
    if (g_cf_hoja_ok == 0) {
        g_cf_hoja_ok = -1;
        ((F_CF_CREAR)CFV(0x64E560))(g_cf_hoja);
        if (!((F_CF_CARGAR)CFV(0x64E1E0))(g_cf_hoja, CF12_HOJA_TGA, NULL)) {
            apuntar("  [cofres12] ⛔ no encontré %s (¿falta rnr_ui_cofres12.pak?): del 7.º al 12.º, insignias y teclas de 1..6",
                    CF12_HOJA_TGA);
            return;
        }
        for (int i = 0; i < 6; i++) {
            g_cf_k_insig[i] = rec(g_cf_hoja, 0, 0, CF12_INSIG[i][0], CF12_INSIG[i][1], CF12_INSIG[i][2], CF12_INSIG[i][3], 0.1f);
            g_cf_k_tecla[i] = rec(g_cf_hoja, 0, 0, CF12_TECLA[i][0], CF12_TECLA[i][1], CF12_TECLA[i][2], CF12_TECLA[i][3], 0.1f);
        }
        for (int i = 0; i < 2; i++)
            g_cf_k_mg[i] = rec(g_cf_hoja, 0, 0, CF12_MG[i][0], CF12_MG[i][1], CF12_MG[i][2], CF12_MG[i][3], 0.1f);
        g_cf_hoja_ok = 1;
    }
}
/* la insignia «nP» del asiento: 1..6 de fábrica (cuadro 0x17+s de result_02), 7..12 de nuestra hoja */
static void cf_insignia(BYTE *t, int slot, int x, int y, int w, int h)
{
    if (slot < 6 || g_cf_hoja_ok != 1) {
        cf_z(*(void **)t, 0x17 + slot % 6, 0x87495C);
        cf_dib(*(void **)t, 0x17 + slot % 6, x, y, w, h, -1);
    } else
        cf_dib(g_cf_hoja, g_cf_k_insig[slot - 6], x, y, w, h, -1);
}
static void cf_texto(int x, int y, const char *s)
{
    if (s && *s) ((F_CF_TXT)CFV(0x63AA70))(*(void **)CF12V(0x93149C), x, y, -1, 0, 0, 0, s);
}
static void *cf_dev(void) { void *o = *(void **)CF12V(0x931498); return ((F_CF_V0)(*(void ***)o)[0x58 / 4])(o); }
static void cf_viewport(const DWORD *vp) { void *d = cf_dev(); ((F_CF_VP)(*(void ***)d)[47])(d, vp); }

/* ── el fondo, el título y las CARTAS (retrato vacío, insignia, placa con el nombre) — reemplaza 0x57B0F0 ── */
static void TCK cf_r_fondo(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_real[0])(t); return; }
    cf_registrar(t);
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84);
    void *S2 = *(void **)t, *S3 = *(void **)(t + 4), *S4 = *(void **)(t + 8);
    F_CF_DIB dib = (F_CF_DIB)CFV(0x683FB0);
    /* el tamaño de los cofres 3D (el deslizamiento va de +0x118 a +0x11C; +0x114 es el de ahora) */
    *(float *)(t + 0x118) = CF_ESC_ELEGIR;
    *(float *)(t + 0x11C) = CF_ESC_FIN;
    if (t[0x5C] < 2) *(float *)(t + 0x114) = CF_ESC_ELEGIR;
    /* el panel (5 piezas) y el rótulo de arriba: como 0x57B0F0 */
    dib(S3, X0, Y0, 2, 0);
    dib(S4, X0 + 0x1FE, Y0, 1, 0);
    dib(S4, X0, Y0 + 0x15C, 3, 0);
    dib(S4, X0 + 0x1FE, Y0 + 0x15C, 2, 0);
    dib(S3, X0, Y0 + 0x1EA, 3, 0);
    cf_z(S2, 6, 0x8747D0);
    dib(S2, X0 + 0x3A, Y0 + 0x56, 6, 0);
    ((F_CF_T)CFV(0x5797E0))(t);
    /* las 12 cartas (como 0x57AEF0, en 2 filas y más bajas) */
    int n = cf_njug(t);
    for (int i = 0; i < 12; i++) {
        int x = X0 + CF_COL_X(i % 6), y = Y0 + CF_CARTA_Y(i / 6);
        cf_dib(S2, 0x10, x, y, CF_COL_W, CF_CARTA_H, -1);
        if (i >= n) continue;
        BYTE *f = cf_fila(t, i);
        int s = f[0];
        cf_insignia(t, s, x, y, 24, 26);
        cf_z(S2, 0x1D + s % 6, 0x87495C);
        cf_dib(S2, 0x1D + s % 6, x, y + CF_PLACA_Y, CF_COL_W, CF_PLACA_H, -1);
        cf_texto(x + 0x34, y + CF_PLACA_Y + 6, cf_str(f + 0x34, *(DWORD *)(f + 0x48)));
    }
}

/* ── los cofres para elegir: 2×6 celdas — reemplaza 0x57ACB0 ── */
static void TCK cf_r_celdas(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_real[1])(t); return; }
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84), yo = cf_yo();
    void *S2 = *(void **)t, *S3 = *(void **)(t + 4);
    int n = cf_n(t);
    for (int i = 0; i < n && i < 12; i++) {
        BYTE *c = cf_caja(t, i);
        int x = X0 + CF_COL_X(i % 6), y = Y0 + CF_CELDA_Y(i / 6);
        if (*(DWORD *)(c + 0x14) == 0) {                                      /* sin dueño: la oscura */
            cf_tres(S2, g_cf_k_oscura, x, y, CF_COL_W, CF_CELDA_H, 24, -1);
            continue;
        }
        int o = c[0x1C];
        cf_tres(S2, g_cf_k_clara, x, y, CF_COL_W, CF_CELDA_H, 24, -1);
        cf_insignia(t, o, x - 4, y - 9, 24, 26);                          /* (después de la celda: si no, la tapa) */
        cf_z(S2, 0x23 + o % 6, 0x87495C);
        cf_dib(S2, 0x23 + o % 6, x + 3, y + CF_CELDA_H - 27, CF_COL_W - 6, 22, -1);
        cf_texto(x + 0x32, y + CF_CELDA_H - 23, cf_str(c + 4, *(DWORD *)(c + 0x18)));
        if (o == yo) cf_tres(S3, g_cf_k_mia, x - 4, y - 4, CF_COL_W + 8, CF_CELDA_H + 8, 26, -1);
    }
}

/* ── las teclas 1..12 sobre los cofres libres — reemplaza 0x57A690 ── */
static void TCK cf_r_teclas(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_real[6])(t); return; }
    if (t[0x5C] >= 2) return;
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84);
    void *S5 = *(void **)(t + 0xC);
    int n = cf_n(t);
    for (int i = 0; i < n && i < 12; i++) {
        BYTE *c = cf_caja(t, i);
        if (c[0x1C] != 0xFF || c[0x28] == 3) continue;
        int x = X0 + CF_COL_X(i % 6) + 33, y = Y0 + CF_CELDA_Y(i / 6) + 66;
        if (i < 6 || g_cf_hoja_ok != 1) cf_dib(S5, 0x20 + i % 6, x, y, 36, 34, -1);
        else cf_dib(g_cf_hoja, g_cf_k_tecla[i - 6], x, y, 36, 34, -1);
    }
}

/* la columna de cada caja en el revelado (la de su dueño; las sin dueño, a continuación) — como 0x579F60/0x579C20 */
static int cf_columnas(BYTE *t, int *col)
{
    int n = cf_n(t), libre = cf_njug(t);
    for (int i = 0; i < n && i < 12; i++) {
        BYTE *c = cf_caja(t, i);
        col[i] = c[0x1C] != 0xFF ? cf_col(t, c[0x1C]) : libre++;
        if (col[i] < 0) col[i] = 0;
        if (col[i] > 11) col[i] = 11;
    }
    return n < 12 ? n : 12;
}

/* ── el revelado: 2 bandas de 6 columnas con R Point, R Coin y la Moneda Gorila — reemplaza 0x579F60 ── */
static void TCK cf_r_revelado(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_real[2])(t); return; }
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84), yo = cf_yo();
    void *S5 = *(void **)(t + 0xC);
    BYTE alfa = t[0x120];
    for (int f = 1; f < cf_ncuadros(S5); f++) ((F_CF_ALFA)CFV(0x64E9B0))(S5, f, alfa);
    int col[12], n = cf_columnas(t, col);
    F_CF_NUM num = (F_CF_NUM)CFV(0x575860);
    for (int i = 0; i < n; i++) {
        BYTE *c = cf_caja(t, i);
        int k = col[i] % 6, b = col[i] / 6, mia = c[0x1C] == yo;
        int x = X0 + CF_COL_X(k), y = Y0 + CF_BANDA_Y(b);
        cf_dib(S5, mia ? 2 : 1, x, y, CF_COL_W, CF_BANDA_H, -1);
        BYTE **p0 = *(BYTE ***)(c + 0x5C), **p1 = *(BYTE ***)(c + 0x60);
        for (BYTE **pp = p0; pp && pp < p1; pp++) {
            BYTE *p = *pp;
            if (!p) continue;
            int w = mia ? 15 : 13, h = mia ? 18 : 16, base = mia ? 0x15 : 0x0A;
            if (p[0x5C] == 2) {                                          /* R Point (la exp) */
                num(cf_padre(t), S5, x + 0x32, y + 5, w, h, *(int *)(p + 0x68), base, 0, alfa);
                cf_dib(S5, 9, x + 0x32, y + 5 + h, 38, 12, -1);
            } else if (p[0x5C] == 1) {                                   /* R Coin */
                num(cf_padre(t), S5, x + 0x32, y + 36, w, h, *(int *)(p + 0x68), base, 0, alfa);
                cf_dib(S5, 8, x + 0x32, y + 36 + h, 34, 12, -1);
            } else if (p[0x5C] == 5 || p[0x5C] == 6) {                  /* la moneda: el «pop» de fábrica (0x57A35F) */
                int cx = k < 3 ? x + 0x12 + 9 : x + 0x52 - 9, anc = k < 3 ? 0x21 : 0x24, cy = y + 100;  /* (medido: sobre el cofre, sin tapar el R Coin) */
                DWORD r = *(DWORD *)(p + 0x68);
                if (r > 0) {
                    r--;
                    *(DWORD *)(p + 0x68) = r;
                    if (r < 10) {
                        float q = (10 - r) / 10.0f;
                        if (q > 1.0f) q = 1.0f;
                        ((F_CF_MONEDA)CFV(0x64F240))(p, cx, cy, 0, (int)(q * 255.0f), (3.0f - 2.0f * q) * 0.62f, anc);
                    }
                    if (r == 0 && !t[0x128]) {
                        t[0x128] = 1;
                        ((F_CF_SON)CFV(0x40B800))(*(void **)CF12V(0x9314E4), 0x67);
                    }
                } else
                    ((F_CF_MONEDA)CFV(0x64F240))(p, cx, cy, 0, 0xFF, 0.62f, anc);
            }
        }
    }
    cf_z(S5, 6, 0x87495C);
    cf_dib(S5, 6, X0 + 0x18, Y0 + 279, 500, 13, -1);
    cf_z(S5, 5, 0x87495C);
    cf_dib(S5, 5, X0 + 0x20B, Y0 + 280, 134, 11, -1);
}

/* ── las caras: el personaje 3D de la carrera en un viewport chico por carta — reemplaza 0x57B1E0 ── */
static void TCK cf_r_retratos(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_real[3])(t); return; }
    void *o = *(void **)CF12V(0x931498);
    void **vt = *(void ***)o;
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84);
    float K = (float)CF_D(0x878EA8) * 100.0f / g_cf12_cara_zoom;
    DWORD vp[6];
    vp[2] = 99;
    vp[3] = CF_CARA_H;
    vp[4] = *(DWORD *)(t + 0x100);
    vp[5] = *(DWORD *)(t + 0x104);
    BYTE *g = *(BYTE **)CF12V(0x9314C8);
    BYTE **pj0 = *(BYTE ***)(g + 0xA14), **pj1 = *(BYTE ***)(g + 0xA18);
    int npj = (int)(pj1 - pj0), n = cf_njug(t);
    ((F_CF_V4)vt[0x20 / 4])(o, vp[2] / K, vp[3] / K, CF_F(0x8749CC), CF_F(0x8749D0));   /* como 0x57B1E0: una vez */
    ((F_CF_V0)vt[0x6C / 4])(o);
    ((F_CF_V3)vt[0x7C / 4])(o, 0.0f, CF_F(0x881550), 0.0f);
    for (int i = 0; i < n && i < 12; i++) {
        int s = cf_fila(t, i)[0];
        if (s >= npj || !pj0[s]) continue;
        vp[0] = X0 + CF_COL_X(i % 6) + 2;
        vp[1] = Y0 + CF_CARTA_Y(i / 6) + 2;
        cf_viewport(vp);
        ((F_CF_PJ)CFV(0x500E80))(pj0[s], CF_F(0x874BE8));
    }
    ((F_CF_V0)vt[0x70 / 4])(o);
}

/* ── el marco amarillo del que elige (yo) — reemplaza 0x57A550 ── */
static void TCK cf_r_marco(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_real[4])(t); return; }
    if (t[0x78] != cf_yo()) return;
    int i = cf_col(t, t[0x78]);
    if (i < 0 || i > 11) return;
    void *S2 = *(void **)t;
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84);
    int x = X0 + CF_COL_X(i % 6) - 6, y = Y0 + CF_CARTA_Y(i / 6);
    static const int piezas[4] = { 0x13, 0x14, 0x29, 0x15 };
    for (int k = 0; k < 4; k++) cf_z(S2, piezas[k], 0x8747D0);
    cf_dib(S2, 0x13, x, y - 22, 113, 26, -1);
    cf_dib(S2, 0x14, x, y + 4, 113, 46, -1);
    cf_dib(S2, 0x29, x, y + 50, 113, 9, -1);
    cf_dib(S2, 0x14, x, y + 59, 113, 18, -1);
    cf_dib(S2, 0x15, x, y + 77, 113, 6, -1);
}

/* ── la flecha 3D sobre los que eligen (los DOS de la columna) — reemplaza 0x57C710 ── */
static void cf_flecha(BYTE *t, int i)
{
    void *o = *(void **)CF12V(0x931498);
    void **vt = *(void ***)o;
    DWORD vp[6];
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84);
    vp[2] = *(DWORD *)(t + 0xC8) * 3 / 4;
    vp[3] = *(DWORD *)(t + 0xCC) * 3 / 4;
    vp[0] = X0 + CF_COL_X(i % 6) + CF_COL_W / 2 - vp[2] / 2 + 8;
    vp[1] = Y0 + CF_CARTA_Y(i / 6) - (int)vp[3] + 22;
    vp[4] = *(DWORD *)(t + 0xD0);
    vp[5] = *(DWORD *)(t + 0xD4);
    cf_viewport(vp);
    float K = CF_F(0x904E50) * 0.75f;
    ((F_CF_V4)vt[0x20 / 4])(o, vp[2] / K, vp[3] / K, CF_F(0x8749CC), CF_F(0x8749D0));
    ((F_CF_V0)vt[0x6C / 4])(o);
    ((F_CF_V3)vt[0x7C / 4])(o, 0.0f, 0.0f, CF_F(0x8816BC));
    BYTE *m = ((F_CF_MOD)CFV(0x413000))(*(void **)CF12V(0x931620), *(int *)(t + 0x54));
    if (m) ((F_CF_MODDIB)CFV(0x637D10))(*(void **)CF12V(0x93149C), *(void **)(m + 0x1C), 0xFF, 3, 1);
    ((F_CF_V0)vt[0x70 / 4])(o);
}
static void TCK cf_r_flecha(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_real[5])(t); return; }
    int i = cf_col(t, t[0x78]), n = cf_njug(t);
    if (i < 0 || i > 11) return;
    cf_flecha(t, i);
    int otro = i < 6 ? i + 6 : i - 6;                    /* ★ el de la otra fila elige a la vez (el server da los dos) */
    if (otro < n) {
        BYTE *f = cf_fila(t, otro);
        int abrio = 0;
        for (int k = 0; k < cf_n(t); k++) if (cf_caja(t, k)[0x1C] == f[0]) abrio = 1;
        if (!abrio) cf_flecha(t, otro);
    }
}

/* ── elegir con el teclado (1..9, 0, -, = · y el numérico 1..9) o el mouse — reemplaza 0x57CEE0 (⛔ 0x57D08B) ── */
static void TCK cf_u_elegir(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_tramp_elegir)(t); return; }
    if (t[0x8C]) return;
    DWORD *reloj = (DWORD *)(t + 0x7C);
    if (*reloj && --*reloj == 0) {
        BYTE caja = ((F_CF_AUTO)CFV(0x57CB60))(t);
        ((F_CF_ELEGIR)CFV(0x5799F0))(t, t[0x78], caja);
    }
    static const WORD teclas[12] = { 2, 3, 4, 5, 6, 7, 8, 9, 0x0A, 0x0B, 0x0C, 0x0D };
    static const WORD numerico[12] = { 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49, 0x52, 0, 0 };
    int clic = *(int *)CF12V(0x9311B4);
    int X0 = *(int *)(t + 0x80), Y0 = *(int *)(t + 0x84);
    BYTE *kb = *(BYTE **)*(BYTE **)CF12V(0x93156C);
    int n = cf_n(t);
    for (int i = 0; i < n && i < 12; i++) {
        BYTE *c = cf_caja(t, i);
        if (c[0x1C] != 0xFF || c[0x28] == 3) continue;
        for (int q = 0; q < 2; q++) {
            WORD k = q ? numerico[i] : teclas[i];
            if (!k) continue;
            if (!(kb[k + 0x108] & 0x80) && (kb[k + 8] & 0x80)) {         /* se soltó (como la de fábrica) */
                ((F_CF_ELEGIR)CFV(0x5799F0))(t, t[0x78], i);
                return;
            }
        }
        int x = X0 + CF_COL_X(i % 6), y = Y0 + CF_CELDA_Y(i / 6);
        if (((F_CF_ENCIMA)CFV(0x409780))(x, y, CF_COL_W, CF_CELDA_H)) {
            if (clic) {
                c[0x28] = 2;
                ((F_CF_ELEGIR)CFV(0x5799F0))(t, t[0x78], i);
                return;
            }
            c[0x28] = 1;
        } else
            c[0x28] = 0;
    }
}

/* ── a dónde vuela cada cofre en el revelado: al pie de la columna de su dueño, en su banda — reemplaza 0x579C20 ── */
static void TCK cf_u_destinos(BYTE *t)
{
    if (!cf_es12(t)) { ((F_CF_T)g_cf_tramp_destinos)(t); return; }
    int col[12], n = cf_columnas(t, col);
    for (int i = 0; i < n; i++) {
        float *d = (float *)(cf_caja(t, i) + 0x38);
        int k = col[i] % 6, b = col[i] / 6;
        d[0] = CF_COL_X(k) + CF_COL_W / 2.0f - CF_CENTRO_X;
        d[1] = CF_CENTRO_Y - (CF_BANDA_Y(b) + 82);
        d[2] = 0.0f;
    }
    if (g_cf_avisos++ < 4) apuntar("  [cofres12] el revelado de 12: %d cofres a sus columnas (2 bandas)", n);
}

/* el desvío de un `call` (E8) del render a la nuestra; guarda a quién llamaba */
static int cf_desviar_call(DWORD sitio, DWORD destino_fab, void *nuestra, int k)
{
    BYTE *p = CF12V(sitio);
    if (p[0] != 0xE8 || (DWORD)(p + 5 + *(int *)(p + 1)) != (DWORD)CF12V(destino_fab)) {
        apuntar("  [cofres12] ⛔ el render: 0x%06X no llama a 0x%06X", sitio, destino_fab);
        return 0;
    }
    g_cf_real[k] = CF12V(destino_fab);
    DWORD viejo;
    VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &viejo);
    *(int *)(p + 1) = (int)((DWORD)nuestra - (DWORD)(p + 5));
    VirtualProtect(p, 5, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
    return 1;
}
/* el desvío de la ENTRADA de una función (jmp a la nuestra) + el trampolín con sus primeros bytes */
static BYTE *cf_desviar_entrada(DWORD va, const BYTE *fab, int n, void *nuestra)
{
    BYTE *p = CF12V(va);
    if (memcmp(p, fab, n)) { apuntar("  [cofres12] ⛔ 0x%06X no es la de fábrica", va); return NULL; }
    BYTE *tr = (BYTE *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tr) return NULL;
    CopyMemory(tr, p, n);
    tr[n] = 0xE9;
    *(int *)(tr + n + 1) = (int)((DWORD)(p + n) - (DWORD)(tr + n + 5));
    DWORD viejo;
    VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &viejo);
    p[0] = 0xE9;
    *(int *)(p + 1) = (int)((DWORD)nuestra - (DWORD)(p + 5));
    for (int i = 5; i < n; i++) p[i] = 0x90;
    VirtualProtect(p, n, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), p, n);
    return tr;
}
static void cofres12_pantalla_iniciar(void)
{
    int ok = 0;
    ok += cf_desviar_call(0x57CA02, 0x57B0F0, (void *)cf_r_fondo, 0);
    ok += cf_desviar_call(0x57CA14, 0x57ACB0, (void *)cf_r_celdas, 1);
    ok += cf_desviar_call(0x57CA8C, 0x579F60, (void *)cf_r_revelado, 2);
    ok += cf_desviar_call(0x57CAA5, 0x57B1E0, (void *)cf_r_retratos, 3);
    ok += cf_desviar_call(0x57CAAC, 0x57A550, (void *)cf_r_marco, 4);
    ok += cf_desviar_call(0x57CAB9, 0x57C710, (void *)cf_r_flecha, 5);
    ok += cf_desviar_call(0x57CB2C, 0x57A690, (void *)cf_r_teclas, 6);
    static const BYTE e_elegir[8] = { 0x83, 0xEC, 0x24, 0xA1, 0x70, 0xB2, 0x91, 0x00 };
    static const BYTE e_dest[7] = { 0x83, 0xEC, 0x20, 0x53, 0x56, 0x8B, 0xF1 };
    g_cf_tramp_elegir = cf_desviar_entrada(0x57CEE0, e_elegir, 8, (void *)cf_u_elegir);
    g_cf_tramp_destinos = cf_desviar_entrada(0x579C20, e_dest, 7, (void *)cf_u_destinos);
    apuntar("  [cofres12] ★ la pantalla de 12 cofres: %d de 7 dibujos + elegir %s + destinos %s", ok,
            g_cf_tramp_elegir ? "sí" : "NO", g_cf_tramp_destinos ? "sí" : "NO");
}

/* ═══════════════════════════════════════════════════════════════════════════════════════════════════════════════════
 * ★ 04-dic · LOS DOS MINIJUEGOS DEL GORILA CON 12 (Eñeños: «el cartel 12 casillas» · «tiene que ser para ambos
 *   minijuegos, son 2»). Los dos (cGroupMiniGameRepeatKey: apretar rápido · cGroupMiniGameTiming: la cuerda) ponen los
 *   nombres en Text_name1..6 del .rui y dibujan la O / X de cada asiento en un bucle de 6 sobre una grilla de 3×2
 *   (0x56FF03..0x57006D y 0x570CEE..0x570E3E: x = X0 + 0x4D + 123·(i%3), y por i/3). Con 12, del 7.º en adelante no
 *   aparecía nadie. ⇒ En la sala de 12 el bucle es nuestro: la caja de nombres de 3×4 (de la hoja, hecha con las celdas
 *   de fábrica comprimidas) encima de la de 3×2, los 12 nombres y, a la izquierda de cada uno, su O / X (los mismos
 *   cuadros 0xC / 0xD, achicados). La lista de resultados es la de fábrica (un map asiento → puntaje; el asiento 6 llega
 *   con la clave 0x7F: lobby_carrera.clave_ff10f). Lo que está antes y después del bucle (la barra, el tiempo) no cambia.
 * ═══════════════════════════════════════════════════════════════════════════════════════════════════════════════════ */
typedef BYTE *(TCK *F_MG_BUSCAR)(void *mapa, void *out, const BYTE *clave);              /* 0x4E67E0 */
typedef BYTE  (TCK *F_MG_ACIERTO)(void *o, int valor);  /* vt+0x2C = 0x570680 (puntaje ≥ 70), ret 4 — ⛔ UN argumento: el
                                                          *   `push 0` de fábrica de antes es el 4.º del dibujo de después */
typedef const char *(TCK *F_MG_NOMBRE)(void *u, int slot);                               /* 0x44F070 */
static int g_mg12 = 1;                                                                   /* [cofres12] minijuego12 */
static int g_mg12_avisos = 0;
static const short MG_CELDA_X[3] = { 8, 130, 253 };                                      /* en la caja: el borde izq. */
#define MG_CELDA_W 117

static int __cdecl mg12_dibujar(BYTE *o, int tipo)
{
    if (g_gr_sala != 12 || !g_mg12 || !o) return 0;
    cf_hoja();
    if (g_cf_hoja_ok != 1) return 0;
    int X0 = *(int *)(o + (tipo ? 0x24 : 0xC0)), Y0 = *(int *)(o + (tipo ? 0x28 : 0xC4));
    BYTE *mapa = o + (tipo ? 0x40 : 0xCC);
    void *marcas = *(void **)(o + (tipo ? 0x1C : 0xB8));
    void *cabeza = *(void **)(mapa + 0x18);
    int bx = X0 + CF12_MG_EN[tipo][0], by = Y0 + CF12_MG_EN[tipo][1];
    cf_dib(g_cf_hoja, g_cf_k_mg[tipo], bx, by, 0, 0, -1);
    void *yo = *(void **)CF12V(0x931660);
    int miasiento = cf_yo();
    for (int s = 0; s < 12; s++) {
        int x = bx + MG_CELDA_X[s % 3], y = by + 7 + (CF12_MG_FILA + CF12_MG_HUECO) * (s / 3);
        const char *nombre = yo ? ((F_MG_NOMBRE)CFV(0x44F070))(yo, s) : NULL;
        if (!nombre || !*nombre) continue;
        BYTE clave = (BYTE)(s == 6 ? 0x7F : s), out[8];
        ((F_MG_BUSCAR)CFV(0x4E67E0))(mapa, out, &clave);
        BYTE *nodo = *(BYTE **)(out + 4);
        if (nodo && nodo != cabeza) {
            BYTE bien = ((F_MG_ACIERTO)(*(void ***)o)[0x2C / 4])(o, nodo[0xD]);
            cf_dib(marcas, bien ? 0xC : 0xD, x + 3, y + 1, 19, 21, -1);
        }
        ((F_CF_TXT)CFV(0x63AA70))(*(void **)CF12V(0x93149C), x + MG_CELDA_W / 2 + 9, y + 4,
                                  s == miasiento ? (int)0xFF0050C0 : (int)0xFF102030, 0, 0, 0, nombre);
    }
    if (g_mg12_avisos++ < 2) apuntar("  [cofres12] el minijuego %s con 12 (3×4)", tipo ? "de la cuerda" : "de apretar rápido");
    return 1;
}

/* la cueva: [las instrucciones de antes del bucle (guardan locales que se usan después)] · pushad · push tipo · push esi
 *   · call mg12_dibujar · add esp,8 · test eax,eax · popad · jnz DESPUÉS · jmp EL_BUCLE */
static void mg12_cueva(DWORD va, const BYTE *fab, int n, DWORD bucle, DWORD despues, int tipo, const char *que)
{
    BYTE *p = CF12V(va);
    if (memcmp(p, fab, n)) { apuntar("  [cofres12] ⛔ minijuego %s: 0x%06X no es la de fábrica", que, va); return; }
    BYTE *k = (BYTE *)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!k) return;
    int i = 0;
    CopyMemory(k, fab, n); i = n;
    k[i++] = 0x60;
    k[i++] = 0x6A; k[i++] = (BYTE)tipo;
    k[i++] = 0x56;
    k[i++] = 0xE8; *(int *)(k + i) = (int)((DWORD)mg12_dibujar - (DWORD)(k + i + 4)); i += 4;
    k[i++] = 0x83; k[i++] = 0xC4; k[i++] = 0x08;
    k[i++] = 0x85; k[i++] = 0xC0;
    k[i++] = 0x61;
    k[i++] = 0x0F; k[i++] = 0x85; *(int *)(k + i) = (int)((DWORD)CF12V(despues) - (DWORD)(k + i + 4)); i += 4;
    k[i++] = 0xE9; *(int *)(k + i) = (int)((DWORD)CF12V(bucle) - (DWORD)(k + i + 4)); i += 4;
    DWORD viejo;
    VirtualProtect(p, n, PAGE_EXECUTE_READWRITE, &viejo);
    p[0] = 0xE9;
    *(int *)(p + 1) = (int)((DWORD)k - (DWORD)(p + 5));
    for (int j = 5; j < n; j++) p[j] = 0x90;
    VirtualProtect(p, n, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), p, n);
    apuntar("  [cofres12] ★ el minijuego %s: con 12, la grilla de 3×4", que);
}
static void minijuego12_iniciar(void)
{
    static const BYTE f_rep[20] = { 0x8B, 0x8E, 0xE4, 0x00, 0x00, 0x00, 0x8B, 0x96, 0xCC, 0x00, 0x00, 0x00,
                                    0x89, 0x4C, 0x24, 0x24, 0x89, 0x54, 0x24, 0x20 };
    static const BYTE f_tim[14] = { 0x8B, 0x56, 0x58, 0x8B, 0x46, 0x40, 0x89, 0x54, 0x24, 0x1C, 0x89, 0x44, 0x24, 0x18 };
    mg12_cueva(0x56FF03, f_rep, 20, 0x56FF17, 0x57006D, 0, "de apretar rápido");
    mg12_cueva(0x570CEE, f_tim, 14, 0x570CFC, 0x570E3E, 1, "de la cuerda");
}

static void cofres12_iniciar(void)
{
    char ini[MAX_PATH], s[256];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("cofres12", "activo", 1, ini)) {
        apuntar("  [cofres12] apagado ([cofres12] activo=0): 6 cajas siempre");
        return;
    }
    g_cf12_base = (BYTE *)GetModuleHandleA(NULL);
    g_cf12_cajas12 = GetPrivateProfileIntA("cofres12", "cajas12", 1, ini);   /* ★ 04-dic: 1 de fábrica (va con COOP_DOCE_CAJAS) */
    g_pv_medio = (float)GetPrivateProfileIntA("cofres12", "polvo_medio", 670, ini);
    gorila12_iniciar();
    g_cf12_doce12 = g_cf12_cajas12;
    g_mg12 = GetPrivateProfileIntA("cofres12", "minijuego12", 1, ini);
    if (g_mg12) minijuego12_iniciar();
    g_cf12_cara_zoom = GetPrivateProfileIntA("cofres12", "cara_zoom", 150, ini);
    if (g_cf12_cara_zoom < 50 || g_cf12_cara_zoom > 400) g_cf12_cara_zoom = 150;
    /* ★ 04-dic: la grilla de la pantalla de 12 (2×6): el centro de cada celda (cf_r_celdas) en coordenadas 3D */
    for (int k = 0; k < 12; k++) {
        g_cf12_pos[k][0] = CF_COL_X(k % 6) + CF_COL_W / 2.0f - CF_CENTRO_X;
        g_cf12_pos[k][1] = CF_CENTRO_Y - (CF_CELDA_Y(k / 6) + CF_CELDA_H / 2.0f);
    }
    static const BYTE e_pos[15] = { 0xD9, 0x44, 0xF4, 0x48, 0xD9, 0x9C, 0x24, 0xD8, 0x00, 0x00, 0x00, 0xD9, 0x44, 0xF4, 0x4C };
    static const BYTE e_fin[9] = { 0x83, 0xFE, 0x06, 0x0F, 0x82, 0x03, 0xFF, 0xFF, 0xFF };   /* cmp esi,6 · jb 0x57E0F7 */
    if (memcmp(CF12V(0x57E17F), e_pos, 15) || memcmp(CF12V(0x57E1EB), e_fin, 9)) {
        apuntar("  [cofres12] ⛔ la pantalla de premios (0x57E17F / 0x57E1EB) no es la esperada: 6 cajas siempre");
        return;
    }
    BYTE *k = (BYTE *)VirtualAlloc(NULL, 128, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!k) return;
    /* cueva 1 (0x57E17F, 15 B): pushad · push esi · call cf12_doce · add esp,4 · test eax,eax · popad (no toca flags)
     *   · jnz nuestra · [lo de fábrica] · jmp 0x57E18E · nuestra: fld [T+esi*8] · fstp [esp+0xD8] · fld [T+esi*8+4]
     *   · jmp 0x57E18E */
    int i = 0, a_nuestra;
    k[i++] = 0x60;
    k[i++] = 0x56;
    k[i++] = 0xE8; *(int *)(k + i) = (int)((DWORD)cf12_doce - (DWORD)(k + i + 4)); i += 4;
    k[i++] = 0x83; k[i++] = 0xC4; k[i++] = 0x04;
    k[i++] = 0x85; k[i++] = 0xC0;
    k[i++] = 0x61;
    k[i++] = 0x75; a_nuestra = i++;
    CopyMemory(k + i, e_pos, 15); i += 15;
    k[i++] = 0xE9; *(int *)(k + i) = (int)((DWORD)CF12V(0x57E18E) - (DWORD)(k + i + 4)); i += 4;
    k[a_nuestra] = (BYTE)(i - (a_nuestra + 1));
    k[i++] = 0xD9; k[i++] = 0x04; k[i++] = 0xF5; *(DWORD *)(k + i) = (DWORD)&g_cf12_pos[0][0]; i += 4;  /* fld [esi*8+T] */
    k[i++] = 0xD9; k[i++] = 0x9C; k[i++] = 0x24; *(DWORD *)(k + i) = 0xD8; i += 4;                    /* fstp [esp+0xD8] */
    k[i++] = 0xD9; k[i++] = 0x04; k[i++] = 0xF5; *(DWORD *)(k + i) = (DWORD)&g_cf12_pos[0][1]; i += 4;  /* fld [esi*8+T+4] */
    k[i++] = 0xE9; *(int *)(k + i) = (int)((DWORD)CF12V(0x57E18E) - (DWORD)(k + i + 4)); i += 4;
    /* cueva 2 (0x57E1EB, 9 B): cmp esi,[g_cf12_n] · jb 0x57E0F7 · jmp 0x57E1F4 */
    BYTE *k2 = k + 96;
    int j = 0;
    k2[j++] = 0x3B; k2[j++] = 0x35; *(DWORD *)(k2 + j) = (DWORD)&g_cf12_n; j += 4;
    k2[j++] = 0x0F; k2[j++] = 0x82; *(int *)(k2 + j) = (int)((DWORD)CF12V(0x57E0F7) - (DWORD)(k2 + j + 4)); j += 4;
    k2[j++] = 0xE9; *(int *)(k2 + j) = (int)((DWORD)CF12V(0x57E1F4) - (DWORD)(k2 + j + 4)); j += 4;
    BYTE s1[15], s2[9];
    s1[0] = 0xE9; *(int *)(s1 + 1) = (int)((DWORD)k - ((DWORD)CF12V(0x57E17F) + 5));
    for (int x = 5; x < 15; x++) s1[x] = 0x90;
    s2[0] = 0xE9; *(int *)(s2 + 1) = (int)((DWORD)k2 - ((DWORD)CF12V(0x57E1EB) + 5));
    for (int x = 5; x < 9; x++) s2[x] = 0x90;
    DWORD viejo;
    VirtualProtect(CF12V(0x57E17F), 0x80, PAGE_EXECUTE_READWRITE, &viejo);
    CopyMemory(CF12V(0x57E17F), s1, 15);
    CopyMemory(CF12V(0x57E1EB), s2, 9);
    VirtualProtect(CF12V(0x57E17F), 0x80, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), CF12V(0x57E17F), 0x80);
    {   /* el gorila con más de 6: la fila de 6 (0x56812B: cmp al,6 · jne +6 → jb +6) */
        static const BYTE e_gor[4] = { 0x3C, 0x06, 0x75, 0x06 };
        if (memcmp(CF12V(0x56812B), e_gor, 4) == 0) {
            VirtualProtect(CF12V(0x56812D), 1, PAGE_EXECUTE_READWRITE, &viejo);
            *CF12V(0x56812D) = 0x72;
            VirtualProtect(CF12V(0x56812D), 1, viejo, &viejo);
            FlushInstructionCache(GetCurrentProcess(), CF12V(0x56812D), 1);
            apuntar("  [cofres12] el gorila con más de 6 jugadores usa los datos de 6 (0x56812D)");
        } else
            apuntar("  [cofres12] ⚠ la fila del gorila (0x56812B) no es la esperada: con 12 queda sin datos");
    }
    wsprintfA(s, "%d,%d … %d,%d", (int)g_cf12_pos[0][0], (int)g_cf12_pos[0][1], (int)g_cf12_pos[11][0], (int)g_cf12_pos[11][1]);
    apuntar("  [cofres12] ★ la pantalla de premios del cooperativo: %s (2×6, de %s)",
            g_cf12_cajas12 ? "12 cajas en la sala de 12" : "APAGADA ([cofres12] cajas12=0: 6 cajas)", s);
    cofres12_pantalla_iniciar();
}
