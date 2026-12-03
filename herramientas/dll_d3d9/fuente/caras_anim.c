/* caras_anim.c — LAS CARAS ANIMADAS (copia de pruebas de la Biblioteca, 30-nov-2026)
 *
 * El problema: las caras «动态» de XYX/VFUN traen, además de nor.dds, unos cuadros nor_1..nor_10 que el cliente nuevo
 *   alterna según rnr_script/config/face_tbface.json (id → aniList[{nameList[{str, num}], loopTimes, weight}],
 *   normalText). El 2013 no conoce esa tabla: dibuja nor y queda QUIETA. (5 caras viejas — carpetas 464 465 469 470
 *   484 — y las 11 nuevas de la biblioteca.)
 *
 * ★ LO MEDIDO (R2Beat.exe del 2013, pefile + capstone):
 *   · 0x516B60 (vestir) y 0x516930 (poner la cara) arman la ruta de cada expresión con 0x511B50
 *     (thiscall(tablas, char_id, expresión, buffer, byte de cara)); la expresión 0 es «nor», llamada desde 0x516D3C y
 *     0x516A32. Después piden la textura al ADMINISTRADOR [0x931570]: 0x6427E0 = thiscall(adm, &número, ruta, 0) y
 *     suben su cuenta: 0x4099E0 = thiscall(adm, número) → registro (0x4C bytes), cuenta en +0x24.
 *   · El objeto textura (isla_fx.c): nombre std::string en +0x04 (largo +0x14, capacidad +0x18) y un VECTOR de
 *     IDirect3DTexture9* en +0x3C..+0x40 (más de una sólo en los .gif). Se dibuja con la primera.
 *
 * ★ LA IDEA: al cargarse «nor» de una carpeta de d3d9_caras_animadas.ini, se cargan también sus cuadros con el MISMO
 *   administrador (en el hilo del juego, como lo hace él), se les sube la cuenta (no se liberan nunca) y, cada vez que el
 *   juego pide el registro de «nor» (0x4099E0, enganchada con un trampolín), se le deja puesta en la PRIMERA textura
 *   del vector la del cuadro que toca. ⛔ NO desde otro hilo: el REGISTRO es el objeto textura y vive en un arreglo que
 *   el administrador reubica al cargar texturas nuevas (un puntero guardado quedaría apuntando a memoria liberada). Todo el que dibuje esa cara (tienda,
 *   sala, carrera, otros jugadores) la ve moverse. El objeto «nor» vive siempre (también se le sube la cuenta).
 *   · Cuentas de Direct3D: el casillero tiene siempre UNA referencia propia (AddRef de la nueva antes de ponerla,
 *     Release de la vieja después); la original se guarda con una referencia nuestra.
 *
 *   d3d9_caras_animadas.ini, [animadas]:  tick_hz=60  pausa_min_s=2  pausa_max_s=5  y por carpeta
 *     <carpeta>=<normal>|<loopTimes>|<cuadro>:<num>,<cuadro>:<num>,...     (como face_tbface.json)
 *   Sin el archivo, no se engancha nada.
 *
 * ★ LOS TIEMPOS, como los hace XYX (scripts/modGame/face/dynamicFace.luac, leído por la sesión «R2Beat exe
 *   repatriation y RAM guards» el 30-nov; el C++ sólo llama a updateFrame, que suma 1 tick):
 *   · tick = 1/60 s. `num` es el COMIENZO acumulado de cada imagen contado desde que termina la pausa: con t = ticks
 *     de animación, se muestra la entrada k = cuántas tienen num <= t (mínimo 1). Una pasada dura el num MÁXIMO.
 *   · pausa con la cara normal (normalText) = math.random(2,5)*60 ticks: 2, 3, 4 o 5 s, sorteada en CADA ciclo.
 *   · la pasada se repite loopTimes veces SEGUIDAS; después, pausa nueva. loopTimes = 99999 ⇒ una pausa al principio y
 *     después en bucle para siempre.
 *   · (varias entradas en aniList se eligen por weight: ninguna de las 16 tiene más de una; acá se usa la primera.)
 */
#define CA_MAX      48
#define CA_PASOS    32
#define CA_NOMBRES  16

typedef struct { int nombre; int fin; } CA_PASO;            /* nombre = índice en nombres[] */
typedef struct {
    int carpeta, vueltas, npasos, nnombres, normal;
    char nombres[CA_NOMBRES][24];
    CA_PASO paso[CA_PASOS];
    volatile LONG lista;                                     /* 1 = cargada: ya se puede cambiar */
    DWORD h_nor;                                             /* el número de «nor» en el administrador */
    long golpes;                                             /* cuántas veces el juego pidió «nor» */
    void *tex[CA_NOMBRES];                                   /* la textura de cada nombre */
    void *tex_orig;                                          /* la que traía «nor» */
    void *puesta;                                            /* la que está ahora en el casillero */
    DWORD t0;                                                /* comienzo del ciclo (pausa + pasadas) */
    DWORD pausa;                                             /* la pausa de este ciclo, en ms */
} CA_CARA;

static CA_CARA g_ca[CA_MAX];
static int g_ca_n = 0, g_ca_hz = 60, g_ca_pmin = 2, g_ca_pmax = 5;
static DWORD g_ca_azar = 0;
static BYTE *g_ca_base = NULL;
#define CAV(x) (g_ca_base + ((DWORD)(x) - 0x400000))

typedef char *(__attribute__((thiscall)) *F_CA_RUTA)(void *tablas, DWORD char_id, int expr, char *buf, int byte);
typedef DWORD *(__attribute__((thiscall)) *F_CA_CARGAR)(void *adm, DWORD *num, const char *ruta, int bandera);
typedef BYTE *(__attribute__((thiscall)) *F_CA_REG)(void *adm, DWORD num);
typedef ULONG (WINAPI *F_CA_REF)(void *);

static ULONG ca_addref(void *t) { return ((F_CA_REF)(*(void ***)t)[1])(t); }
static ULONG ca_release(void *t) { return ((F_CA_REF)(*(void ***)t)[2])(t); }

static int ca_nombre(CA_CARA *c, const char *s, int n)
{
    for (int i = 0; i < c->nnombres; i++)
        if (lstrlenA(c->nombres[i]) == n && CompareStringA(LOCALE_INVARIANT, NORM_IGNORECASE, c->nombres[i], n, s, n) == CSTR_EQUAL)
            return i;
    if (c->nnombres >= CA_NOMBRES || n <= 0 || n >= 24) return -1;
    lstrcpynA(c->nombres[c->nnombres], s, n + 1);
    return c->nnombres++;
}

/* «nor|1|nor_1:10,nor_2:20» */
static int ca_leer_linea(CA_CARA *c, const char *v)
{
    const char *p = v, *q;
    for (q = p; *q && *q != '|'; q++) {}
    if (!*q) return 0;
    c->normal = ca_nombre(c, p, (int)(q - p));
    p = q + 1;
    c->vueltas = 0;
    while (*p >= '0' && *p <= '9') c->vueltas = c->vueltas * 10 + (*p++ - '0');
    if (*p++ != '|' || c->normal < 0) return 0;
    while (*p && c->npasos < CA_PASOS) {
        for (q = p; *q && *q != ':'; q++) {}
        if (!*q) return 0;
        int nom = ca_nombre(c, p, (int)(q - p));
        int fin = 0;
        for (q++; *q >= '0' && *q <= '9'; q++) fin = fin * 10 + (*q - '0');
        if (nom < 0 || fin <= 0) return 0;
        c->paso[c->npasos].nombre = nom;
        c->paso[c->npasos].fin = fin;
        c->npasos++;
        p = *q == ',' ? q + 1 : q;
        if (*q && *q != ',') return 0;
    }
    return c->npasos > 0;
}

static CA_CARA *ca_buscar(int carpeta)
{
    for (int i = 0; i < g_ca_n; i++)
        if (g_ca[i].carpeta == carpeta) return &g_ca[i];
    return NULL;
}

static DWORD ca_sortear_pausa(void)
{
    g_ca_azar = g_ca_azar * 1103515245u + 12345u + GetTickCount();
    int r = g_ca_pmax > g_ca_pmin ? g_ca_pmin + (int)((g_ca_azar >> 16) % (DWORD)(g_ca_pmax - g_ca_pmin + 1)) : g_ca_pmin;
    return (DWORD)r * 1000u;
}

/* ¿qué nombre toca ahora? (sólo desde el hilo del juego: cambia el estado del ciclo) */
static int ca_cual(CA_CARA *c, DWORD ahora)
{
    int largo = 0;                                           /* una pasada, en ticks: el num máximo */
    for (int i = 0; i < c->npasos; i++) if (c->paso[i].fin > largo) largo = c->paso[i].fin;
    if (largo <= 0 || g_ca_hz <= 0) return c->normal;
    DWORD t = ahora - c->t0;
    if (t < c->pausa) return c->normal;                      /* la pausa: la cara de siempre */
    DWORD tick = (DWORD)(((unsigned long long)(t - c->pausa) * (DWORD)g_ca_hz) / 1000u);
    if (c->vueltas < 9999 && tick > (DWORD)largo * (DWORD)(c->vueltas > 0 ? c->vueltas : 1)) {
        c->t0 = ahora;                                       /* fin del ciclo: otra pausa, sorteada de nuevo */
        c->pausa = ca_sortear_pausa();
        return c->normal;
    }
    int en = (int)(tick % (DWORD)largo), k = 0;
    for (int i = 0; i < c->npasos; i++) if (c->paso[i].fin <= en) k++;
    if (k < 1) k = 1;
    return c->paso[k - 1].nombre;
}

/* en el hilo del JUEGO, cada vez que pide el registro de «nor»: el cuadro que toca, en el casillero */
static void ca_poner(CA_CARA *c, BYTE *reg)
{
    void **pri = *(void ***)(reg + 0x3C), **ult = *(void ***)(reg + 0x40);
    if (!pri || ult <= pri) return;                          /* (sin IsBadWritePtr: escribe para probar; el registro ya es del juego) */
    long g = InterlockedIncrement(&c->golpes);
    if (g == 1 || g == 100 || g == 1000 || g == 10000 || g == 100000)
        apuntar("  [caras-anim] carpeta %d: el juego pidió «nor» %ld veces (t %lu)", c->carpeta, g, GetTickCount());
    int k = ca_cual(c, GetTickCount());
    void *nueva = (k >= 0 && c->tex[k]) ? c->tex[k] : c->tex_orig;
    void *vieja = *pri;
    if (vieja == nueva) return;
    int conocida = vieja == c->tex_orig;
    for (int i = 0; i < c->nnombres && !conocida; i++) conocida = vieja == c->tex[i];
    if (!conocida) {
        apuntar("  [caras-anim] ⚠ carpeta %d: «nor» tiene una textura que no es nuestra; se deja quieta", c->carpeta);
        c->lista = 0;
        return;
    }
    ca_addref(nueva);
    *pri = nueva;
    ca_release(vieja);
}

typedef BYTE *(__fastcall *F_CA_REG_TR)(void *adm, void *edx, DWORD num);
static F_CA_REG_TR g_ca_reg_real = NULL;
static BYTE *__fastcall ca_reg(void *adm, void *edx, DWORD num)
{
    (void)edx;
    BYTE *r = g_ca_reg_real(adm, NULL, num);
    if (r && num)
        for (int i = 0; i < g_ca_n; i++)
            if (g_ca[i].h_nor == num && g_ca[i].lista) { ca_poner(&g_ca[i], r); break; }
    return r;
}

/* el trampolín en la ENTRADA de 0x4099E0: push ebx · mov ebx,[esp+8] · push edi · mov edi,ecx (8 bytes, se copian) */
static int ca_enganchar_reg(void)
{
    static const BYTE e[8] = { 0x53, 0x8B, 0x5C, 0x24, 0x08, 0x57, 0x8B, 0xF9 };
    BYTE *f = CAV(0x4099E0);
    if (IsBadReadPtr(f, 8) || memcmp(f, e, 8)) {
        apuntar("  [caras-anim] ⛔ 0x4099E0 no es la medida: no se engancha");
        return 0;
    }
    BYTE *t = (BYTE *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!t) return 0;
    CopyMemory(t, e, 8);
    t[8] = 0xE9;
    *(int *)(t + 9) = (int)((DWORD)(f + 8) - (DWORD)(t + 13));
    g_ca_reg_real = (F_CA_REG_TR)(void *)t;
    BYTE s[8] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90 };
    *(int *)(s + 1) = (int)((DWORD)ca_reg - ((DWORD)f + 5));
    DWORD viejo = 0;
    if (!VirtualProtect(f, 8, PAGE_EXECUTE_READWRITE, &viejo)) return 0;
    CopyMemory(f, s, 8);
    VirtualProtect(f, 8, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), f, 8);
    return 1;
}

/* la primera textura del objeto que guarda el registro del número `num` (el registro apunta al objeto) */
/* el registro del número `num` ES el objeto textura: nombre en +0x04, texturas en +0x3C. Se le sube la cuenta. */
static BYTE *ca_objeto(void *adm, DWORD num, const char *ruta_esperada)
{
    BYTE *o = ((F_CA_REG)CAV(0x4099E0))(adm, num);
    if (!o || IsBadReadPtr(o, 0x4C)) return NULL;
    DWORD largo = *(DWORD *)(o + 0x14), cap = *(DWORD *)(o + 0x18);
    if (largo < 8 || largo > 300 || cap < largo) return NULL;
    const char *nom = cap >= 16 ? *(const char **)(o + 4) : (const char *)(o + 4);
    if (!nom || IsBadReadPtr(nom, largo)) return NULL;
    int base = lstrlenA(ruta_esperada);                      /* se compara SIN la extensión (el administrador pone dds) */
    while (base > 0 && ruta_esperada[base - 1] != '.') base--;
    if (base <= 1 || (int)largo < base - 1
        || CompareStringA(LOCALE_INVARIANT, NORM_IGNORECASE, nom, base - 1, ruta_esperada, base - 1) != CSTR_EQUAL)
        return NULL;
    void **pri = *(void ***)(o + 0x3C), **ult = *(void ***)(o + 0x40);
    if (!pri || ult <= pri || IsBadReadPtr(pri, sizeof(void *)) || !*pri) return NULL;
    (*(DWORD *)(o + 0x24))++;                                /* como el juego: que no se libere nunca */
    return o;
}

static void ca_registrar(CA_CARA *c, const char *ruta_nor)
{
    void *adm = *(void **)CAV(0x931570);
    if (!adm) return;
    char ruta[160];
    int barra = lstrlenA(ruta_nor);
    while (barra > 0 && ruta_nor[barra - 1] != '/') barra--;
    if (barra <= 0 || barra > 120) return;
    DWORD num = 0;
    ((F_CA_CARGAR)CAV(0x6427E0))(adm, &num, ruta_nor, 0);
    BYTE *onor = num ? ca_objeto(adm, num, ruta_nor) : NULL;
    if (!onor) {
        BYTE *reg = num ? ((F_CA_REG)CAV(0x4099E0))(adm, num) : NULL;
        apuntar("  [caras-anim] ⛔ carpeta %d: no encontré el objeto de «%s» (número %08X)", c->carpeta, ruta_nor, num);
        if (reg && !IsBadReadPtr(reg, 0x4C))
            for (int i = 0; i < 0x4C / 4; i += 4)
                apuntar("  [caras-anim]   registro +%02X: %08X %08X %08X %08X", i * 4, ((DWORD *)reg)[i],
                        ((DWORD *)reg)[i + 1], ((DWORD *)reg)[i + 2], i + 3 < 0x4C / 4 ? ((DWORD *)reg)[i + 3] : 0);
        c->carpeta = -c->carpeta;                            /* no se reintenta */
        return;
    }
    /* ⛔ la original se lee YA: cargar los cuadros puede reubicar el arreglo de registros (onor queda vieja) */
    c->tex_orig = **(void ***)(onor + 0x3C);
    ca_addref(c->tex_orig);                                  /* la nuestra: la original no se pierde nunca */
    onor = NULL;
    int ok = 0;
    for (int k = 0; k < c->nnombres; k++) {
        lstrcpynA(ruta, ruta_nor, barra + 1);
        lstrcatA(ruta, c->nombres[k]);
        lstrcatA(ruta, ".bmp");
        DWORD n2 = 0;
        ((F_CA_CARGAR)CAV(0x6427E0))(adm, &n2, ruta, 0);
        BYTE *o = n2 ? ca_objeto(adm, n2, ruta) : NULL;
        c->tex[k] = o ? **(void ***)(o + 0x3C) : NULL;
        if (c->tex[k]) { ca_addref(c->tex[k]); ok++; }
        else apuntar("  [caras-anim] ⚠ carpeta %d: falta «%s» (se usa nor)", c->carpeta, ruta);
    }
    c->h_nor = num;
    c->puesta = c->tex_orig;
    c->t0 = GetTickCount();
    c->pausa = ca_sortear_pausa();
    InterlockedExchange(&c->lista, 1);
    apuntar("  [caras-anim] ★ carpeta %d animada: %d cuadros de %d nombres, %d pasos, vueltas %d", c->carpeta, ok,
            c->nnombres, c->npasos, c->vueltas);
}

static char *ca_despues(char *r, int expr)
{
    if (expr != 0 || !r) return r;
    /* «rnr_char/FACE/606/nor.bmp» */
    const char *p = r;
    int n = lstrlenA(r);
    if (n < 20 || n > 140 || CompareStringA(LOCALE_INVARIANT, NORM_IGNORECASE, p, 14, "rnr_char/FACE/", 14) != CSTR_EQUAL)
        return r;
    int carpeta = 0;
    for (p += 14; *p >= '0' && *p <= '9'; p++) carpeta = carpeta * 10 + (*p - '0');
    if (*p != '/') return r;
    CA_CARA *c = ca_buscar(carpeta);
    if (c && !c->lista) ca_registrar(c, r);
    return r;
}

static char *__fastcall ca_ruta_a(void *tablas, void *nada, DWORD char_id, int expr, char *buf, int byte)
{
    (void)nada;
    return ca_despues(((F_CA_RUTA)CAV(0x511B50))(tablas, char_id, expr, buf, byte), expr);
}
static char *__fastcall ca_ruta_b(void *tablas, void *nada, DWORD char_id, int expr, char *buf, int byte)
{
    (void)nada;
    return ca_despues(((F_CA_RUTA)CAV(0x511B50))(tablas, char_id, expr, buf, byte), expr);
}

static int ca_llamada(DWORD sitio, void *nuevo)
{
    BYTE *s = CAV(sitio);
    if (s[0] != 0xE8 || (DWORD)s + 5 + *(int *)(s + 1) != (DWORD)CAV(0x511B50)) {
        apuntar("  [caras-anim] ⛔ 0x%06X no llama a 0x511B50: no se toca", sitio);
        return 0;
    }
    DWORD viejo = 0;
    VirtualProtect(s + 1, 4, PAGE_EXECUTE_READWRITE, &viejo);
    *(int *)(s + 1) = (int)((DWORD)nuevo - ((DWORD)s + 5));
    VirtualProtect(s + 1, 4, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, 5);
    return 1;
}

static void caras_anim_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_caras_animadas.ini");
    if (GetFileAttributesA(ini) == INVALID_FILE_ATTRIBUTES) return;
    g_ca_base = (BYTE *)GetModuleHandleA(NULL);
    g_ca_hz = GetPrivateProfileIntA("animadas", "tick_hz", 60, ini);
    g_ca_pmin = GetPrivateProfileIntA("animadas", "pausa_min_s", 2, ini);
    g_ca_pmax = GetPrivateProfileIntA("animadas", "pausa_max_s", 5, ini);
    g_ca_azar = GetTickCount();
    static char sec[16384];
    DWORD n = GetPrivateProfileSectionA("animadas", sec, sizeof(sec), ini);
    for (char *l = sec; n && *l && g_ca_n < CA_MAX; l += lstrlenA(l) + 1) {
        if (*l < '0' || *l > '9') continue;
        int carpeta = 0;
        char *p = l;
        while (*p >= '0' && *p <= '9') carpeta = carpeta * 10 + (*p++ - '0');
        if (*p++ != '=') continue;
        CA_CARA *c = &g_ca[g_ca_n];
        ZeroMemory(c, sizeof(*c));
        c->carpeta = carpeta;
        if (ca_leer_linea(c, p)) g_ca_n++;
        else apuntar("  [caras-anim] ⚠ línea mal escrita: %s", l);
    }
    if (!g_ca_n) return;
    if (!ca_enganchar_reg()) return;
    int a = ca_llamada(0x00516A32, ca_ruta_a), b = ca_llamada(0x00516D3C, ca_ruta_b);
    apuntar("  [caras-anim] %d caras animadas leídas (tick 1/%d s, pausa %d..%d s) · ganchos %d/2", g_ca_n, g_ca_hz,
            g_ca_pmin, g_ca_pmax, a + b);
}
