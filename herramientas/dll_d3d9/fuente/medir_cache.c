/* medir_cache.c — EL ANCHO DE UN TEXTO SE MIDE UNA VEZ (28-dic-2026)
 *
 * Para centrar un nombre el juego mide su ancho, y lo mide en CADA cuadro: 0x635350 hace GetDC(0), SelectObject, GetTextExtentPoint32A y
 * ReleaseDC(0). Pedir y devolver el DC de la pantalla es una llamada al núcleo de Windows cada una: en la carrera de 12 de la laptop vieja
 * (muestreador, 10-dic) eran ~14 % del hilo que dibuja, para volver a obtener siempre el mismo número.
 *     0x635350  thiscall(fuentes, texto, cuál)          → ancho    ret 8     (circulo_color.c ya engancha su entrada, por la marca ^)
 *     0x636160  thiscall(fuentes, texto, largo, cuál)   → ancho    ret 0x0C
 *     0x635300  thiscall(fuentes, cuál)                 → la HFONT
 * Acá se recuerda por letra (HFONT) y texto. Vence a los 10 s, por si la letra se rehace. [medir_cache] activo=0 lo apaga. */

#define MC_N 2048
#define MC_LARGO 60
#define MC_VENCE 10000
typedef struct { void *letra; DWORD hash, cuando; int ancho; char largo, s[MC_LARGO + 1]; } MC_E;
typedef void *(__attribute__((thiscall)) *F_MC_LETRA)(void *f, int cual);
typedef int (__attribute__((thiscall)) *F_MC_A)(void *f, const char *s, int cual);
typedef int (__attribute__((thiscall)) *F_MC_B)(void *f, const char *s, int largo, int cual);
static MC_E g_mc[MC_N];
static F_MC_A g_mc_a = NULL;
static F_MC_B g_mc_b = NULL;
static volatile LONG g_mc_ocupado = 0;

/* 1 = está, y deja el ancho en *w · si no, deja en *e dónde guardarlo (NULL = éste no se guarda) */
static int mc_buscar(void *f, const char *s, int n, int cual, MC_E **e, DWORD *h, void **letra, int *w)
{
    *e = NULL;
    if (n < 1 || n > MC_LARGO) return 0;
    *letra = ((F_MC_LETRA)CCV(0x635300))(f, cual);
    DWORD x = 2166136261u ^ (DWORD)(ULONG_PTR)*letra;
    for (int i = 0; i < n; i++) x = (x ^ (BYTE)s[i]) * 16777619u;
    *h = x;
    MC_E *c = &g_mc[(x ^ (x >> 15)) & (MC_N - 1)];
    if (InterlockedExchange(&g_mc_ocupado, 1)) return 0;     /* otro hilo está adentro: que lo mida el juego */
    int esta = c->letra == *letra && c->hash == x && c->largo == n && !memcmp(c->s, s, n) && GetTickCount() - c->cuando < MC_VENCE;
    if (esta) *w = c->ancho;
    InterlockedExchange(&g_mc_ocupado, 0);
    *e = c;
    return esta;
}

static int mc_guardar(MC_E *c, void *letra, DWORD h, const char *s, int n, int w)
{
    if (c && !InterlockedExchange(&g_mc_ocupado, 1)) {
        c->letra = letra;
        c->hash = h;
        c->cuando = GetTickCount();
        c->ancho = w;
        c->largo = (char)n;
        CopyMemory(c->s, s, n);
        InterlockedExchange(&g_mc_ocupado, 0);
    }
    return w;
}

static int __fastcall mc_ancho(void *f, void *nada, const char *s, int cual)
{
    (void)nada;
    MC_E *e;
    DWORD h = 0;
    void *l = NULL;
    int w = 0, n = lstrlenA(s);
    if (mc_buscar(f, s, n, cual, &e, &h, &l, &w)) return w;
    return mc_guardar(e, l, h, s, n, g_mc_a(f, s, cual));
}

static int __fastcall mc_ancho_n(void *f, void *nada, const char *s, int n, int cual)
{
    (void)nada;
    MC_E *e;
    DWORD h = 0;
    void *l = NULL;
    int w = 0;
    if (mc_buscar(f, s, n, cual, &e, &h, &l, &w)) return w;
    return mc_guardar(e, l, h, s, n, g_mc_b(f, s, n, cual));
}

/* DESPUÉS de circulo_color_iniciar: la primera ya está enganchada ahí, y se mide sin la marca */
static void medir_cache_iniciar(void)
{
    static const BYTE e_a[5] = { 0x83, 0xEC, 0x08, 0x53, 0x55 };           /* sub esp,8 · push ebx · push ebp */
    static const BYTE e_b[5] = { 0x83, 0xEC, 0x08, 0x56, 0x57 };           /* sub esp,8 · push esi · push edi */
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!g_cc_base) g_cc_base = (BYTE *)GetModuleHandleA(NULL);
    if (!GetPrivateProfileIntA("medir_cache", "activo", 1, ini)) {
        apuntar("  [medir_cache] APAGADO ([medir_cache] activo=0): el juego mide cada texto en cada cuadro");
        return;
    }
    if (g_cc_medir[1]) {
        g_mc_a = (F_MC_A)g_cc_medir[1];
        g_cc_medir[1] = (void *)mc_ancho;
    } else {                                                 /* (circulo_color apagado) */
        g_mc_a = (F_MC_A)cc_enganchar(0x635350, e_a, 5, (void *)mc_ancho, "medir_cache: el ancho");
    }
    g_mc_b = (F_MC_B)cc_enganchar(0x636160, e_b, 5, (void *)mc_ancho_n, "medir_cache: el ancho (con largo)");
    apuntar("  [medir_cache] %s el ancho de cada texto se mide una vez y se recuerda (%d de 2)", g_mc_a && g_mc_b ? "★" : "⚠",
            !!g_mc_a + !!g_mc_b);
}
