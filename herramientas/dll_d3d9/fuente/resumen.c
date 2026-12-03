/* resumen.c — ★ 29-nov · EL RESUMEN DE LA CARRERA PARA EL ESPECTADOR
 *
 *   anonimo03: «¿podemos poner estadísticas de modo espectador al final de cada ronda? ver cómo estaban los jugadores
 *   al terminar la carrera, quién sacó más precisión, más combo o sacó AC» → «en el juego» · «sólo en modo espectador».
 *   Destacados elegidos: mejor precisión, mayor combo, AC (todas las notas sin cortar el combo) y el más rápido.
 *
 *   LOS DATOS: la cola «C2» que el server pega al FF28 (servidor/cartel12.py; ahora va en TODAS las salas) la lee
 *     cartel12.c (k12_cola): apodo, puesto, llegada, precisión ×1000 y combo de cada uno, y el combo total de la canción
 *     (el bloque opcional «CT»: AC = combo ≥ combo total).
 *   EL DIBUJO: mientras se ve el cartel de resultado (k12_tras, cada cuadro) y SÓLO si soy espectador ([cGame+0xC01]),
 *     un panel a la izquierda: se arma con GDI en una textura propia (sólo cuando cambian los datos) y se dibuja con
 *     pb_quad_tam, escalado según el alto de la pantalla. En la sala de 12 no: ahí está el cartel de 12, que ya lo trae.
 *   ⛔ [resumen] activo=0 en d3d9_proxy.ini lo apaga. Se incluye desde d3d9_proxy.c después de booster_dibujo.c
 *   (usa cartel12.c y pausa_barra.c); k12_tras lo llama.
 */

#define RS_TW 512
#define RS_TH 512

static int    g_rs_activo = 1;
static void  *g_rs_tex = NULL, *g_rs_dev = NULL;
static int    g_rs_pool = 1, g_rs_fallo = 0, g_rs_w = 0, g_rs_h = 0, g_rs_visto = 0;
static DWORD  g_rs_serie = 0xFFFFFFFF, g_rs_ultimo = 0;
static HDC    g_rs_dc = NULL;
static DWORD *g_rs_gdi = NULL;

static int rs_gdi(void)
{
    if (g_rs_dc) return 1;
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = RS_TW; bi.bmiHeader.biHeight = -RS_TH; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    HDC dc = CreateCompatibleDC(NULL);
    void *bits = NULL;
    HBITMAP b = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0) : NULL;
    if (!b || !bits) { if (b) DeleteObject(b); if (dc) DeleteDC(dc); return 0; }
    SelectObject(dc, b);
    SetBkMode(dc, TRANSPARENT);
    g_rs_dc = dc; g_rs_gdi = (DWORD *)bits;
    return 1;
}

static int rs_textura(void *dev)
{
    if (dev != g_rs_dev) { g_rs_tex = NULL; g_rs_dev = dev; g_rs_serie = 0xFFFFFFFF; }
    if (g_rs_tex) return 1;
    if (g_rs_fallo) return 0;
    void **vt = *(void ***)dev;
    g_rs_pool = g_dispositivo_es_ex ? 0 : 1;
    long hr = ((D_CREARTEX)vt[23])(dev, RS_TW, RS_TH, 1, g_rs_pool ? 0 : 0x200, 21, (DWORD)g_rs_pool, &g_rs_tex, NULL);
    if (hr != 0 || !g_rs_tex) {
        apuntar("  [resumen] ⛔ no pude crear la textura (hr=%08lX)", (unsigned long)hr);
        g_rs_fallo = 1; g_rs_tex = NULL;
        return 0;
    }
    return 1;
}

static HFONT rs_letra(int px, int peso)
{
    return CreateFontW(-px, 0, 0, 0, peso, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                       ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}
static void rs_txt(int x, int y, int w, int h, const wchar_t *t, COLORREF c, HFONT f, UINT fmt)
{
    RECT r = { x, y, x + w, y + h };
    HGDIOBJ o = SelectObject(g_rs_dc, f);
    SetTextColor(g_rs_dc, c);
    DrawTextW(g_rs_dc, t, -1, &r, fmt | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
    SelectObject(g_rs_dc, o);
}
static void rs_caja(int x, int y, int w, int h, COLORREF c)
{
    RECT r = { x, y, x + w, y + h };
    HBRUSH b = CreateSolidBrush(c);
    FillRect(g_rs_dc, &r, b);
    DeleteObject(b);
}
static void rs_apodo(const K12_FILA *f, wchar_t *o, int n)
{
    if (!MultiByteToWideChar(1252, 0, f->apodo, -1, o, n)) o[0] = 0;
    if (!o[0]) lstrcpynW(o, L"?", n);
}
static int rs_llego(const K12_FILA *f) { return f->puesto && f->frame != 0xFFFFFFFF; }

/* arma el panel en g_rs_gdi (premultiplicado) y deja su tamaño en g_rs_w × g_rs_h */
static void rs_armar(void)
{
    const int W = 340, FILA = 24, CAB = 52;
    int n = g_k12_n < 12 ? g_k12_n : 12;
    int ord[12], k = 0;
    for (int p = 1; p <= 12; p++) for (int i = 0; i < n; i++) if (g_k12_f[i].puesto == p) ord[k++] = i;
    for (int i = 0; i < n; i++) if (!g_k12_f[i].puesto) ord[k++] = i;
    /* los destacados */
    int mp = -1, mc = -1, mr = -1, nac = 0;
    for (int i = 0; i < n; i++) {
        const K12_FILA *f = &g_k12_f[i];
        if (mp < 0 || f->pd > g_k12_f[mp].pd) mp = i;
        if (mc < 0 || f->combo > g_k12_f[mc].combo) mc = i;
        if (rs_llego(f) && (mr < 0 || f->frame < g_k12_f[mr].frame)) mr = i;
        if (g_k12_ctotal && rs_llego(f) && f->combo >= g_k12_ctotal) nac++;
    }
    int H = CAB + 22 + k * FILA + 12 + 4 * 22 + 14;
    if (H > RS_TH) H = RS_TH;
    ZeroMemory(g_rs_gdi, RS_TW * RS_TH * 4);
    rs_caja(0, 0, W, H, RGB(16, 18, 34));
    rs_caja(0, 0, W, 3, RGB(255, 105, 180));
    HFONT ft = rs_letra(19, FW_BOLD), fc = rs_letra(13, FW_SEMIBOLD), ff = rs_letra(15, FW_SEMIBOLD), fb = rs_letra(15, FW_BOLD);
    wchar_t t[160], tit[64];
    if (!MultiByteToWideChar(1252, 0, g_k12_titulo, -1, tit, 64)) tit[0] = 0;
    rs_txt(12, 6, W - 24, 24, TR(L"Resumen de la carrera"), RGB(255, 140, 200), ft, DT_LEFT);
    rs_txt(12, 29, W - 24, 18, tit, RGB(170, 178, 200), fc, DT_LEFT);
    int y = CAB;
    COLORREF gris = RGB(140, 148, 172), oro = RGB(255, 210, 70);
    rs_txt(10, y, 26, 20, L"#", gris, fc, DT_CENTER);
    rs_txt(40, y, 140, 20, TR(L"Jugador"), gris, fc, DT_LEFT);
    rs_txt(180, y, 84, 20, TR(L"Precisión"), gris, fc, DT_RIGHT);
    rs_txt(268, y, 62, 20, TR(L"Combo"), gris, fc, DT_RIGHT);
    y += 22;
    for (int j = 0; j < k; j++) {
        const K12_FILA *f = &g_k12_f[ord[j]];
        if (j & 1) rs_caja(4, y, W - 8, FILA, RGB(24, 27, 48));
        int llego = rs_llego(f), ac = g_k12_ctotal && llego && f->combo >= g_k12_ctotal;
        if (f->puesto) wsprintfW(t, L"%d", f->puesto); else lstrcpyW(t, L"—");
        rs_txt(10, y, 26, FILA, t, f->puesto == 1 ? oro : RGB(220, 224, 236), fb, DT_CENTER);
        wchar_t ap[32];
        rs_apodo(f, ap, 32);
        rs_txt(40, y, 140, FILA, ap, llego ? RGB(235, 238, 248) : gris, ff, DT_LEFT);
        wsprintfW(t, L"%d.%03d %%", (int)(f->pd / 1000), (int)(f->pd % 1000));
        rs_txt(180, y, 84, FILA, t, ord[j] == mp ? oro : RGB(220, 224, 236), ord[j] == mp ? fb : ff, DT_RIGHT);
        wsprintfW(t, L"%d", (int)f->combo);
        rs_txt(232, y, 64, FILA, t, ord[j] == mc ? oro : RGB(220, 224, 236), ord[j] == mc ? fb : ff, DT_RIGHT);
        if (ac) { rs_caja(300, y + 4, 34, FILA - 8, RGB(255, 105, 180)); rs_txt(300, y, 34, FILA, L"AC", RGB(255, 255, 255), fb, DT_CENTER); }
        y += FILA;
    }
    y += 8;
    rs_caja(10, y, W - 20, 1, RGB(60, 66, 96));
    y += 6;
    wchar_t ap[32];
    if (mp >= 0) {
        rs_apodo(&g_k12_f[mp], ap, 32);
        wsprintfW(t, TR(L"Mejor precisión: %s (%d.%03d %%)"), ap, (int)(g_k12_f[mp].pd / 1000), (int)(g_k12_f[mp].pd % 1000));
        rs_txt(12, y, W - 24, 22, t, oro, ff, DT_LEFT); y += 22;
    }
    if (mc >= 0) {
        rs_apodo(&g_k12_f[mc], ap, 32);
        wsprintfW(t, TR(L"Mayor combo: %s (%d)"), ap, (int)g_k12_f[mc].combo);
        rs_txt(12, y, W - 24, 22, t, RGB(255, 170, 90), ff, DT_LEFT); y += 22;
    }
    if (!g_k12_ctotal) lstrcpyW(t, TR(L"AC: no se sabe en esta canción"));
    else if (!nac) lstrcpyW(t, TR(L"AC: nadie"));
    else {
        lstrcpyW(t, L"AC: ");
        int primero = 1;
        for (int i = 0; i < n; i++) {
            const K12_FILA *f = &g_k12_f[i];
            if (!(rs_llego(f) && f->combo >= g_k12_ctotal)) continue;
            rs_apodo(f, ap, 32);
            if (lstrlenW(t) + lstrlenW(ap) + 3 >= 150) break;
            if (!primero) lstrcatW(t, L", ");
            lstrcatW(t, ap);
            primero = 0;
        }
    }
    rs_txt(12, y, W - 24, 22, t, RGB(255, 130, 200), ff, DT_LEFT); y += 22;
    if (mr >= 0) { rs_apodo(&g_k12_f[mr], ap, 32); wsprintfW(t, TR(L"El más rápido: %s"), ap); }
    else lstrcpyW(t, TR(L"El más rápido: nadie llegó"));
    rs_txt(12, y, W - 24, 22, t, RGB(120, 210, 255), ff, DT_LEFT);
    DeleteObject(ft); DeleteObject(fc); DeleteObject(ff); DeleteObject(fb);
    GdiFlush();
    /* el alfa: el panel, 232 con las esquinas redondeadas; afuera, transparente */
    const int R = 10, A = 232;
    for (int yy = 0; yy < H; yy++)
        for (int xx = 0; xx < W; xx++) {
            int dx = xx < R ? R - xx : xx >= W - R ? xx - (W - R - 1) : 0, dy = yy < R ? R - yy : yy >= H - R ? yy - (H - R - 1) : 0;
            DWORD a = A;
            if (dx && dy && dx * dx + dy * dy > R * R) a = 0;
            DWORD c = g_rs_gdi[yy * RS_TW + xx];
            g_rs_gdi[yy * RS_TW + xx] = (a << 24) | ((((c >> 16) & 0xFF) * a / 255) << 16) | ((((c >> 8) & 0xFF) * a / 255) << 8)
                                        | ((c & 0xFF) * a / 255);
        }
    g_rs_w = W; g_rs_h = H;
}

static int rs_subir(void)
{
    void **vt = *(void ***)g_rs_tex;
    CALC_BLOQUEO b;
    if (((T_BLOQUEAR)vt[19])(g_rs_tex, 0, &b, NULL, g_rs_pool ? 0 : 0x2000) != 0) return 0;
    for (int y = 0; y < RS_TH; y++) CopyMemory((BYTE *)b.pBits + y * b.Pitch, g_rs_gdi + y * RS_TW, RS_TW * 4);
    ((T_SOLTAR)vt[20])(g_rs_tex, 0);
    return 1;
}

static int rs_espectador(void)
{
    BYTE *g = *(BYTE **)(g_k12_base + (0x9314C8 - 0x400000));
    return g && ht_memoria_ok(g + 0xC01, 1, 0) && g[0xC01] != 0;
}

/* lo llama k12_tras, en cada cuadro del cartel de resultado */
static void rs_dibujar(void)
{
    static int leido = 0;
    if (!leido) {
        char ini[MAX_PATH];
        lstrcpyA(ini, g_carpeta); lstrcatA(ini, "d3d9_proxy.ini");
        g_rs_activo = GetPrivateProfileIntA("resumen", "activo", 1, ini) != 0;
        leido = 1;
    }
    if (!g_rs_activo || g_gr_puesto > 6 || (g_k12_tam == 2 && g_k12_cuatro == 3) || g_k12_n <= 0 || g_k12_de_carrera != g_gr_carreras || !g_ancho || !g_alto) return;
    if (!rs_espectador()) return;
    DWORD t = GetTickCount();
    if (g_rs_ultimo && t - g_rs_ultimo < 5) return;              /* una vez por cuadro */
    g_rs_ultimo = t | 1;
    void *dev = pb_dispositivo();
    if (!dev || !rs_gdi() || !rs_textura(dev)) return;
    if (g_rs_serie != g_k12_serie) {
        rs_armar();
        if (!rs_subir()) return;
        g_rs_serie = g_k12_serie;
    }
    float s = (float)g_alto / 900.0f;
    if (s < 0.75f) s = 0.75f;
    if (s > 1.6f) s = 1.6f;
    int w = (int)(g_rs_w * s), h = (int)(g_rs_h * s), x = (int)(14 * s), y = (int)(g_alto * 0.16f);
    if (y + h > (int)g_alto - 8) y = (int)g_alto - 8 - h;
    if (y < 4) y = 4;
    g_pb_quad_sw = g_rs_w; g_pb_quad_sh = g_rs_h; g_pb_quad_suave = 1;
    pb_quad_tam(dev, g_rs_tex, x, y, w, h, RS_TW, RS_TH);
    if (!g_rs_visto) {
        g_rs_visto = 1;
        apuntar("  [resumen] ★ en pantalla: %d jugadores · %dx%d en (%d, %d) · combo total %d", g_k12_n, w, h, x, y,
                (int)g_k12_ctotal);
    }
}
