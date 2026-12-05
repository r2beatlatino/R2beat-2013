/* carteles_anim.c — los carteles del resultado ANIMADOS (BONUS TIME, EXP x2, RCOIN, Bono Soplón, Bono Sapo) — 05-dic-2026
 *
 *   anonimo03: «los bonos que pusimos se supone que son gifs y en el juego se veran igual?». El juego dibuja cada renglón
 *   de bonus del resultado como un RECORTE FIJO de una hoja (`rnr_script/bonus.xml` → Sprite → Cut) ⇒ el pak
 *   `rnr_ui_lt_bonus_time.pak` (herramientas/bonus_time/armar_paks.py) sólo puede poner UN cuadro de cada GIF.
 *
 * ★ LA IDEA (la misma del botón del booster, booster.c): reescribir ESOS rectángulos de la hoja con el cuadro que toca.
 *   Las hojas se reconocen por su nombre al cargarse, con el MISMO trampolín de la carga de texturas que usa isla_fx.c
 *   (0x641620, `fx_enganchar_carga`): un solo gancho para los dos.
 *       rnr_game/image/04          (134, 5, 138, 86)   BONUS TIME     (bonos 7 y 8)
 *       rnr_ui/multi/04_3_kr       (12, 389, 139, 72)  EXP x2         (bono 126)
 *                                  (6, 4, 140, 78)     RCOIN          (bono 51)
 *       rnr_ui/gacha/gacha_bonus   (144, 6, 135, 89)   Bono Soplón    (bono 101)
 *                                  (280, 6, 135, 89)   Bono Sapo      (bono 103)
 *
 * ⏳ PASO 1 (esto): LA SONDA. ¿Esas hojas pasan por 0x641620? ¿con qué nombre, tamaño y formato? ¿escribir en ellas se ve
 *   en el resultado? Nada se prende sin el ini:
 *       [carteles_anim]
 *       sonda=1          ; anota en d3d9_proxy.log las hojas (y los primeros nombres de rnr_ui/multi, rnr_game/image, gacha)
 *       prueba_color=1   ; pinta de MAGENTA los 5 rectángulos al cargarse la hoja (para verlo en el resultado)
 */

typedef void (__stdcall *CA_DESC_F)(void *t, UINT nivel, DWORD *desc);           /* GetLevelDesc (17) */
typedef DWORD (__stdcall *CA_NIVELES_F)(void *t);                                 /* GetLevelCount (13) */
typedef HRESULT (__stdcall *CA_LOCK_F)(void *t, UINT nivel, void *lr, const RECT *r, DWORD flags);   /* LockRect (19) */
typedef HRESULT (__stdcall *CA_UNLOCK_F)(void *t, UINT nivel);                    /* UnlockRect (20) */
#define CAV(p) (*(void ***)(p))

typedef struct { const char *hoja; RECT r; const char *nombre; } CA_RECT;
static const CA_RECT CA_RECTS[] = {
    { "rnr_game/image/04.",        { 134, 5, 134 + 138, 5 + 86 },   "BONUS TIME" },
    { "rnr_ui/multi/04_3_kr.",     { 12, 389, 12 + 139, 389 + 72 }, "EXP x2" },
    { "rnr_ui/multi/04_3_kr.",     { 6, 4, 6 + 140, 4 + 78 },       "RCOIN" },
    { "rnr_ui/gacha/gacha_bonus.", { 144, 6, 144 + 135, 6 + 89 },   "Bono Soplon" },
    { "rnr_ui/gacha/gacha_bonus.", { 280, 6, 280 + 135, 6 + 89 },   "Bono Sapo" },
};
#define CA_N ((int)(sizeof(CA_RECTS) / sizeof(CA_RECTS[0])))

static int g_ca_sonda = 0, g_ca_prueba = 0;
static volatile LONG g_ca_cargas = 0, g_ca_vistos = 0;

/* minúsculas y '/' (el nombre puede venir con '\\' o con «rnr_ui_LT») */
static void ca_normal(const char *s, char *d, int cap)
{
    int i = 0;
    for (; s[i] && i < cap - 1; i++) {
        char c = s[i];
        if (c == '\\') c = '/';
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        d[i] = c;
    }
    d[i] = 0;
}

static int ca_contiene(const char *s, const char *sub)
{
    for (; *s; s++) {
        int k = 0;
        while (sub[k] && s[k] == sub[k]) k++;
        if (!sub[k]) return 1;
    }
    return 0;
}

/* un píxel magenta en el formato de la hoja: 21/22 = 32 bits · 25 A1R5G5B5 · 26 A4R4G4B4 · 23 R5G6B5 · 24 X1R5G5B5 */
static int ca_bytes(DWORD f) { return f == 21 || f == 22 ? 4 : (f >= 23 && f <= 26) ? 2 : 0; }
static DWORD ca_magenta(DWORD f)
{
    switch (f) {
    case 21: case 22: return 0xFFFF00FF;
    case 25: case 24: return 0xFC1F;
    case 26: return 0xFF0F;
    case 23: return 0xF81F;
    }
    return 0;
}

static void ca_pintar(void *tex, DWORD fmt, UINT w, UINT h, UINT niveles, const RECT *r0, const char *nombre)
{
    int b = ca_bytes(fmt);
    if (!b) { apuntar("  [carteles_anim] ⚠ formato %u: no sé escribirlo (%s)", fmt, nombre); return; }
    for (UINT nv = 0; nv < niveles && nv < 8; nv++) {
        RECT r = { r0->left >> nv, r0->top >> nv, r0->right >> nv, r0->bottom >> nv };
        if ((UINT)r.right > (w >> nv) || (UINT)r.bottom > (h >> nv) || r.right <= r.left || r.bottom <= r.top) break;
        struct { INT pitch; BYTE *bits; } lr = { 0, NULL };
        HRESULT hr = ((CA_LOCK_F)CAV(tex)[19])(tex, nv, &lr, &r, 0);
        if (hr < 0 || !lr.bits) { apuntar("  [carteles_anim] ⚠ LockRect nivel %u de «%s»: 0x%08X", nv, nombre, (DWORD)hr); return; }
        DWORD c = ca_magenta(fmt);
        for (LONG y = 0; y < r.bottom - r.top; y++) {
            BYTE *p = lr.bits + y * lr.pitch;
            for (LONG x = 0; x < r.right - r.left; x++) {
                if (b == 4) ((DWORD *)p)[x] = c;
                else ((WORD *)p)[x] = (WORD)c;
            }
        }
        ((CA_UNLOCK_F)CAV(tex)[20])(tex, nv);
    }
}

/* la llama fx_cargar (isla_fx.c) después de CADA textura que el juego carga bien */
static void ca_textura_cargada(BYTE *obj)
{
    if (!g_ca_sonda && !g_ca_prueba) return;
    if (!obj || IsBadReadPtr(obj, 0x48)) return;
    InterlockedIncrement(&g_ca_cargas);
    DWORD largo = *(DWORD *)(obj + 0x14), cap = *(DWORD *)(obj + 0x18);
    const char *nom = cap >= 16 ? *(const char **)(obj + 4) : (const char *)(obj + 4);
    if (!largo || largo > 300 || !nom || IsBadReadPtr(nom, largo)) return;
    char ruta[304], n[304];
    lstrcpynA(ruta, nom, (int)largo + 1);
    ca_normal(ruta, n, sizeof(n));
    int es = -1;
    for (int i = 0; i < CA_N; i++) if (ca_contiene(n, CA_RECTS[i].hoja)) { es = i; break; }
    if (es < 0) {
        if (g_ca_sonda && (ca_contiene(n, "rnr_ui/multi/") || ca_contiene(n, "rnr_game/image/") || ca_contiene(n, "gacha"))
            && InterlockedIncrement(&g_ca_vistos) <= 60)
            apuntar("  [carteles_anim] sonda: carga %ld «%s» (no es una de las hojas)", g_ca_cargas, ruta);
        return;
    }
    void **primero = *(void ***)(obj + 0x3C), **ultimo = *(void ***)(obj + 0x40);
    if (!primero || ultimo <= primero || IsBadReadPtr(primero, sizeof(void *))) {
        apuntar("  [carteles_anim] ⚠ «%s»: sin texturas en el objeto", ruta);
        return;
    }
    void *t0 = *primero;
    DWORD d[8] = { 0 }, niveles = 0;
    if (t0 && !IsBadReadPtr(t0, sizeof(void *))) {
        ((CA_DESC_F)CAV(t0)[17])(t0, 0, d);
        niveles = ((CA_NIVELES_F)CAV(t0)[13])(t0);
    }
    apuntar("  [carteles_anim] ★ hoja «%s» (carga %ld): objeto %p · %d textura(s) · la 1.ª %p %ux%u formato %u niveles %u",
            ruta, g_ca_cargas, obj, (int)(ultimo - primero), t0, d[6], d[7], d[0], niveles);
    if (g_ca_prueba && t0)
        for (int i = 0; i < CA_N; i++)
            if (ca_contiene(n, CA_RECTS[i].hoja)) {
                ca_pintar(t0, d[0], d[6], d[7], niveles, &CA_RECTS[i].r, CA_RECTS[i].nombre);
                apuntar("  [carteles_anim] prueba_color: «%s» pintado de magenta", CA_RECTS[i].nombre);
            }
}

static void carteles_anim_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    g_ca_sonda = GetPrivateProfileIntA("carteles_anim", "sonda", 0, ini);
    g_ca_prueba = GetPrivateProfileIntA("carteles_anim", "prueba_color", 0, ini);
    if (!g_ca_sonda && !g_ca_prueba) return;                 /* ⏳ paso 1: sin el ini no se engancha nada */
    if (!g_fx_cargar_real && !fx_enganchar_carga()) {
        apuntar("  [carteles_anim] ⛔ no pude enganchar la carga de texturas: nada");
        g_ca_sonda = g_ca_prueba = 0;
        return;
    }
    apuntar("  [carteles_anim] SONDA%s: anoto las hojas de los carteles del resultado al cargarse",
            g_ca_prueba ? " + prueba_color (los 5 lugares en magenta)" : "");
}
