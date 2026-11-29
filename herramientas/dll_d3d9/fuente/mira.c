/* mira.c — ★ 29-nov (anonimo03: «¿no crees que lo normal es que el personaje en la mira aparezca al lado del ítem?
 *   para verlo más seguido» · «o el ALL»): MOVER LA MIRA DEL ÍTEM (a quién le tiras: el muñequito o «ALL»).
 *
 *   EN EL JUEGO (R2BeatMultiTest.exe):
 *     0x551150  thiscall(HUD), sin argumentos, `ret`: dibuja la mira. Arriba a la derecha, al lado del booster:
 *               · el aro (c2DImage en HUD+0x314) y el fondo (HUD+0xC): posición con 0x64D990 (spr, corte, x, y), con
 *                 x = ancho − 0x11A − …, y = [HUD+0xE94] + 0x81 − …
 *               · el nombre: 0x63A640 / 0x63B350 (ctx, x, y, color, …), cdecl
 *               · el muñequito / «ALL»: en 3D, dentro del recuadro (D3DVIEWPORT9) HUD+0xC30 (x, y, 0x69 × 0x69),
 *                 que se arma una vez al empezar (0x558682): ancho − 0x10D, 0x8B.
 *   ⇒ Se envuelve 0x551150: mientras corre (una bandera), lo 2D (el aro, el fondo de pinchos, el cartel) se corre en
 *     la COLA 2D (0x554CA0, el gancho del booster, bandera = 2) — no en su posición: en algunas carreras el juego no la
 *     vuelve a poner; el nombre también pasa por ahí —, y el recuadro del muñequito se corre (y se devuelve al salir).
 *   ★ AUTOMÁTICA (anonimo03: «eso debería ser automático, la gente no lo va a mover a mano»): de fábrica va sola al
 *     lado del ítem. EL CUADRO DEL ÍTEM (medido con una sonda en la cola, en una carrera de modo ítem) es una pieza de
 *     la columna del booster (0x55C1F0) con el recorte u/v (0,814 0 0,972 0,158): 81 × 81 en (ancho − 133, 185), y al
 *     tomar un ítem se achica de 121 a 81. Como es de la columna, el «mover» del booster lo corre igual que al botón
 *     (con el booster bajado, el ítem baja). Se anota su centro en cada cuadro (ya corrido) y el centro del aro de la
 *     mira de fábrica, (ancho − 217, [HUD+0xE94] + 187), se lleva a 140 px a la izquierda del centro del ítem y 15 px
 *     más arriba (el nombre va debajo). Esa pieza sólo pasa por la columna en la animación de tomar el ítem: su lugar
 *     se recuerda toda la carrera (se olvida con 5 s sin mira: entre carreras). Sin verla, va al 1.er lugar de la
 *     columna (ancho − 134, 185) + lo que el booster la corre: ahí sale el ítem en el modo ítem.
 *   Ajustes: [herramienta] mira_auto (1 de fábrica) · mira_x · mira_y (el retoque, px del juego). ⛔ [mira] activo=0.
 */

static volatile int g_mra_dx = 0, g_mra_dy = 0;  /* el retoque (con «automática») o el corrimiento entero (sin) */
static volatile int g_mra_auto = 1;
static float g_mra_cx, g_mra_cy;                 /* lo que se corre en este cuadro */
static volatile int g_mra_en = 0;                /* dentro de 0x551150 */
static int g_mra_activo = 0;
static BYTE *g_mra_hud = NULL;
static int g_mra_vx, g_mra_vy, g_mra_corrido = 0;
static int g_mra_visto = 0, g_mra_item_visto = 0;
static int g_mra_ix, g_mra_iy;                   /* el centro del cuadro del ítem, en pantalla */
static DWORD g_mra_it = 0;                       /* cuándo se lo vio (0 = nunca) */
static BYTE g_mra_prev_col = 0;
static DWORD g_mra_cuadro = 0;                  /* sube en cada mira (una vez por cuadro) */

#define MI_V(x) ((BYTE *)g_ht_base + ((DWORD)(x) - 0x400000))

/* al entrar: cuánto correr (con el ítem del último cuadro), el recuadro del muñequito y la bandera de la cola */
static void __cdecl mi_antes(BYTE *hud)
{
    g_mra_hud = hud;
    g_mra_corrido = 0;
    g_mra_cuadro++;
    int dx = 0, dy = 0;
    if (g_bo_mover_activo) {                     /* sin la cola del booster lo 2D no se movería: no se mueve nada */
        dx = g_mra_dx; dy = g_mra_dy;
        DWORD t = GetTickCount();
        /* ★ 29-nov (capturas de anonimo03: la mira se iba y volvía): la pieza del ítem sólo pasa por la columna en la
         *   animación de tomarlo (121 → 81); después el cuadro quieto se dibuja por otro lado. Su lugar se RECUERDA
         *   toda la carrera y se olvida entre carreras (5 s sin dibujar la mira). */
        static DWORD ultimo = 0;
        static int bo_visto = 0;                 /* ★ ¿se vio el botón del booster en esta carrera? (modo jefe) */
        if (ultimo && t - ultimo > 5000) { g_mra_it = 0; bo_visto = 0; }
        ultimo = t;
        {   DWORD tb = g_bo_bt; if (tb && t - tb < 1000 && g_bo_bw > 40) bo_visto = 1; }
        BYTE *dev = *(BYTE **)MI_V(0x931498);
        if (g_mra_auto && dev && ht_memoria_ok(dev + 4, 4, 0) && ht_memoria_ok(hud + 0xE94, 4, 0)) {
            int W = *(int *)(dev + 4), e94 = *(int *)(hud + 0xE94);
            /* ★ 29-nov: sin la animación vista, el 1.er lugar de la columna (donde sale el ítem en el modo ítem: medido,
             *   coincide con la animación), con lo que el booster la corre */
            /* ★ 29-nov (anonimo03, modo jefe: «que quede junto con la estrella»): con el booster en la carrera, el ítem
             *   es el cuadro de ABAJO, un lugar más en la columna (0x55 = 85 px; medido: 409 → 494). El botón parpadea
             *   (el «lleno» titila): con haberlo visto UNA vez en la carrera alcanza, si no la mira saltaba. Lo que manda
             *   es el cuadro del ítem visto (la animación de tomarlo, el más bajo). */
            int fuente = g_mra_it ? 1 : bo_visto ? 3 : 2;
            int ix = g_mra_it ? g_mra_ix : W - 134 + 40 + g_bo_dx;
            int iy = g_mra_it ? g_mra_iy : 185 + 40 + (bo_visto ? 85 : 0) + g_bo_dy;
            if (g_mra_it && bo_visto && g_mra_iy < 185 + 40 + 85 + g_bo_dy - 40) {   /* lo visto era el de arriba: no */
                fuente = 3; ix = W - 134 + 40 + g_bo_dx; iy = 185 + 40 + 85 + g_bo_dy;
            }
            {   /* el registro: cada cambio de fuente o de lugar (hasta 30) */
                static int fu = 0, lx = 0, ly = 0, n = 0;
                if (n < 30 && (fuente != fu || ix / 8 != lx || iy / 8 != ly)) {
                    fu = fuente; lx = ix / 8; ly = iy / 8; n++;
                    apuntar("  [mira] junto a %s (%d, %d)", fuente == 1 ? "el cuadro visto" : fuente == 3 ? "lo de abajo del booster"
                            : "el 1.er lugar de la columna", ix, iy);
                }
            }
            int cx = ix - 140, cy = iy - 15;   /* ★ 29-nov: 140 (antes 123): el «ALL» de equipo, un pentágono más ancho, pisaba el ítem */
            dx += cx - (W - 217); dy += cy - (e94 + 187);
        }
    }
    g_mra_cx = (float)dx; g_mra_cy = (float)dy;
    if ((dx || dy) && ht_memoria_ok(hud + 0xC30, 8, 1)) {
        g_mra_vx = *(int *)(hud + 0xC30); g_mra_vy = *(int *)(hud + 0xC34);
        *(int *)(hud + 0xC30) = g_mra_vx + dx; *(int *)(hud + 0xC34) = g_mra_vy + dy;
        g_mra_corrido = 1;
    }
    g_mra_prev_col = g_bo_en_columna;
    if (dx || dy) g_bo_en_columna = 2;           /* la cola: bo_desplazar → mi_desplazar */
    g_mra_en = 1;
    if (!g_mra_visto && (dx || dy)) {
        g_mra_visto = 1;
        apuntar("  [mira] la mira se corre (%d, %d)%s", dx, dy, g_mra_auto ? " (automática, al lado del ítem)" : "");
    }
}
static void __cdecl mi_despues(void)
{
    g_mra_en = 0;
    g_bo_en_columna = g_mra_prev_col;
    if (g_mra_corrido && g_mra_hud) { *(int *)(g_mra_hud + 0xC30) = g_mra_vx; *(int *)(g_mra_hud + 0xC34) = g_mra_vy; }
    g_mra_corrido = 0;
}
/* la cola 2D (desde bo_desplazar, con la bandera en 2): se corre la COPIA del corte */
static void mi_desplazar(BYTE *e)
{
    *(float *)(e + 0x08) += g_mra_cx; *(float *)(e + 0x0C) += g_mra_cy;
    *(float *)(e + 0x38) += g_mra_cx; *(float *)(e + 0x3C) += g_mra_cy;
}
/* la columna del booster (bandera = 1, ANTES de correrla): ¿es el cuadro del ítem? → su centro, ya corrido */
static void mi_item(BYTE *e)
{
    const float *u = (const float *)(e + 0x1C);
#define MI_CERCA(a, b) ((a) - (b) < 0.003f && (b) - (a) < 0.003f)
    if (!MI_CERCA(u[0], 0.814f) || !MI_CERCA(u[1], 0.0f) || !MI_CERCA(u[2], 0.972f) || !MI_CERCA(u[3], 0.158f)) return;
#undef MI_CERCA
    float w = *(float *)(e + 0x14), h = *(float *)(e + 0x18);
    if (w < 40 || h < 40 || w > 160 || h > 160) return;
    /* ★ 29-nov (captura de anonimo03: la mira se fue a la izquierda y el muñequito no salía): hay OTRA pieza con el
     *   mismo recorte a la izquierda (la tarjeta del jugador). El cuadro del ítem está en la mitad derecha. */
    if (!g_ancho || *(float *)(e + 0x08) + w / 2 < (float)g_ancho * 0.6f) return;
    int ix = (int)(*(float *)(e + 0x08) + w / 2) + g_bo_dx, iy = (int)(*(float *)(e + 0x0C) + h / 2) + g_bo_dy;
    /* ★ 29-nov (video de anonimo03, modo jefe: dos cuadros apilados; el ítem es el de ABAJO): en cada cuadro se queda
     *   el más bajo */
    /* ★ 29-nov (2.º video de anonimo03): al empezar la carrera la mira se iba al de arriba (se animaba ése) y después
     *   bajaba. El ítem es siempre el MÁS BAJO: en la carrera sólo se acepta uno a la altura del visto o más abajo (la
     *   animación de tomarlo se mueve unos píxeles; un lugar de la columna son 85). */
    if (g_mra_it && iy < g_mra_iy - 20) return;
    g_mra_ix = ix; g_mra_iy = iy;
    g_mra_it = GetTickCount() | 1;
    static int vistos[16][2], nv = 0;                /* el registro: cada lugar distinto, una vez */
    int k = 0;
    while (k < nv && (vistos[k][0] != ix / 8 || vistos[k][1] != iy / 8)) k++;
    if (k == nv && nv < 16) { vistos[nv][0] = ix / 8; vistos[nv][1] = iy / 8; nv++;
                              apuntar("  [mira] un cuadro del ítem: centro (%d, %d) · %dx%d", ix, iy, (int)w, (int)h); }
}
/* la envoltura de 0x551150: push ecx · call mi_antes · pop ecx · call trampolín · call mi_despues · ret */
static int mi_enganchar_mira(void)
{
    static const BYTE E[6] = { 0x83, 0xEC, 0x10, 0x56, 0x8B, 0xF1 };     /* sub esp,0x10 · push esi · mov esi,ecx */
    BYTE *s = MI_V(0x551150);
    if (!ht_memoria_ok(s, 6, 0) || memcmp(s, E, 6) != 0) {
        apuntar("  [mira] ⛔ la mira (0x551150) no tiene los bytes esperados: no se toca");
        return 0;
    }
    BYTE *c = (BYTE *)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!c) return 0;
    int k = 0;
    c[k++] = 0x51;
    c[k] = 0xE8; *(DWORD *)(c + k + 1) = (DWORD)(void *)mi_antes - (DWORD)(c + k + 5); k += 5;
    c[k++] = 0x59;
    BYTE *llamada = c + k;
    c[k] = 0xE8; k += 5;
    c[k] = 0xE8; *(DWORD *)(c + k + 1) = (DWORD)(void *)mi_despues - (DWORD)(c + k + 5); k += 5;
    c[k++] = 0xC3;
    BYTE *tramp = c + k;
    CopyMemory(c + k, E, 6); k += 6;
    c[k] = 0xE9; *(DWORD *)(c + k + 1) = (DWORD)(s + 6) - (DWORD)(c + k + 5); k += 5;
    *(DWORD *)(llamada + 1) = (DWORD)tramp - (DWORD)(llamada + 5);
    FlushInstructionCache(GetCurrentProcess(), c, k);
    DWORD viejo = 0;
    if (!VirtualProtect(s, 6, PAGE_EXECUTE_READWRITE, &viejo)) return 0;
    s[0] = 0xE9; *(DWORD *)(s + 1) = (DWORD)c - (DWORD)(s + 5);
    s[5] = 0x90;
    VirtualProtect(s, 6, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, 6);
    return 1;
}

static void mira_ini(void)
{
    int x = (int)GetPrivateProfileIntA("herramienta", "mira_x", 0, g_ht_ini);
    int y = (int)GetPrivateProfileIntA("herramienta", "mira_y", 0, g_ht_ini);
    g_mra_dx = x < -2000 ? -2000 : x > 2000 ? 2000 : x;
    g_mra_dy = y < -2000 ? -2000 : y > 2000 ? 2000 : y;
    g_mra_auto = GetPrivateProfileIntA("herramienta", "mira_auto", 1, g_ht_ini) != 0;
}

static void mira_iniciar(void)
{
    mira_ini();
    if (!GetPrivateProfileIntA("mira", "activo", 1, g_ht_ini)) { apuntar("  [mira] apagada ([mira] activo=0)"); return; }
    /* ★ 29-nov (captura de anonimo03: el cartel sin el nombre): el texto (0x63A640 / 0x63B350) también pasa por la
     *   cola 2D: corriéndolo además en sus argumentos quedaba al doble. Ya no se engancha. */
    g_mra_activo = mi_enganchar_mira();
    apuntar("  [mira] mover la mira del ítem: %s%s · %s (retoque x %d, y %d)", g_mra_activo ? "ok (0x551150)" : "NO",
            g_bo_mover_activo ? "" : " ⚠ sin la cola del booster: no se mueve",
            g_mra_auto ? "automática, al lado del ítem" : "a mano", g_mra_dx, g_mra_dy);
}
