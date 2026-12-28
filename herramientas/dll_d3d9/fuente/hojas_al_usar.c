/* hojas_al_usar.c — LOS FONDOS SE CARGAN AL USARLOS (28-dic-2026)
 *
 * Al entrar a cualquier sala el juego carga las hojas de TODOS los fondos (Pack de Slot, Slot para Game ID): 366 imágenes, 492 MB, y en la
 * sala se ven 6 o 12. Cada tanda de fondos nuevos le sumaba memoria a todos los jugadores, los llevara puestos alguien o no.
 *
 * Acá cada hoja grande de rnr_ui_lt/rnr_room_image/ se cambia, apenas cargada, por una textura vacía de 4×4 (la FICHA). La primera vez que
 * el juego la va a DIBUJAR se carga la de verdad, con el mismo cargador del juego. Los dos lugares:
 *   · 0x641620  cargar(textura, &nombre, memoria): el gancho ya existe (fx_enganchar_carga, isla_fx.c) y nos avisa.
 *               textura: +0x04 nombre (std::string) · +0x1C ancho · +0x20 alto · +0x24 niveles · +0x28 formato · +0x2C bytes por renglón ·
 *               +0x30 vector de IDirect3DTexture9* (+0x3C primero, +0x40 último, +0x44 tope) · +0x48 gif
 *   · 0x441420  administrador.puntero(número, cuadro): lo piden los dibujos de recortes 2D justo antes de poner la textura. Si es una ficha,
 *               devuelve la de verdad. (Los tamaños los piden por otro lado, 0x4099E0: eso no carga nada.)
 *               ⛔ NO es 0x64D780 (ponerTextura del envoltorio): los recortes no pasan por ahí, y los fondos salían vacíos.
 * El juego guarda la ficha (puntero, tamaño y formato iguales a los de siempre), así que no se entera.
 * Cuándo se sueltan: la de verdad, a los HU_REPOSO ms sin dibujarse; la ficha, cuando el juego soltó la suya (queda sólo nuestra cuenta).
 * De la segunda sala en adelante ni se lee el archivo: el tamaño y el formato ya se saben.
 *
 * ★ 28-dic (2.ª parte) LAS PORTADAS Y LA CARGA LENTA DE LA SALA. Medido: en CADA entrada a la sala el juego carga 2.580 imágenes y lee 283 MB;
 * 1.986 son las portadas de TODAS las canciones (img_music), para mostrar una. En un disco viejo son miles de saltos: 49 s congelado.
 *   · Las portadas también se cargan al dibujarlas (hu_nombre).
 *   · El administrador (0x6427E0) ABRE cada archivo para saber si existe, lee 32 KB, lo cierra y después lo abre de nuevo para cargarlo; y eso
 *     también con las que ya tiene. Los dos sitios (0x6428F1, con .dds, y 0x64291B) pasan por hu_existe: lo que ya se vio no se vuelve a abrir.
 *   · Preguntar si existe ya no lee el disco (hu_llenar): el índice de los paks está en memoria, y de ahí sale el tamaño del archivo. Con eso
 *     alcanza para las portadas: los cinco tamaños de HU_PORTADA son siempre 256×128 (medido: 1.983 de 1.990), así que no se leen NUNCA hasta
 *     mostrarlas, ni la primera vez.
 *   · Lo que NO está tampoco se busca dos veces: antes de cada imagen el juego prueba su versión .dds, y para saber que no está compara el
 *     nombre con los de todos los paks (la mitad de lo que quedaba). Se olvida si se monta otro pak (cambia la cabeza de la lista, 0xA0739C).
 *   · LA LIBRETA (hojas_al_usar.dat): tamaño y formato de cada hoja, para que ni la primera entrada las lea. Vale mientras los paks sean los
 *     mismos (firma = nombre, tamaño y fecha de cada .pak y .r2b); si cambia uno, se aprende de nuevo.
 * [hojas_al_usar] activo=0 lo apaga · portadas=0 deja las portadas como siempre · registro=1 anota cada carga con lo que tardó. */

#define HU_MAX      8192                /* fichas vivas a la vez (hoy, 366 fondos y 1.986 portadas) */
#define HU_HASH     32768
#define HU_VISTOS   32768               /* nombres que ya se sabe que existen */
#define HU_MINIMO   (256 * 1024)        /* bytes: lo chico no vale la pena */
#define HU_REPOSO   60000
#define HU_NOM      128
typedef void *(__fastcall *HU_PUNTERO_F)(void *adm, void *edx, DWORD numero, DWORD cuadro);
typedef HRESULT (__fastcall *HU_CREAR_F)(void *env, void *edx, DWORD an, DWORD al, DWORD niveles, DWORD fmt, void **sale);
typedef void (__fastcall *HU_ASIGNAR_F)(void *s, void *edx, void *otro, DWORD desde, DWORD cuantos);
typedef void (__fastcall *HU_EMPUJAR_F)(void *vec, void *edx, void **que);
typedef ULONG (WINAPI *HU_CUENTA_F)(void *);
typedef struct { INT Pitch; void *pBits; } HU_RENGLONES;  /* D3DLOCKED_RECT */
typedef HRESULT (WINAPI *HU_TRABAR_F)(void *, UINT, HU_RENGLONES *, const RECT *, DWORD);
typedef HRESULT (WINAPI *HU_SOLTAR_F)(void *, UINT);
#define HUV(o) (*(void ***)(o))

typedef struct { char nom[HU_NOM]; DWORD c[5]; int bytes; } HU_DATO;    /* c = +0x1C..+0x2C */
typedef struct { void *ficha, *real; int dato; DWORD visto; BYTE fallo; } HU_FICHA;
static HU_DATO  g_hu_dato[HU_MAX];
static HU_FICHA g_hu_f[HU_MAX];
static short    g_hu_hash[HU_HASH];     /* índice + 1 en g_hu_f · 0 = libre */
static short    g_hu_dhash[HU_HASH];    /* índice + 1 en g_hu_dato, por nombre */
static ULONGLONG g_hu_vistos[HU_VISTOS]; /* huella del nombre · 0 = libre */
static ULONGLONG g_hu_faltan[HU_VISTOS]; /* huella de los que no están en ningún pak */
static int g_hu_nfaltan = 0;
static DWORD g_hu_cabeza = 0;
static int g_hu_nvistos = 0, g_hu_portadas = 1, g_hu_sucia = 0;
static DWORD g_hu_nueva = 0;            /* cuándo se aprendió la última: la libreta se guarda cuando se calma */
static ULONGLONG g_hu_firma = 0;
static long g_hu_ahorradas = 0;
static int g_hu_nd = 0, g_hu_n = 0, g_hu_activo = 0, g_hu_registro = 0;
static DWORD g_hu_barrido = 0, g_hu_hilo = 0;
static long g_hu_puestas = 0, g_hu_cargas = 0, g_hu_soltadas = 0, g_hu_otro_hilo = 0;
static HU_PUNTERO_F g_hu_puntero_real = NULL;
static CRITICAL_SECTION g_hu_cs;

static unsigned hu_h(const void *p) { DWORD x = (DWORD)(ULONG_PTR)p >> 4; return (x ^ (x >> 12)) & (HU_HASH - 1); }

static void hu_rehash(void)
{
    ZeroMemory(g_hu_hash, sizeof(g_hu_hash));
    for (int i = 0; i < g_hu_n; i++) {
        unsigned h = hu_h(g_hu_f[i].ficha);
        while (g_hu_hash[h]) h = (h + 1) & (HU_HASH - 1);
        g_hu_hash[h] = (short)(i + 1);
    }
}

static HU_FICHA *hu_buscar(const void *tex)
{
    for (unsigned h = hu_h(tex); g_hu_hash[h]; h = (h + 1) & (HU_HASH - 1))
        if (g_hu_f[g_hu_hash[h] - 1].ficha == tex) return &g_hu_f[g_hu_hash[h] - 1];
    return NULL;
}

static void hu_libreta_guardar(void);
static ULONG hu_soltar(void *t) { return ((HU_CUENTA_F)HUV(t)[2])(t); }

/* suelta las que el juego ya soltó, y las que hace rato no se dibujan */
static void hu_barrer(void)
{
    DWORD ahora = GetTickCount();
    int fuera = 0;
    g_hu_barrido = ahora;
    for (int i = 0; i < g_hu_n; i++) {
        HU_FICHA *f = &g_hu_f[i];
        ((HU_CUENTA_F)HUV(f->ficha)[1])(f->ficha);
        int sola = hu_soltar(f->ficha) == 1;               /* AddRef + Release: 1 = sólo la nuestra */
        if (f->real && (sola || ahora - f->visto > HU_REPOSO)) {
            hu_soltar(f->real);
            f->real = NULL;
            g_hu_soltadas++;
        }
        if (sola) {
            hu_soltar(f->ficha);
            g_hu_f[i--] = g_hu_f[--g_hu_n];
            fuera++;
        }
    }
    if (g_hu_sucia && ahora - g_hu_nueva > 3000) hu_libreta_guardar();
    if (fuera) {
        hu_rehash();
        if (g_hu_registro) apuntar("  [hojas_al_usar] el juego soltó %d hojas; quedan %d", fuera, g_hu_n);
    }
}

static void *hu_envoltorio(void) { return *(void **)(ULONG_PTR)0x931498; }

static void *hu_ficha_nueva(void)
{
    void *t = NULL, *env = hu_envoltorio();
    if (!env) return NULL;
    ((HU_CREAR_F)HUV(env)[0xCC / 4])(env, NULL, 4, 4, 1, 21 /* A8R8G8B8 */, &t);
    if (!t) return NULL;
    HU_RENGLONES r;
    if (((HU_TRABAR_F)HUV(t)[19])(t, 0, &r, NULL, 0) == 0) {
        for (int y = 0; y < 4; y++) ZeroMemory((BYTE *)r.pBits + y * r.Pitch, 16);
        ((HU_SOLTAR_F)HUV(t)[20])(t, 0);
    }
    return t;
}

/* la huella de un nombre (FNV-1a de 64 bits), en minúsculas y con «/» */
static ULONGLONG hu_huella(const char *p)
{
    ULONGLONG h = 14695981039346656037ULL;
    for (; *p; p++) {
        char c = *p == '\\' ? '/' : *p >= 'A' && *p <= 'Z' ? *p + 32 : *p;
        h = (h ^ (BYTE)c) * 1099511628211ULL;
    }
    return h ? h : 1;
}

/* el nombre, en minúsculas y con «/» · 0 = no es nuestra · 1 = un fondo · 2 = una portada */
static int hu_nombre(const BYTE *s, char *sale)
{
    static const char dir[] = "rnr_ui_lt/rnr_room_image/", dir2[] = "rnr_image_lt/rnr_image/img_music/";
    DWORD largo = *(const DWORD *)(s + 0x14), cap = *(const DWORD *)(s + 0x18);
    if (largo <= sizeof(dir) - 1 || largo >= HU_NOM) return 0;
    const char *p = cap >= 16 ? *(const char *const *)(s + 4) : (const char *)(s + 4);
    int a = 1, b = g_hu_portadas && largo > sizeof(dir2) - 1;
    for (DWORD i = 0; i < largo; i++) {
        char c = p[i];
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c += 32;
        if (a && i < sizeof(dir) - 1 && c != dir[i]) a = 0;
        if (b && i < sizeof(dir2) - 1 && c != dir2[i]) b = 0;
        if (!a && !b) return 0;
        sale[i] = c;
    }
    sale[largo] = 0;
    if (b) return 2;
    return lstrcmpA(sale + sizeof(dir) - 1, "02.tga") != 0;  /* la hoja de las placas: sala12_vista.c la usa por su cuenta */
}

static int hu_dato(const char *nom)
{
    for (unsigned h = (unsigned)hu_huella(nom) & (HU_HASH - 1); g_hu_dhash[h]; h = (h + 1) & (HU_HASH - 1))
        if (!lstrcmpA(g_hu_dato[g_hu_dhash[h] - 1].nom, nom)) return g_hu_dhash[h] - 1;
    return -1;
}

static int hu_dato_nuevo(const char *nom, const void *c, int bytes)
{
    if (g_hu_nd >= HU_MAX) return -1;
    HU_DATO *d = &g_hu_dato[g_hu_nd++];
    ZeroMemory(d, sizeof(*d));
    lstrcpynA(d->nom, nom, HU_NOM);
    CopyMemory(d->c, c, 20);
    d->bytes = bytes;
    unsigned h = (unsigned)hu_huella(d->nom) & (HU_HASH - 1);
    while (g_hu_dhash[h]) h = (h + 1) & (HU_HASH - 1);
    g_hu_dhash[h] = (short)g_hu_nd;
    return g_hu_nd - 1;
}

/* ── la libreta ── cabecera de 5 DWORD (marca, versión, cuántas, firma) y las fichas de g_hu_dato tal cual */
static void hu_ruta(char *sale) { lstrcpyA(sale, g_carpeta); lstrcatA(sale, "hojas_al_usar.dat"); }

static ULONGLONG hu_firmar(void)
{
    static const char *const que[2] = { "*.pak", "*.r2b" };
    ULONGLONG f = 0;
    for (int k = 0; k < 2; k++) {
        char pat[MAX_PATH];
        WIN32_FIND_DATAA d;
        lstrcpyA(pat, g_carpeta);
        lstrcatA(pat, que[k]);
        HANDLE h = FindFirstFileA(pat, &d);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {                                              /* se suman: el orden en que los da Windows no importa */
            if (!lstrcmpiA(d.cFileName, "d3d9.r2b")) continue;    /* somos nosotros: una dll nueva no cambia las hojas */
            ULONGLONG x = hu_huella(d.cFileName) ^ ((ULONGLONG)d.nFileSizeLow * 0x9E3779B97F4A7C15ULL)
                        ^ ((((ULONGLONG)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime) * 0xC2B2AE3D27D4EB4FULL);
            f += x ^ (x >> 29);
        } while (FindNextFileA(h, &d));
        FindClose(h);
    }
    return f;
}

static void hu_libreta_leer(void)
{
    char r[MAX_PATH];
    DWORD c[5], n = 0;
    hu_ruta(r);
    HANDLE h = CreateFileA(r, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    if (ReadFile(h, c, sizeof(c), &n, NULL) && n == sizeof(c) && c[0] == 0x4A4F4855 && c[1] == 1 && c[2] <= HU_MAX
        && c[3] == (DWORD)g_hu_firma && c[4] == (DWORD)(g_hu_firma >> 32) && GetFileSize(h, NULL) == sizeof(c) + c[2] * sizeof(HU_DATO)) {
        static HU_DATO d;
        for (DWORD i = 0; i < c[2]; i++) {
            if (!ReadFile(h, &d, sizeof(d), &n, NULL) || n != sizeof(d)) break;
            d.nom[HU_NOM - 1] = 0;
            if (d.c[0] - 1 < 8192 && d.c[1] - 1 < 8192 && d.c[2] == 1 && d.nom[0] && hu_dato(d.nom) < 0) hu_dato_nuevo(d.nom, d.c, d.bytes);
        }
    }
    CloseHandle(h);
}

static void hu_libreta_guardar(void)
{
    char r[MAX_PATH];
    hu_libreta_leer();                                    /* otro juego abierto pudo anotar las suyas: se juntan */
    DWORD c[5] = { 0x4A4F4855, 1, (DWORD)g_hu_nd, (DWORD)g_hu_firma, (DWORD)(g_hu_firma >> 32) }, n;
    g_hu_sucia = 0;
    hu_ruta(r);
    HANDLE h = CreateFileA(r, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;                /* dos juegos a la vez, o la carpeta no deja: se aprende en cada partida */
    WriteFile(h, c, sizeof(c), &n, NULL);
    WriteFile(h, g_hu_dato, (DWORD)g_hu_nd * sizeof(HU_DATO), &n, NULL);
    CloseHandle(h);
    apuntar("  [hojas_al_usar] libreta guardada: %d hojas", g_hu_nd);
}

/* ── ¿existe? ── lo que ya se vio existir no se abre de nuevo. Al que pregunta sólo le importa si es NULL, y después lo cierra con 0x67A0A0,
 * que llama al primer método con un argumento: por eso alcanza con un objeto nuestro que no hace nada. */
typedef void *(__cdecl *HU_ABRIR_F)(const char *ruta, DWORD tope, DWORD modo);
static void *__fastcall hu_nada(void *o, void *edx, DWORD borrar) { (void)edx; (void)borrar; return o; }
static void *g_hu_vt[1] = { (void *)hu_nada };
static void *g_hu_si[4] = { (void *)g_hu_vt, 0, 0, 0 };

static DWORD g_hu_sin_leer = 0;         /* el hilo que sólo está preguntando */
typedef void (__fastcall *HU_LLENAR_F)(void *arch, void *edx);

/* el constructor del lector de paks (0x67B350) llena acá su primer pedazo (32 KB): al que sólo pregunta no le hace falta */
static void __fastcall hu_llenar(void *arch, void *edx)
{
    if (g_hu_sin_leer && g_hu_sin_leer == GetCurrentThreadId()) return;
    ((HU_LLENAR_F)(ULONG_PTR)0x67B2B0)(arch, edx);
}

/* una portada nueva: por el tamaño del archivo (+4) ya se sabe cómo es. Si alguna mintiera, hu_traer la corrige. */
static void hu_portada(const char *ruta, const BYTE *arch)
{
    static const DWORD HU_PORTADA[5] = { 65590, 65592, 65608, 98358, 98360 };        /* 256×128 de 16 y de 24 bits */
    static const DWORD forma[5] = { 256, 128, 1, 25 /* A1R5G5B5 */, 65536 };
    BYTE nom[0x1C];
    char n[HU_NOM];
    DWORD vt = *(const DWORD *)arch;
    if (vt != 0x889CC8 && vt != 0x889CE0 && vt != 0x889CF8) return;                  /* un archivo suelto: no se sabe */
    *(const char **)(nom + 4) = ruta;
    *(DWORD *)(nom + 0x14) = (DWORD)lstrlenA(ruta);
    *(DWORD *)(nom + 0x18) = 303;
    if (hu_nombre(nom, n) != 2 || lstrcmpA(n + lstrlenA(n) - 4, ".bmp")) return;
    for (int i = 0; i < 5; i++)
        if (*(const DWORD *)(arch + 4) == HU_PORTADA[i] && hu_dato(n) < 0) { hu_dato_nuevo(n, forma, 65536); return; }
}

static int hu_esta(const ULONGLONG *t, ULONGLONG h)
{
    for (unsigned k = (unsigned)(h >> 7) & (HU_VISTOS - 1); t[k]; k = (k + 1) & (HU_VISTOS - 1)) if (t[k] == h) return 1;
    return 0;
}

static void hu_meter(ULONGLONG *t, int *n, ULONGLONG h)
{
    unsigned k = (unsigned)(h >> 7) & (HU_VISTOS - 1);
    if (*n >= HU_VISTOS * 3 / 4) return;
    while (t[k] && t[k] != h) k = (k + 1) & (HU_VISTOS - 1);
    if (!t[k]) { t[k] = h; ++*n; }
}

static void *__cdecl hu_existe(const char *ruta, DWORD tope, DWORD modo)
{
    ULONGLONG h = hu_huella(ruta);
    DWORD cabeza = *(volatile DWORD *)(ULONG_PTR)0xA0739C;
    int sabido;
    EnterCriticalSection(&g_hu_cs);
    if (cabeza != g_hu_cabeza) {                              /* se montó (o soltó) un pak: lo que faltaba puede estar */
        ZeroMemory(g_hu_faltan, sizeof(g_hu_faltan));
        g_hu_nfaltan = 0;
        g_hu_cabeza = cabeza;
    }
    sabido = hu_esta(g_hu_vistos, h) ? 1 : hu_esta(g_hu_faltan, h) ? 2 : 0;
    LeaveCriticalSection(&g_hu_cs);
    if (sabido) { g_hu_ahorradas++; return sabido == 1 ? g_hu_si : NULL; }
    g_hu_sin_leer = GetCurrentThreadId();
    void *r = ((HU_ABRIR_F)(ULONG_PTR)0x67A360)(ruta, tope, modo);
    g_hu_sin_leer = 0;                                    /* a 0 y no «como estaba»: con dos hilos quedaría el del otro */
    EnterCriticalSection(&g_hu_cs);
    if (r) {
        hu_portada(ruta, (const BYTE *)r);
        hu_meter(g_hu_vistos, &g_hu_nvistos, h);
    } else if (cabeza == g_hu_cabeza && (strchr(ruta, '/') || strchr(ruta, '\\'))) {   /* sin carpeta, el juego también mira archivos sueltos */
        hu_meter(g_hu_faltan, &g_hu_nfaltan, h);
    }
    LeaveCriticalSection(&g_hu_cs);
    return r;
}

static void hu_anotar(void *ficha, int dato)
{
    HU_FICHA *f = &g_hu_f[g_hu_n++];
    ((HU_CUENTA_F)HUV(ficha)[1])(ficha);                     /* nuestra cuenta: así se sabe cuándo la suelta el juego */
    ZeroMemory(f, sizeof(*f));
    f->ficha = ficha;
    f->dato = dato;
    unsigned h = hu_h(ficha);
    while (g_hu_hash[h]) h = (h + 1) & (HU_HASH - 1);
    g_hu_hash[h] = (short)g_hu_n;
    g_hu_puestas++;
}

/* ANTES de cargar: si ya se sabe cómo es, la ficha sola, sin leer el archivo. 1 = hecho */
static int hu_saltar(BYTE *obj, BYTE *nombre, void *mem)
{
    char n[HU_NOM];
    int hecho = 0;
    if (!g_hu_activo || mem || !nombre || !hu_nombre(nombre, n)) return 0;
    EnterCriticalSection(&g_hu_cs);
    if (g_hu_n > HU_MAX / 2 && GetTickCount() - g_hu_barrido > 1000) hu_barrer();
    int d = hu_dato(n);
    if (d >= 0 && g_hu_n < HU_MAX) {
        void *t = hu_ficha_nueva();
        if (t) {
            ((HU_ASIGNAR_F)(ULONG_PTR)0x401E60)(obj, NULL, nombre, 0, (DWORD)-1);
            CopyMemory(obj + 0x1C, g_hu_dato[d].c, 20);
            *(DWORD *)(obj + 0x48) = 0;
            hu_anotar(t, d);
            ((HU_EMPUJAR_F)(ULONG_PTR)0x641080)(obj + 0x30, NULL, &t);
            hecho = 1;
        }
    }
    LeaveCriticalSection(&g_hu_cs);
    return hecho;
}

/* DESPUÉS de cargar (la primera vez): se anota cómo es y se cambia por la ficha */
static void hu_cargada(BYTE *obj, void *mem)
{
    char n[HU_NOM];
    int que;
    if (!g_hu_activo || mem || !(que = hu_nombre(obj, n))) return;
    void **pri = *(void ***)(obj + 0x3C), **ult = *(void ***)(obj + 0x40);
    if (!pri || ult != pri + 1 || !*pri || *(DWORD *)(obj + 0x24) != 1 || *(DWORD *)(obj + 0x48)) return;
    DWORD an = *(DWORD *)(obj + 0x1C), al = *(DWORD *)(obj + 0x20), fmt = *(DWORD *)(obj + 0x28);
    int bytes = (int)(an * al) * (fmt == 0x35545844 || fmt == 0x33545844 ? 1 : fmt == 0x31545844 ? 0 : 4);   /* DXT5/3 · DXT1 no */
    if (bytes < (que == 2 ? 16 * 1024 : HU_MINIMO)) return;
    EnterCriticalSection(&g_hu_cs);
    if (g_hu_n >= HU_MAX - 1) hu_barrer();
    int d = hu_dato(n);
    if (d < 0 && (d = hu_dato_nuevo(n, obj + 0x1C, bytes)) >= 0) {
        g_hu_sucia = 1;
        g_hu_nueva = GetTickCount();
    }
    if (d >= 0 && g_hu_n < HU_MAX) {
        void *t = hu_ficha_nueva();
        if (t) {
            hu_soltar(*pri);
            *pri = t;
            hu_anotar(t, d);
        }
    }
    LeaveCriticalSection(&g_hu_cs);
}

/* la de verdad, con el cargador del juego y un objeto nuestro: las cadenas y el vector ya traen su lugar, así no piden memoria */
static void *hu_traer(int dato)
{
    static BYTE obj[0x4C], nom[0x1C];
    static char b1[304], b2[304];
    static void *vec[4];
    LARGE_INTEGER a, b, fr;
    QueryPerformanceCounter(&a);
    ZeroMemory(obj, sizeof(obj));
    ZeroMemory(nom, sizeof(nom));
    ZeroMemory(vec, sizeof(vec));
    lstrcpyA(b2, g_hu_dato[dato].nom);
    b1[0] = 0;
    *(char **)(obj + 4) = b1;
    *(DWORD *)(obj + 0x18) = 303;
    *(char **)(nom + 4) = b2;
    *(DWORD *)(nom + 0x14) = (DWORD)lstrlenA(b2);
    *(DWORD *)(nom + 0x18) = 303;
    *(void ***)(obj + 0x3C) = vec;
    *(void ***)(obj + 0x40) = vec;
    *(void ***)(obj + 0x44) = vec + 4;
    char ok = g_fx_cargar_real(obj, NULL, nom, NULL);
    QueryPerformanceCounter(&b);
    QueryPerformanceFrequency(&fr);
    g_hu_cargas++;
    if (ok && memcmp(obj + 0x1C, g_hu_dato[dato].c, 16)) {     /* la libreta mentía: se corrige (y se guarda) */
        apuntar("  [hojas_al_usar] ⚠ «%s» es de %lux%lu y la libreta decía %lux%lu", g_hu_dato[dato].nom, *(DWORD *)(obj + 0x1C),
                *(DWORD *)(obj + 0x20), g_hu_dato[dato].c[0], g_hu_dato[dato].c[1]);
        CopyMemory(g_hu_dato[dato].c, obj + 0x1C, 20);
        g_hu_sucia = 1;
        g_hu_nueva = GetTickCount();
    }
    if (g_hu_registro || !ok)
        apuntar("  [hojas_al_usar] %s «%s» %d KB en %d ms", ok && vec[0] ? "cargada" : "⛔ NO cargó", g_hu_dato[dato].nom,
                g_hu_dato[dato].bytes >> 10, (int)((b.QuadPart - a.QuadPart) * 1000 / fr.QuadPart));
    return ok ? vec[0] : NULL;
}

static void *__fastcall hu_puntero(void *adm, void *edx, DWORD numero, DWORD cuadro)
{
    void *tex = g_hu_puntero_real(adm, edx, numero, cuadro);
    if (tex && g_hu_n) {
        EnterCriticalSection(&g_hu_cs);
        if (GetTickCount() - g_hu_barrido > 5000) hu_barrer();   /* también fuera de la sala: al salir se suelta todo */
        HU_FICHA *f = hu_buscar(tex);
        if (f) {
            DWORD ahora = GetTickCount(), hilo = GetCurrentThreadId();
            if (!g_hu_hilo) g_hu_hilo = hilo;
            else if (g_hu_hilo != hilo && !g_hu_otro_hilo++) apuntar("  [hojas_al_usar] ⚠ se dibuja desde dos hilos");
            f->visto = ahora;
            if (!f->real && !f->fallo) {
                void *r = hu_traer(f->dato);
                f->real = r;
                f->fallo = !r;
            }
            if (f->real) tex = f->real;
        }
        LeaveCriticalSection(&g_hu_cs);
    }
    return tex;
}

static void hojas_al_usar_iniciar(void)
{
    /* mov eax,[esp+4] · push esi · push eax · call 0x4099E0 */
    static const BYTE e[7] = { 0x8B, 0x44, 0x24, 0x04, 0x56, 0x50, 0xE8 };
    static const BYTE e_emp[4] = { 0x83, 0xEC, 0x08, 0x56 };
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("hojas_al_usar", "activo", 1, ini)) {
        apuntar("  [hojas_al_usar] APAGADO ([hojas_al_usar] activo=0): la sala carga todos los fondos");
        return;
    }
    g_hu_registro = GetPrivateProfileIntA("hojas_al_usar", "registro", 0, ini);
    BYTE *f = (BYTE *)(ULONG_PTR)0x441420;
    if (IsBadReadPtr(f, 16) || memcmp(f, e, 7) || memcmp((void *)(ULONG_PTR)0x641080, e_emp, 4)) {
        apuntar("  [hojas_al_usar] ⛔ 0x441420 no es la medida: la sala carga todos los fondos, como siempre");
        return;
    }
    if (!g_fx_cargar_real && !fx_enganchar_carga()) {
        apuntar("  [hojas_al_usar] ⛔ sin el gancho de carga: la sala carga todos los fondos, como siempre");
        return;
    }
    BYTE *t = (BYTE *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!t) return;
    CopyMemory(t, e, 5);
    t[5] = 0xE9;
    *(int *)(t + 6) = (int)(0x441425 - (DWORD)(ULONG_PTR)(t + 10));
    g_hu_puntero_real = (HU_PUNTERO_F)(void *)t;
    InitializeCriticalSection(&g_hu_cs);
    g_hu_portadas = GetPrivateProfileIntA("hojas_al_usar", "portadas", 1, ini);
    g_hu_firma = hu_firmar();
    hu_libreta_leer();
    for (int i = 0; i < g_hu_nd; i++) hu_meter(g_hu_vistos, &g_hu_nvistos, hu_huella(g_hu_dato[i].nom));
    BYTE s[5] = { 0xE9, 0, 0, 0, 0 };
    *(int *)(s + 1) = (int)((DWORD)(ULONG_PTR)hu_puntero - 0x441425);
    g_hu_activo = escribir_bytes(0x441420, e, s, 5, "hojas_al_usar: el puntero de una textura") != 0;
    int unavez = 0;
    static const DWORD sitios[2] = { 0x6428F1, 0x64291B };
    for (int i = 0; g_hu_activo && i < 2; i++) {               /* call 0x67A360 → call hu_existe */
        BYTE v[5] = { 0xE8, 0, 0, 0, 0 }, u[5] = { 0xE8, 0, 0, 0, 0 };
        *(int *)(v + 1) = (int)(0x67A360 - (sitios[i] + 5));
        *(int *)(u + 1) = (int)((DWORD)(ULONG_PTR)hu_existe - (sitios[i] + 5));
        if (!IsBadReadPtr((void *)(ULONG_PTR)sitios[i], 5) && !memcmp((void *)(ULONG_PTR)sitios[i], v, 5))
            unavez += escribir_bytes(sitios[i], v, u, 5, "hojas_al_usar: ¿existe la imagen?") != 0;
    }
    if (unavez == 2) {                                         /* 0x67B3CF: call 0x67B2B0 → call hu_llenar */
        BYTE v[5] = { 0xE8, 0, 0, 0, 0 }, u[5] = { 0xE8, 0, 0, 0, 0 };
        *(int *)(v + 1) = (int)(0x67B2B0 - 0x67B3D4);
        *(int *)(u + 1) = (int)((DWORD)(ULONG_PTR)hu_llenar - 0x67B3D4);
        if (!memcmp((void *)(ULONG_PTR)0x67B3CF, v, 5)) unavez += escribir_bytes(0x67B3CF, v, u, 5, "hojas_al_usar: preguntar no lee") != 0;
    }
    apuntar("  [hojas_al_usar] %s cada fondo y cada portada se carga al mostrarla · libreta: %d hojas · preguntar no lee: %d de 3 sitios",
            g_hu_activo ? "★" : "⛔ no", g_hu_nd, unavez);
}
