/* n2h_piedras_crear.c — ★ 28-nov (anonimo03: «¿se puede hacer lo mismo para que creen sus propias piedras?»):
 *   Personalización · Piedras · «Crear la mía…». Como el creador del booster (n2h_booster_crear.c: las formas, los
 *   estilos y los símbolos son los mismos), pero arma la HOJA de la piedra (256 × 256, 4 × 4 casillas de 64):
 *     fila 0: cuatro notas · fila 1: una nota y la BARRA larga (casillas 1..3) · fila 2: una nota, la nota BLANCA y,
 *     abajo a la derecha (2 × 2 casillas), el DESTELLO · fila 3, casillas 0 y 1: quedan las del juego (los números del
 *     combo, ver pdr_componer).
 *   La casilla 0 y la barra son «la principal» (en las piedras de colores del juego, las del color de la piedra).
 *   Se guarda como «mia_N.tga» en <juego>\n2hock_piedras\ y se pone. Se incluye desde n2h_booster.c (después del
 *   creador del booster, que da bc_forma_df, bc_glifo_t, bc_cuerpo, bc_tga…).
 *   [herramienta] piedra_crear = #c1,#c2,forma,símbolo,estilo,colores,texto
 */

#define PC_L 256                      /* la hoja */
#define PC_C 64                       /* una casilla */

static COLORREF g_pc_c1 = RGB(90, 200, 255), g_pc_c2 = RGB(40, 80, 230);
static int      g_pc_forma = 4, g_pc_simb = 0, g_pc_estilo = 0, g_pc_colores = 0;
static wchar_t  g_pc_texto[8] = L"Ñ";
static HWND     g_pc_vista, g_pc_edit;
static DWORD    g_pc_px[PC_L * PC_L];                /* ARGB, alfa sin premultiplicar */
static int      g_pc_listo = 0;
static wchar_t  g_pc_estado[220];

#define PC_NCOLORES 3
static const wchar_t *const PC_COLORES[PC_NCOLORES] = { L"Mis colores: la principal y la barra", L"Mis 2 colores en todas",
                                                        L"Cada nota de su color" };
/* las 6 notas (columna, fila) y su color en las piedras del juego (la «normal») */
static const BYTE PC_NOTA[6][2] = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 0, 1 }, { 0, 2 } };
static const COLORREF PC_JUEGO[6] = { RGB(254, 255, 51), RGB(255, 153, 51), RGB(255, 51, 51), RGB(68, 51, 255),
                                      RGB(51, 255, 143), RGB(173, 255, 51) };

/* los dos colores de la nota k (0..5; 6 = la barra) */
static void pc_colores(int k, float *c1, float *c2)
{
    int mios = g_pc_colores == 1 || (g_pc_colores == 0 && (k == 0 || k == 6));
    if (mios) { bc_rgb(g_pc_c1, c1); bc_rgb(g_pc_c2, c2); return; }
    bc_rgb(PC_JUEGO[k == 6 ? 0 : k], c1);
    for (int i = 0; i < 3; i++) c2[i] = c1[i] * 0.55f;
}

/* una figura en el rectángulo (x0, y0, w, h) de la hoja: barra = cápsula a lo largo; si no, la forma elegida (w = h = 64).
 * m = el símbolo (w × h) o NULL; blanca = la nota blanca (el símbolo va gris) */
static void pc_figura(int x0, int y0, int w, int h, int barra, const float *c1, const float *c2, int blanca, const BYTE *m)
{
    const float U = PC_C / 2 * 0.92f, px = 1.0f / U;       /* 1 unidad = U píxeles: la forma (R = 0,84) mide ~50 px */
    const float rb = 15.0f, xa = 6 + rb, xb = w - 6 - rb, cy = h / 2.0f;
    int pix = g_pc_estilo == 5, est = g_pc_estilo;
    float sc[3] = { 1, 1, 1 };
    if (blanca) { sc[0] = 0.45f; sc[1] = 0.48f; sc[2] = 0.56f; }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int xx = pix ? (x / 5) * 5 + 2 : x, yy = pix ? (y / 5) * 5 + 2 : y;
            if (xx >= w) xx = w - 1;
            if (yy >= h) yy = h - 1;
            float fx = xx + 0.5f, fy = yy + 0.5f, u, v, d;
            if (barra) {
                float qx = fx < xa ? fx - xa : fx > xb ? fx - xb : 0, qy = fy - cy;
                d = (BC_SQRT(qx * qx + qy * qy) - rb) / U;
                u = qx / rb * 0.84f; v = qy / rb * 0.84f;
            } else {
                u = (fx - w / 2.0f) / U; v = (fy - h / 2.0f) / U;
                d = bc_forma_df(g_pc_forma, u, v);
            }
            float acc[4] = { 0, 0, 0, 0 };
            if (!pix && est != 1 && d > 0) bc_sobre(acc, c1[0], c1[1], c1[2], BC_EXP(-d / (px * 4.5f)) * 0.55f);   /* el halo */
            float cub = pix ? (d < 0 ? 1.f : 0.f) : bc_lim(0.5f - d / px);
            bc_cuerpo(acc, est, u, v, d, px, cub, c1, c2);
            if (m) {
                float sa = m[yy * w + xx] / 255.f;
                if (pix) sa = sa > 0.45f ? 1.f : 0.f;
                if (est == 1 && !blanca) bc_sobre(acc, c2[0] * 0.45f + 0.55f, c2[1] * 0.45f + 0.55f, c2[2] * 0.45f + 0.55f, sa);
                else {
                    int sx = xx - 1, sy = yy - 2;
                    float so = sx >= 0 && sy >= 0 && !blanca ? m[sy * w + sx] / 255.f * 0.45f * cub : 0;
                    bc_sobre(acc, 0, 0, 0, so);
                    bc_sobre(acc, sc[0], sc[1], sc[2], sa * 0.97f);
                }
            }
            g_pc_px[(y0 + y) * PC_L + x0 + x] = bc_argb(acc);
        }
}

static void pc_generar(void)
{
    static BYTE m[PC_C * PC_C];
    ZeroMemory(g_pc_px, sizeof(g_pc_px));
    bc_glifo_t(g_pc_simb, PC_C, 0.46f, m, g_pc_texto);
    float c1[3], c2[3];
    for (int k = 0; k < 6; k++) {
        pc_colores(k, c1, c2);
        pc_figura(PC_NOTA[k][0] * PC_C, PC_NOTA[k][1] * PC_C, PC_C, PC_C, 0, c1, c2, 0, m);
    }
    float b1[3] = { 1, 1, 1 }, b2[3] = { 0.80f, 0.82f, 0.88f };
    pc_figura(PC_C, 2 * PC_C, PC_C, PC_C, 0, b1, b2, 1, m);                       /* la nota blanca */
    pc_colores(6, c1, c2);
    pc_figura(PC_C, PC_C, 3 * PC_C, PC_C, 1, c1, c2, 0, NULL);                    /* la barra */
    /* el destello: blanco (con un toque del color 1 si son tus colores), blando, un poco en rombo */
    float t[3] = { 1, 1, 1 };
    if (g_pc_colores != 2) { bc_rgb(g_pc_c1, t); for (int i = 0; i < 3; i++) t[i] = 0.85f + 0.15f * t[i]; }
    const int D = 2 * PC_C;
    for (int y = 0; y < D; y++)
        for (int x = 0; x < D; x++) {
            float dx = (x + 0.5f - D / 2.0f) / (D / 2.0f), dy = (y + 0.5f - D / 2.0f) / (D / 2.0f);
            float r = 0.65f * BC_SQRT(dx * dx + dy * dy) + 0.35f * 0.75f * (BC_ABS(dx) + BC_ABS(dy));
            float a = r < 0.30f ? 1.f : BC_EXP(-((r - 0.30f) / 0.22f) * ((r - 0.30f) / 0.22f));
            float acc[4] = { 0, 0, 0, 0 };
            bc_sobre(acc, t[0], t[1], t[2], a);
            g_pc_px[(2 * PC_C + y) * PC_L + 2 * PC_C + x] = bc_argb(acc);
        }
    g_pc_listo = 1;
    if (g_pc_vista) InvalidateRect(g_pc_vista, NULL, FALSE);
}

static void pc_aviso(const wchar_t *t)
{
    lstrcpynW(g_pc_estado, t, 220);
    if (g_n2_pag[N2P_PC]) InvalidateRect(g_n2_pag[N2P_PC], NULL, FALSE);
}

/* «Crear y poner»: mia_N.tga en la carpeta de piedras, y se elige */
static void pc_crear(void)
{
    pc_generar();
    wchar_t d[MAX_PATH * 2], a[MAX_PATH * 2], nom[32];
    pdr_carpeta(d);
    CreateDirectoryW(d, NULL);
    int num = 1;
    for (; num < 1000; num++) {
        wsprintfW(nom, L"mia_%d.tga", num);
        lstrcpyW(a, d); lstrcatW(a, nom);
        if (GetFileAttributesW(a) == INVALID_FILE_ATTRIBUTES) break;
    }
    if (!bc_tga(a, g_pc_px, PC_L, PC_L, 0)) { pc_aviso(TR(L"No se pudo escribir en la carpeta de piedras.")); return; }
    pie_listar();
    int i = 0;
    for (; i < g_pie_n; i++) if (!lstrcmpiW(g_pie_nombre[i], nom)) break;
    wchar_t t[220], vis[32];
    lstrcpynW(vis, nom, 32);
    vis[lstrlenW(vis) - 4] = 0;
    for (wchar_t *c = vis; *c; c++) if (*c == L'_') *c = L' ';
    if (i >= g_pie_n) { wsprintfW(t, TR(L"Se guardó «%s», pero no aparece en la galería."), vis); pc_aviso(t); return; }
    g_pie_pag = (i + 1) / PIE_POR_PAG;
    pie_elegir(i + 1);
    wsprintfW(t, TR(L"Listo: «%s» puesta. Queda en la galería de piedras. Si estás corriendo se ve al momento; si no, en la próxima carrera."), vis);
    pc_aviso(t);
    pie_aviso(t);
}

/* la vista: la hoja entera (sobre cuadritos, para ver lo transparente), la principal grande y la barra */
static LRESULT CALLBACK pc_vista_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_TIMER) {
        if (!IsWindowVisible(h)) return 0;
        if (g_pc_edit) {
            wchar_t t[8];
            GetWindowTextW(g_pc_edit, t, 4);
            if (lstrcmpW(t, g_pc_texto)) { lstrcpynW(g_pc_texto, t, 8); if (BC_SIMB_G[g_pc_simb] == 1) pc_generar(); ht_pedir_guardar(); }
        }
        if (!g_pc_listo) pc_generar();
        return 0;
    }
    if (m != WM_PAINT) return DefWindowProcW(h, m, wp, lp);
    PAINTSTRUCT ps;
    HDC d0 = BeginPaint(h, &ps);
    RECT c; GetClientRect(h, &c);
    int W = c.right, Hh = c.bottom;
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -Hh; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    void *bits = NULL;
    HDC dc = CreateCompatibleDC(d0);
    HBITMAP bm = CreateDIBSection(d0, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (dc && bm && bits) {
        HGDIOBJ ob = SelectObject(dc, bm);
        DWORD *px = (DWORD *)bits;
        const int hx = 2, hy = 22, hl = 162, rx = 172, rw = 158;
        bc_caja(px, W, Hh, 0, 0, W, Hh, RGB(14, 16, 30));
        for (int y = 0; y < hl; y += 9)
            for (int x = 0; x < hl; x += 9)
                bc_caja(px, W, Hh, hx + x, hy + y, x + 9 > hl ? hl - x : 9, y + 9 > hl ? hl - y : 9,
                        ((x / 9 + y / 9) & 1) ? RGB(36, 40, 62) : RGB(26, 29, 46));
        bc_caja(px, W, Hh, rx + 31, hy, 96, 96, RGB(28, 31, 50));
        bc_caja(px, W, Hh, rx, 124, rw, 52, RGB(28, 31, 50));
        bc_caja(px, W, Hh, rx, 180, 77, 14, g_pc_c1);
        bc_caja(px, W, Hh, rx + 81, 180, 77, 14, g_pc_c2);
        if (g_pc_listo) {
            static DWORD nota[PC_C * PC_C], barra[3 * PC_C * PC_C];
            for (int y = 0; y < PC_C; y++) {
                CopyMemory(nota + y * PC_C, g_pc_px + y * PC_L, PC_C * 4);
                CopyMemory(barra + y * 3 * PC_C, g_pc_px + (PC_C + y) * PC_L + PC_C, 3 * PC_C * 4);
            }
            bc_pintar_en(px, W, Hh, hx, hy, hl, hl, g_pc_px, PC_L, PC_L);
            bc_pintar_en(px, W, Hh, rx + 31, hy, 96, 96, nota, PC_C, PC_C);
            bc_pintar_en(px, W, Hh, rx, 124, rw, 52, barra, 3 * PC_C, PC_C);
        }
        SetBkMode(dc, TRANSPARENT);
        HGDIOBJ of = SelectObject(dc, g_n2_f);
        SetTextColor(dc, RGB(200, 206, 220));
        RECT r1 = { hx, 3, hx + hl, 21 }, r2 = { rx, 3, rx + rw, 21 }, r3 = { rx, 104, rx + rw, 122 };
        DrawTextW(dc, TR(L"La hoja (256 x 256)"), -1, &r1, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DrawTextW(dc, TR(L"La principal"), -1, &r2, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DrawTextW(dc, TR(L"La barra (nota larga)"), -1, &r3, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, of);
        BitBlt(d0, 0, 0, W, Hh, dc, 0, 0, SRCCOPY);
        SelectObject(dc, ob);
    }
    if (bm) DeleteObject(bm);
    if (dc) DeleteDC(dc);
    EndPaint(h, &ps);
    return 0;
}

/* el ini: #c1,#c2,forma,símbolo,estilo,colores,texto (UTF-8) */
static void pc_leer_ini(void)
{
    char s[128];
    GetPrivateProfileStringA("herramienta", "piedra_crear", "", s, sizeof(s), g_ht_ini);
    if (!s[0]) return;
    char *campo[7] = { 0 };
    int n = 0;
    campo[n++] = s;
    for (char *p = s; *p && n < 7; p++) if (*p == ',') { *p = 0; campo[n++] = p + 1; }
    if (n < 6) return;
    g_pc_c1 = n2_hex(campo[0], g_pc_c1);
    g_pc_c2 = n2_hex(campo[1], g_pc_c2);
    int v;
    v = bc_num(campo[2]); if (v >= 0 && v < BC_NFORMAS) g_pc_forma = v;
    v = bc_num(campo[3]); if (v >= 0 && v < BC_NSIMB) g_pc_simb = v;
    v = bc_num(campo[4]); if (v >= 0 && v < BC_NESTILOS) g_pc_estilo = v;
    v = bc_num(campo[5]); if (v >= 0 && v < PC_NCOLORES) g_pc_colores = v;
    if (n >= 7 && !MultiByteToWideChar(CP_UTF8, 0, campo[6], -1, g_pc_texto, 4)) g_pc_texto[0] = 0;
}
static void pc_guardar(HT_BUF *x, const char *eol)
{
    char u[128], tx[16];
    if (!WideCharToMultiByte(CP_UTF8, 0, g_pc_texto, -1, tx, sizeof(tx), NULL, NULL)) tx[0] = 0;
    for (char *p = tx; *p; p++) if (*p == ',') *p = ' ';
    wsprintfA(u, "#%02X%02X%02X,#%02X%02X%02X,%d,%d,%d,%d,%s", GetRValue(g_pc_c1), GetGValue(g_pc_c1), GetBValue(g_pc_c1),
              GetRValue(g_pc_c2), GetGValue(g_pc_c2), GetBValue(g_pc_c2), g_pc_forma, g_pc_simb, g_pc_estilo, g_pc_colores, tx);
    ht_buf_poner(x, "piedra_crear", u, eol);
}

static void pc_ver(int si)
{
    if (g_n2_pag[N2P_PIEDRAS]) ShowWindow(g_n2_pag[N2P_PIEDRAS], si ? SW_HIDE : SW_SHOW);
    if (g_n2_pag[N2P_PC]) ShowWindow(g_n2_pag[N2P_PC], si ? SW_SHOW : SW_HIDE);
    if (si && !g_pc_listo) pc_generar();
}

static void pc_combos(void)
{
    for (int i = 0; i < g_n2n; i++) {
        if (g_n2c[i].tipo != C_COMBO || !g_n2c[i].h) continue;
        int r = g_n2c[i].ref, sel = r == L_PC_FORMA ? g_pc_forma : r == L_PC_SIMB ? g_pc_simb : r == L_PC_ESTILO ? g_pc_estilo
                                    : r == L_PC_COLORES ? g_pc_colores : -1;
        if (sel >= 0) SendMessageW(g_n2c[i].h, CB_SETCURSEL, (WPARAM)sel, 0);
    }
    if (g_pc_edit) SetWindowTextW(g_pc_edit, g_pc_texto);
}

static void pc_lista(int ref, int k)
{
    if (k < 0) return;
    if (ref == L_PC_FORMA) g_pc_forma = k;
    else if (ref == L_PC_SIMB) g_pc_simb = k;
    else if (ref == L_PC_ESTILO) g_pc_estilo = k;
    else if (ref == L_PC_COLORES) g_pc_colores = k;
    ht_pedir_guardar();
    pc_generar();
}

static int pc_comando(int ref)
{
    switch (ref) {
    case B_PC_ABRIR: pc_ver(1); return 1;
    case B_PC_VOLVER: pc_ver(0); return 1;
    case B_PC_C1: if (n2_elegir_color(&g_pc_c1)) { ht_pedir_guardar(); pc_generar(); } return 1;
    case B_PC_C2: if (n2_elegir_color(&g_pc_c2)) { ht_pedir_guardar(); pc_generar(); } return 1;
    case B_PC_CAMBIAR: { COLORREF t = g_pc_c1; g_pc_c1 = g_pc_c2; g_pc_c2 = t; ht_pedir_guardar(); pc_generar(); return 1; }
    case B_PC_AZAR: {
        DWORD s = GetTickCount() * 2654435761u;
        float h1 = (s & 0xFFFF) / 65535.f, h2 = h1 + 0.06f + ((s >> 16) & 0xFF) / 255.f * 0.12f;   /* dos tonos vecinos */
        COLORREF c[2];
        for (int i = 0; i < 2; i++) {
            float hh = (i ? h2 : h1) * 6; hh -= 6 * (int)(hh / 6);
            int sec = (int)hh; float f = hh - sec, q = 1 - f;
            float r = 0, g = 0, b = 0;
            switch (sec) { case 0: r = 1; g = f; break; case 1: r = q; g = 1; break; case 2: g = 1; b = f; break;
                           case 3: g = q; b = 1; break; case 4: r = f; b = 1; break; default: r = 1; b = q; }
            float k = i ? 0.55f : 1.0f;                          /* el 2, más oscuro: el degradado */
            c[i] = RGB((int)((40 + r * 215) * k), (int)((40 + g * 215) * k), (int)((40 + b * 215) * k));
        }
        g_pc_c1 = c[0]; g_pc_c2 = c[1];
        g_pc_forma = (s >> 8) % BC_NFORMAS;
        g_pc_simb = (s >> 11) % (BC_NSIMB - 1);                  /* con «sin símbolo», sin el texto */
        g_pc_estilo = (s >> 15) % BC_NESTILOS;
        pc_combos();
        ht_pedir_guardar();
        pc_generar();
        return 1;
    }
    case B_PC_CREAR: pc_crear(); return 1;
    }
    return 0;
}

/* lo arma n2_per_maquetar: la página N2P_PC (se abre con «Crear la mía…» de Piedras y vuelve con «◄ Volver») */
static void pc_maquetar(void)
{
    static int registrada = 0;
    if (!registrada) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize = sizeof(wc); wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpfnWndProc = pc_vista_proc; wc.lpszClassName = L"N2HPieCrear";
        RegisterClassExW(&wc);
        registrada = 1;
        pc_leer_ini();
    }
    n2_lienzo(N2P_PC);
    const int Y0 = 8;
    n2_lbl(8, Y0, 230, 20, L"Crea tu propia piedra", N2_C_ACENTO, N2_IZQ);
    n2_boton(250, Y0 - 2, 88, 24, L"◄ Volver", B_PC_VOLVER);
    g_pc_vista = CreateWindowExW(0, L"N2HPieCrear", L"", WS_CHILD | WS_VISIBLE, 3 + 8, 3 + Y0 + 26, 332, 196,
                                 g_n2_pag[N2P_PC], NULL, GetModuleHandleA(NULL), NULL);
    if (g_pc_vista) SetTimer(g_pc_vista, 1, 150, NULL);
    int y = Y0 + 230;
    n2_boton(14, y, 100, 26, L"Color 1...", B_PC_C1);
    n2_boton(118, y, 100, 26, L"Color 2...", B_PC_C2);
    n2_boton(222, y, 116, 26, L"Intercambiar", B_PC_CAMBIAR);
    y += 32;
    static const wchar_t *ET[4] = { L"Forma", L"Símbolo", L"Estilo", L"Colores" };
    static const int REF[4] = { L_PC_FORMA, L_PC_SIMB, L_PC_ESTILO, L_PC_COLORES };
    for (int t = 0; t < 4; t++, y += 28) {
        n2_lbl(14, y + 2, 60, 22, ET[t], N2_TEXTO, N2_IZQ);
        HWND cb = n2_combo_lista(78, y, 260, 22, REF[t], 0);
        if (!cb) continue;
        const wchar_t *const *lista = t == 0 ? BC_FORMAS : t == 1 ? BC_SIMB_N : t == 2 ? BC_ESTILOS : PC_COLORES;
        int n = t == 0 ? BC_NFORMAS : t == 1 ? BC_NSIMB : t == 2 ? BC_NESTILOS : PC_NCOLORES;
        for (int i = 0; i < n; i++) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)TR(lista[i]));
        if (t == 1) {
            y += 28;
            n2_lbl(14, y + 2, 60, 22, L"Texto", N2_TEXTO, N2_IZQ);
            g_pc_edit = n2_edit_v(78, y, 70, 24, g_pc_texto);
            if (g_pc_edit) SendMessageW(g_pc_edit, EM_LIMITTEXT, 3, 0);
            n2_lbl(156, y + 3, 182, 22, L"(hasta 3 letras: «Ñ», «R2»...)", N2_SUAVE, N2_IZQ);
        }
    }
    pc_combos();
    y += 6;
    n2_boton(14, y, 100, 30, L"Al azar", B_PC_AZAR);
    n2_boton(118, y, 220, 30, L"Crear y poner", B_PC_CREAR);
    y += 38;
    n2_lbl(14, y, 324, 60, NULL, N2_SUAVE, N2_PARR); g_n2l[g_n2nl - 1].dyn = g_pc_estado;
    if (!g_pc_estado[0])
        lstrcpyW(g_pc_estado, TR(L"Elige los colores, la forma, el símbolo y el estilo: la vista se actualiza al momento. "
                                 L"«Crear y poner» la guarda como «mia N» en la galería de piedras y la pone en la carrera."));
    if (g_n2_pag[N2P_PC]) ShowWindow(g_n2_pag[N2P_PC], SW_HIDE);
}
