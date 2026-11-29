/* n2h_booster_crear.c — ★ 28-nov (anonimo03: «¿podemos crear nuestros propios boosters con efectos?» → «Creador en el
 *   panel»): Personalización · Booster · «Crear el mío…».
 *   Dos colores, una forma, un símbolo (o un texto de hasta 3 letras), un estilo y un aura animada: Ñ2Hock dibuja el botón
 *   (sin carga, lleno y lleno_2, que parpadea) y el aura, los guarda como ejemplos «mio_N» en
 *   <juego>\n2hock_booster\ejemplos\Boton\ y \Aura\ (TGA, con su transparencia) y los pone.
 *   El aura animada va en UNA tira TGA marcada «N2TIRA» (los cuadros uno debajo del otro): booster.c la parte en cuadros.
 *   Se incluye desde n2h_booster.c (usa bo_instalar, bo_ej_llenar y los ayudantes de n2h_ventana.c).
 *   [herramienta] booster_crear = #c1,#c2,forma,símbolo,estilo,aura,texto
 */

#define BC_L   81                     /* el botón */
#define BC_A   192                    /* el aura (cuadrada) */
#define BC_NC  20                     /* cuadros del aura: 20 × 192 = 3840 de alto (el TGA aguanta 4096) */
#define BC_MS  70                     /* ms por cuadro (con «Animación 50 %», 140) */

#define BC_SQRT(x)  __builtin_sqrtf(x)
#define BC_EXP(x)   __builtin_expf(x)
#define BC_COS(x)   __builtin_cosf(x)
#define BC_SIN(x)   __builtin_sinf(x)
#define BC_ATAN2(y, x) __builtin_atan2f(y, x)
#define BC_ABS(x)   __builtin_fabsf(x)
#define BC_PI       3.14159265f

static COLORREF g_bc_c1 = RGB(255, 70, 170), g_bc_c2 = RGB(70, 220, 255);
static int      g_bc_forma = 0, g_bc_simb = 1, g_bc_estilo = 0, g_bc_aura = 1;
static wchar_t  g_bc_texto[8] = L"Ñ", g_bc_hecho_txt[8];
static HWND     g_bc_vista, g_bc_edit;
static DWORD    g_bc_px[3][BC_L * BC_L];             /* 0 sin carga · 1 lleno · 2 lleno_2 (ARGB, alfa sin premultiplicar) */
static DWORD   *g_bc_aura_px;                        /* BC_NC cuadros de BC_A × BC_A, o NULL (sin aura) */
static int      g_bc_listo = 0;
static wchar_t  g_bc_estado[220];

/* ★ 28-nov (anonimo03: «¿podemos agregar más modelos?»): + formas, estilos, símbolos y auras */
#define BC_NFORMAS 9
#define BC_NESTILOS 6
#define BC_NAURAS 10
static const wchar_t *const BC_FORMAS[BC_NFORMAS] = { L"Círculo", L"Cuadrado redondeado", L"Hexágono", L"Rombo", L"Estrella",
                                                      L"Octágono", L"Corazón", L"Escudo", L"Engranaje" };
static const wchar_t *const BC_ESTILOS[BC_NESTILOS] = { L"Degradado", L"Neón", L"Cristal", L"Metal", L"Anillo doble", L"Píxel" };
static const wchar_t *const BC_AURAS[BC_NAURAS] = { L"Sin aura", L"Anillo de colores", L"Chispas", L"Pulso", L"Símbolos en órbita",
                                                    L"Rayos", L"Espiral", L"Arcoíris", L"Burbujas", L"Fuego" };
#define BC_NSIMB 26
static const wchar_t *const BC_SIMB_N[BC_NSIMB] = { L"Sin símbolo", L"Estrella", L"Rayo", L"Corazón", L"Notas", L"Corona",
                                                    L"Flecha", L"Copo de nieve", L"Flor", L"Calavera", L"Yin yang",
                                                    L"Sol", L"Luna", L"Pica", L"Diamante", L"Trébol", L"Espadas",
                                                    L"Caballo", L"Ancla", L"Avión", L"Paz", L"Pelota", L"Destello",
                                                    L"Engranaje", L"Cometa", L"Texto (escríbelo abajo)" };
static const wchar_t BC_SIMB_G[BC_NSIMB] = { 0, 0x2605, 0x26A1, 0x2665, 0x266B, 0x265B, 0x27A4, 0x2744, 0x273F, 0x2620, 0x262F,
                                             0x2600, 0x263E, 0x2660, 0x2666, 0x2663, 0x2694, 0x265E, 0x2693, 0x2708, 0x262E,
                                             0x26BD, 0x2726, 0x2699, 0x2604, 1 };

static float bc_lim(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

/* el símbolo `simb` (o el texto) como máscara lado × lado (0..255): GDI lo dibuja a 4× y se promedia; centrado por la tinta */
static void bc_glifo_t(int simb, int lado, float alto, BYTE *m, const wchar_t *texto)
{
    ZeroMemory(m, (SIZE_T)lado * lado);
    if (simb < 0 || simb >= BC_NSIMB || !BC_SIMB_G[simb]) return;
    int es_texto = BC_SIMB_G[simb] == 1;
    wchar_t t[8];
    if (es_texto) { lstrcpynW(t, texto, 4); if (!t[0]) return; }
    else { t[0] = BC_SIMB_G[simb]; t[1] = 0; }
    int S = lado * 4, n = lstrlenW(t);
    BITMAPINFO bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = S; bi.bmiHeader.biHeight = -S; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    HDC dc = CreateCompatibleDC(NULL);
    void *bits = NULL;
    HBITMAP b = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0) : NULL;
    if (!b || !bits) { if (b) DeleteObject(b); if (dc) DeleteDC(dc); return; }
    HGDIOBJ ob = SelectObject(dc, b);
    ZeroMemory(bits, (SIZE_T)S * S * 4);
    int h = (int)(S * alto / (es_texto && n > 1 ? (n == 2 ? 1.45f : 1.9f) : 1.0f));
    HFONT f = CreateFontW(-h, 0, 0, 0, es_texto ? FW_BLACK : FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0,
                          es_texto ? L"Arial Black" : L"Segoe UI Symbol");
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    RECT r = { -S, 0, 2 * S, S };
    DrawTextW(dc, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    GdiFlush();
    const DWORD *p = (const DWORD *)bits;
    int x0 = S, y0 = S, x1 = -1, y1 = -1;
    for (int y = 0; y < S; y++)
        for (int x = 0; x < S; x++)
            if (p[y * S + x] & 0xFF00) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (x1 >= 0) {
        /* centrado por la tinta y, si se pasa del alto pedido (texto largo), achicado */
        float iw = (float)(x1 - x0 + 1), ih = (float)(y1 - y0 + 1), lim = S * alto, esc = 1;
        if (iw > lim * 1.05f || ih > lim * 1.05f) esc = lim / (iw > ih ? iw : ih);
        float cx = (x0 + x1 + 1) / 2.0f, cy = (y0 + y1 + 1) / 2.0f;
        for (int y = 0; y < lado; y++)
            for (int x = 0; x < lado; x++) {
                int suma = 0;
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 4; i++) {
                        float dx = (x * 4 + i + 0.5f - S / 2.0f) / esc + cx, dy = (y * 4 + j + 0.5f - S / 2.0f) / esc + cy;
                        int sx = (int)dx, sy = (int)dy;
                        if (sx >= 0 && sy >= 0 && sx < S && sy < S) suma += (p[sy * S + sx] >> 8) & 0xFF;
                    }
                m[y * lado + x] = (BYTE)(suma / 16);
            }
    }
    SelectObject(dc, of); DeleteObject(f);
    SelectObject(dc, ob); DeleteObject(b); DeleteDC(dc);
}

static void bc_glifo(int simb, int lado, float alto, BYTE *m) { bc_glifo_t(simb, lado, alto, m, g_bc_texto); }

/* desenfoque de caja (dos pasadas, horizontal y vertical) sobre un lado × lado de floats */
static void bc_desenfocar(float *v, int lado, int r)
{
    float *t = (float *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)lado * lado * sizeof(float));
    if (!t) return;
    for (int y = 0; y < lado; y++)
        for (int x = 0; x < lado; x++) {
            float s = 0; int c = 0;
            for (int k = -r; k <= r; k++) { int xx = x + k; if (xx >= 0 && xx < lado) { s += v[y * lado + xx]; c++; } }
            t[y * lado + x] = s / (2 * r + 1);
        }
    for (int y = 0; y < lado; y++)
        for (int x = 0; x < lado; x++) {
            float s = 0;
            for (int k = -r; k <= r; k++) { int yy = y + k; if (yy >= 0 && yy < lado) s += t[yy * lado + x]; }
            v[y * lado + x] = s / (2 * r + 1);
        }
    HeapFree(GetProcessHeap(), 0, t);
}

/* la forma: distancia con signo (< 0 adentro), en unidades de [-1, 1] */
static float bc_forma_df(int forma, float u, float v)
{
    const float R = 0.84f;
    switch (forma) {
    case 1: {                                                    /* cuadrado redondeado */
        float k = 0.28f, qx = BC_ABS(u) - (R - k), qy = BC_ABS(v) - (R - k);
        float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0, mx = qx > qy ? qx : qy;
        return BC_SQRT(ox * ox + oy * oy) + (mx < 0 ? mx : 0) - k;
    }
    case 2: {                                                    /* hexágono */
        const float kx = -0.866025f, ky = 0.5f, kz = 0.577350f;
        float r = R * 0.92f, px = BC_ABS(v), py = BC_ABS(u);
        float d = kx * px + ky * py;
        if (d < 0) { px -= 2 * d * kx; py -= 2 * d * ky; }
        float c = px < -kz * r ? -kz * r : px > kz * r ? kz * r : px;
        px -= c; py -= r;
        float l = BC_SQRT(px * px + py * py);
        return py < 0 ? -l : l;
    }
    case 3: return (BC_ABS(u) + BC_ABS(v) - R * 1.2f) * 0.70710678f;   /* rombo */
    case 4: {                                                    /* estrella de 5 puntas (redondeada) */
        const float k1x = 0.809017f, k1y = -0.587785f, k2x = -0.809017f, k2y = -0.587785f;
        float r = 1.0f, rf = 0.58f, px = BC_ABS(u), py = -v + 0.08f, d;
        d = k1x * px + k1y * py; if (d > 0) { px -= 2 * d * k1x; py -= 2 * d * k1y; }
        d = k2x * px + k2y * py; if (d > 0) { px -= 2 * d * k2x; py -= 2 * d * k2y; }
        px = BC_ABS(px); py -= r;
        float bax = rf * -k1y, bay = rf * k1x - 1;
        float h = (px * bax + py * bay) / (bax * bax + bay * bay);
        h = h < 0 ? 0 : h > r ? r : h;
        float ex = px - bax * h, ey = py - bay * h, l = BC_SQRT(ex * ex + ey * ey);
        return (py * bax - px * bay) < 0 ? -l : l;
    }
    case 5: {                                                    /* octágono */
        const float kx = -0.9238795f, ky = 0.3826834f, kz = 0.4142135f;
        float r = R * 0.95f, px = BC_ABS(u), py = BC_ABS(v), d;
        d = kx * px + ky * py; if (d < 0) { px -= 2 * d * kx; py -= 2 * d * ky; }
        d = -kx * px + ky * py; if (d < 0) { px += 2 * d * kx; py -= 2 * d * ky; }
        float c = px < -kz * r ? -kz * r : px > kz * r ? kz * r : px;
        px -= c; py -= r;
        float l = BC_SQRT(px * px + py * py);
        return py < 0 ? -l : l;
    }
    case 6: {                                                    /* corazón */
        const float s = 0.64f;
        float px = BC_ABS(u) * s, py = (-v + 0.86f) * s;
        float l;
        if (py + px > 1) { float ax = px - 0.25f, ay = py - 0.75f; l = BC_SQRT(ax * ax + ay * ay) - 0.3535534f; }
        else {
            float ax = px, ay = py - 1, a2 = ax * ax + ay * ay;
            float m = 0.5f * (px + py > 0 ? px + py : 0), bx = px - m, by = py - m, b2 = bx * bx + by * by;
            l = BC_SQRT(a2 < b2 ? a2 : b2) * (px - py < 0 ? -1 : 1);
        }
        return l / s;
    }
    case 7: {                                                    /* escudo: arriba recto, abajo en punta redonda */
        float px = BC_ABS(u), cx = px + 0.70f, cy = v + 0.40f;
        float circ = BC_SQRT(cx * cx + cy * cy) - 1.46f;
        float top = -0.80f - v;
        return circ > top ? circ : top;
    }
    case 8: {                                                    /* engranaje: un círculo con 10 dientes */
        float r = BC_SQRT(u * u + v * v), ang = BC_ATAN2(v, u);
        float diente = 0.5f + 0.5f * BC_COS(10 * ang);
        diente = diente > 0.5f ? 1 : diente * 2;
        return (r - (0.72f + 0.13f * diente)) * 0.85f;
    }
    default: return BC_SQRT(u * u + v * v) - R;                  /* círculo */
    }
}

static float bc_forma_d(float u, float v) { return bc_forma_df(g_bc_forma, u, v); }

/* «encima de» con alfa premultiplicado: acc = {r, g, b, a} */
static void bc_sobre(float *acc, float r, float g, float b, float a)
{
    a = bc_lim(a);
    acc[0] = r * a + acc[0] * (1 - a); acc[1] = g * a + acc[1] * (1 - a); acc[2] = b * a + acc[2] * (1 - a);
    acc[3] = a + acc[3] * (1 - a);
}
static void bc_sumar(float *acc, float r, float g, float b, float a)     /* luz: se suma (para brillos y chispas) */
{
    a = bc_lim(a);
    acc[0] += r * a; acc[1] += g * a; acc[2] += b * a; acc[3] += a;
    for (int i = 0; i < 4; i++) if (acc[i] > 1) acc[i] = 1;
}
static DWORD bc_argb(const float *acc)
{
    if (acc[3] <= 0.002f) return 0;
    float a = bc_lim(acc[3]);
    DWORD r = (DWORD)(bc_lim(acc[0] / a) * 255 + 0.5f), g = (DWORD)(bc_lim(acc[1] / a) * 255 + 0.5f),
          b = (DWORD)(bc_lim(acc[2] / a) * 255 + 0.5f);
    return ((DWORD)(a * 255 + 0.5f) << 24) | (r << 16) | (g << 8) | b;
}
static void bc_rgb(COLORREF c, float *o) { o[0] = GetRValue(c) / 255.f; o[1] = GetGValue(c) / 255.f; o[2] = GetBValue(c) / 255.f; }

/* el cuerpo de la figura (sin el símbolo): u, v ∈ [-1, 1], d = la distancia al borde (< 0 adentro), px = un píxel en
 * esas unidades, cub = cuánto cubre la figura. ★ 28-nov: lo usa también el creador de piedras */
static void bc_cuerpo(float *acc, int estilo, float u, float v, float d, float px, float cub, const float *c1, const float *c2)
{
    float col[3];
    if (estilo == 1) {                              /* NEÓN: el borde brilla por afuera */
        float gl = BC_EXP(-BC_ABS(d) / (px * 3.2f)) * 0.85f;
        if (d > 0) bc_sobre(acc, c1[0], c1[1], c1[2], gl);
        for (int k = 0; k < 3; k++) col[k] = c1[k] * 0.10f + c2[k] * 0.06f + 0.03f;
        float borde = BC_EXP(-BC_ABS(d) / (px * 1.4f));
        for (int k = 0; k < 3; k++) col[k] = col[k] * (1 - borde) + (c1[k] * 0.7f + 0.3f) * borde;
    } else {                                             /* DEGRADADO / CRISTAL: de arriba (1) abajo (2) */
        float t = bc_lim((v + 1) / 2 * 0.9f + (u + 1) * 0.05f);
        for (int k = 0; k < 3; k++) col[k] = c1[k] * (1 - t) + c2[k] * t;
        float sombra = 0.86f + 0.14f * (1 - bc_lim(u * u + v * v));
        float borde = bc_lim(1 + d / (px * 3.5f));      /* el canto, un poco más oscuro */
        for (int k = 0; k < 3; k++) col[k] *= sombra * (1 - 0.38f * borde);
        if (estilo == 3) {                          /* METAL: bandas claras y oscuras */
            float banda = 0.5f + 0.5f * BC_COS(v * 6.0f + u * 1.8f);
            for (int k = 0; k < 3; k++) {
                float base = c1[k] * 0.7f + c2[k] * 0.3f;
                col[k] = base * 0.45f * (1 - banda) + (base * 0.45f + 0.55f) * banda;
            }
            float filo = BC_EXP(-BC_ABS(d) / (px * 1.2f)) * 0.6f;
            for (int k = 0; k < 3; k++) col[k] = col[k] * (1 - filo) + filo;
        } else if (estilo == 4) {                   /* ANILLO DOBLE: borde del color 1, centro del 2 */
            float lim = -0.20f, sep = BC_EXP(-BC_ABS(d - lim) / (px * 0.8f));
            float rr = 1 - bc_lim(u * u + v * v);
            for (int k = 0; k < 3; k++) {
                col[k] = d > lim ? c1[k] * (0.75f + 0.25f * (1 - (v + 1) / 2)) : c2[k] * (0.55f + 0.45f * rr);
                col[k] *= 1 - 0.7f * sep;
            }
        }
        if (estilo == 2) {                          /* CRISTAL: el reflejo de arriba */
            float gu = u / 0.66f, gv = (v + 0.40f) / 0.34f, q = gu * gu + gv * gv;
            if (q < 1) { float g = (1 - q) * 0.55f; for (int k = 0; k < 3; k++) col[k] = col[k] * (1 - g) + g; }
            float aro = BC_EXP(-BC_ABS(d + px * 2.2f) / (px * 0.9f)) * 0.5f;   /* un filo claro adentro */
            for (int k = 0; k < 3; k++) col[k] = col[k] * (1 - aro) + aro;
        }
    }
    bc_sobre(acc, col[0], col[1], col[2], cub);
}

/* EL BOTÓN: el lleno, y de él el sin carga (apagado) y el lleno_2 (más claro: el parpadeo) */
static void bc_boton(void)
{
    static BYTE m[BC_L * BC_L];
    static float brillo[BC_L * BC_L];
    bc_glifo(g_bc_simb, BC_L, 0.54f, m);
    for (int i = 0; i < BC_L * BC_L; i++) brillo[i] = m[i] / 255.f;
    bc_desenfocar(brillo, BC_L, 3);
    bc_desenfocar(brillo, BC_L, 2);
    float c1[3], c2[3];
    bc_rgb(g_bc_c1, c1); bc_rgb(g_bc_c2, c2);
    const float px = 2.0f / BC_L;
    for (int y = 0; y < BC_L; y++)
        for (int x = 0; x < BC_L; x++) {
            int pix = g_bc_estilo == 5, xx = pix ? (x / 7) * 7 + 3 : x, yy = pix ? (y / 7) * 7 + 3 : y;
            if (xx >= BC_L) xx = BC_L - 1;
            if (yy >= BC_L) yy = BC_L - 1;
            float u = (xx + 0.5f) / BC_L * 2 - 1, v = (yy + 0.5f) / BC_L * 2 - 1;
            float d = bc_forma_d(u, v), cub = pix ? (d < 0 ? 1.f : 0.f) : bc_lim(0.5f - d / px);
            float acc[4] = { 0, 0, 0, 0 };
            int i = yy * BC_L + xx;
            bc_cuerpo(acc, g_bc_estilo, u, v, d, px, cub, c1, c2);
            /* el símbolo */
            float sa = m[i] / 255.f;
            if (pix) sa = sa > 0.45f ? 1.f : 0.f;
            if (g_bc_estilo == 1) {
                bc_sumar(acc, c2[0], c2[1], c2[2], brillo[i] * 1.25f * cub);
                bc_sobre(acc, c2[0] * 0.45f + 0.55f, c2[1] * 0.45f + 0.55f, c2[2] * 0.45f + 0.55f, sa);
            } else {
                int sx = xx - 1, sy = yy - 2;                    /* la sombra, abajo a la derecha */
                float so = sx >= 0 && sy >= 0 ? m[sy * BC_L + sx] / 255.f * 0.45f * cub : 0;
                bc_sobre(acc, 0, 0, 0, so);
                bc_sobre(acc, 1, 1, 1, sa * 0.97f);
            }
            g_bc_px[1][y * BC_L + x] = bc_argb(acc);
        }
    for (int i = 0; i < BC_L * BC_L; i++) {
        DWORD c = g_bc_px[1][i], a = c >> 24;
        float r = ((c >> 16) & 0xFF) / 255.f, g = ((c >> 8) & 0xFF) / 255.f, b = (c & 0xFF) / 255.f;
        float l = 0.30f * r + 0.59f * g + 0.11f * b;
        float r0 = (l + (r - l) * 0.22f) * 0.60f, g0 = (l + (g - l) * 0.22f) * 0.60f, b0 = (l + (b - l) * 0.22f) * 0.60f;
        g_bc_px[0][i] = (a << 24) | ((DWORD)(r0 * 255) << 16) | ((DWORD)(g0 * 255) << 8) | (DWORD)(b0 * 255);
        float r2 = r + (1 - r) * 0.40f, g2 = g + (1 - g) * 0.40f, b2 = b + (1 - b) * 0.40f;
        g_bc_px[2][i] = (a << 24) | ((DWORD)(r2 * 255) << 16) | ((DWORD)(g2 * 255) << 8) | (DWORD)(b2 * 255);
    }
}

static float bc_azar(int k, int s) { DWORD h = (DWORD)k * 374761393u + (DWORD)s * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h & 0xFFFF) / 65535.f; }

/* EL AURA: BC_NC cuadros que se repiten sin salto. El botón ocupa el medio (con «Aura 190 %», un radio de ~0,53) */
static void bc_aura(void)
{
    if (!g_bc_aura) { if (g_bc_aura_px) HeapFree(GetProcessHeap(), 0, g_bc_aura_px); g_bc_aura_px = NULL; return; }
    if (!g_bc_aura_px) g_bc_aura_px = (DWORD *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)BC_NC * BC_A * BC_A * 4);
    float *acc = (float *)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)BC_A * BC_A * 4 * sizeof(float));
    if (!g_bc_aura_px || !acc) { if (acc) HeapFree(GetProcessHeap(), 0, acc); return; }
    float c1[3], c2[3];
    bc_rgb(g_bc_c1, c1); bc_rgb(g_bc_c2, c2);
    const float H = BC_A / 2.0f;
    /* para la órbita: el símbolo chico (si no hay, una estrella) y su brillo */
    enum { MS = 34 };
    static BYTE mo[MS * MS];
    static float mg[MS * MS];
    if (g_bc_aura == 4) {
        bc_glifo(BC_SIMB_G[g_bc_simb] ? g_bc_simb : 1, MS, 0.80f, mo);
        for (int i = 0; i < MS * MS; i++) mg[i] = mo[i] / 255.f;
        bc_desenfocar(mg, MS, 3);
    }
    for (int f = 0; f < BC_NC; f++) {
        float ph = (float)f / BC_NC;
        ZeroMemory(acc, (SIZE_T)BC_A * BC_A * 4 * sizeof(float));
        if ((g_bc_aura >= 5 && g_bc_aura <= 7) || g_bc_aura == 9) {
            for (int y = 0; y < BC_A; y++)
                for (int x = 0; x < BC_A; x++) {
                    float dx = (x + 0.5f - H) / H, dy = (y + 0.5f - H) / H, r = BC_SQRT(dx * dx + dy * dy);
                    float ang = BC_ATAN2(dy, dx), w = 2 * BC_PI * ph;
                    float *a = acc + (y * BC_A + x) * 4;
                    if (r < 0.45f) continue;
                    if (g_bc_aura == 5) {                        /* RAYOS: 12 haces que giran */
                        float h = 0.5f + 0.5f * BC_COS(12 * ang - w);
                        h = h * h; h = h * h; h = h * h;
                        float caida = r < 0.52f ? (r - 0.45f) / 0.07f : BC_EXP(-(r - 0.52f) / 0.22f);
                        float t = bc_lim((r - 0.5f) / 0.45f);
                        bc_sumar(a, c1[0] * (1 - t) + c2[0] * t, c1[1] * (1 - t) + c2[1] * t, c1[2] * (1 - t) + c2[2] * t, h * caida);
                    } else if (g_bc_aura == 6) {                 /* ESPIRAL: 3 brazos que giran */
                        float val = 0.5f + 0.5f * BC_COS(3 * ang + 9 * r - w);
                        val = val * val * val;
                        float banda = BC_EXP(-((r - 0.74f) / 0.17f) * ((r - 0.74f) / 0.17f));
                        float t = 0.5f + 0.5f * BC_COS(ang + w);
                        bc_sumar(a, c1[0] * (1 - t) + c2[0] * t, c1[1] * (1 - t) + c2[1] * t, c1[2] * (1 - t) + c2[2] * t, val * banda * 1.2f);
                    } else if (g_bc_aura == 7) {                 /* ARCOÍRIS: todos los colores, girando */
                        float hh = (ang / (2 * BC_PI) + ph) * 6; hh -= 6 * (float)(int)(hh / 6); if (hh < 0) hh += 6;
                        int sec = (int)hh; float f = hh - sec, q = 1 - f, cr = 0, cg = 0, cb = 0;
                        switch (sec) { case 0: cr = 1; cg = f; break; case 1: cr = q; cg = 1; break; case 2: cg = 1; cb = f; break;
                                       case 3: cg = q; cb = 1; break; case 4: cr = f; cb = 1; break; default: cr = 1; cb = q; }
                        float ring = BC_EXP(-((r - 0.70f) / 0.09f) * ((r - 0.70f) / 0.09f));
                        bc_sumar(a, cr, cg, cb, ring * 0.95f);
                        bc_sumar(a, 1, 1, 1, BC_EXP(-((r - 0.70f) / 0.02f) * ((r - 0.70f) / 0.02f)) * 0.4f);
                    } else {                                     /* FUEGO: llamas que suben alrededor del botón */
                        float alto = 0.66f + 0.13f * (0.5f + 0.5f * BC_SIN(5 * ang + w)) * (0.5f + 0.5f * BC_SIN(9 * ang - 2 * w + 1.3f))
                                     + 0.07f * BC_SIN(13 * ang + 3 * w) + 0.05f * BC_SIN(7 * ang - w + 2.1f);
                        if (r > alto + 0.04f) continue;
                        float t = bc_lim((r - 0.47f) / (alto - 0.47f));
                        float al = bc_lim((alto + 0.04f - r) / 0.08f) * bc_lim((r - 0.45f) / 0.05f);
                        float nr = (1 - t) * (0.6f + 0.4f * c2[0]) + t * c1[0], ng = (1 - t) * (0.6f + 0.4f * c2[1]) + t * c1[1],
                              nb = (1 - t) * (0.6f + 0.4f * c2[2]) + t * c1[2];
                        bc_sobre(a, nr, ng, nb, al * (1 - t * 0.35f));
                    }
                }
        } else if (g_bc_aura == 8) {                             /* BURBUJAS: salen del botón y se van */
            for (int k = 0; k < 16; k++) {
                float q = ph + bc_azar(k, 5); q -= (int)q;
                float ang = 2 * BC_PI * (k / 16.0f + bc_azar(k, 6) * 0.04f);
                float rad = (0.56f + 0.36f * q) * H, tam = 3.5f + 4.0f * bc_azar(k, 7);
                float al = BC_SIN(BC_PI * q);
                float cx = H + BC_COS(ang) * rad, cy = H + BC_SIN(ang) * rad - q * 0.10f * H;
                const float *c = k & 1 ? c2 : c1;
                int x0 = (int)(cx - tam - 2), x1 = (int)(cx + tam + 2), y0 = (int)(cy - tam - 2), y1 = (int)(cy + tam + 2);
                for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < BC_A; y++)
                    for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < BC_A; x++) {
                        float ex = x + 0.5f - cx, ey = y + 0.5f - cy, e = BC_SQRT(ex * ex + ey * ey);
                        float *a = acc + (y * BC_A + x) * 4;
                        float aro = bc_lim(1 - BC_ABS(e - tam) / 1.2f), dentro = e < tam ? 0.18f : 0;
                        bc_sobre(a, c[0], c[1], c[2], (aro * 0.9f + dentro) * al);
                        float hx = ex + tam * 0.35f, hy = ey + tam * 0.35f;      /* el brillito */
                        bc_sumar(a, 1, 1, 1, bc_lim(1 - BC_SQRT(hx * hx + hy * hy) / (tam * 0.3f)) * al * 0.9f);
                    }
            }
        } else if (g_bc_aura == 1 || g_bc_aura == 3) {
            for (int y = 0; y < BC_A; y++)
                for (int x = 0; x < BC_A; x++) {
                    float dx = (x + 0.5f - H) / H, dy = (y + 0.5f - H) / H, r = BC_SQRT(dx * dx + dy * dy);
                    float *a = acc + (y * BC_A + x) * 4;
                    if (g_bc_aura == 1) {                        /* ANILLO: dos colores que giran, con tres olas */
                        float ang = BC_ATAN2(dy, dx), ring = BC_EXP(-((r - 0.70f) / 0.085f) * ((r - 0.70f) / 0.085f));
                        float ola = 0.55f + 0.45f * BC_COS(3 * ang - 2 * BC_PI * ph);
                        float t = 0.5f + 0.5f * BC_COS(ang - 2 * BC_PI * ph);
                        bc_sumar(a, c1[0] * (1 - t) + c2[0] * t, c1[1] * (1 - t) + c2[1] * t, c1[2] * (1 - t) + c2[2] * t, ring * ola);
                        float filo = BC_EXP(-((r - 0.70f) / 0.018f) * ((r - 0.70f) / 0.018f)) * ola * 0.8f;
                        bc_sumar(a, 1, 1, 1, filo * 0.6f);
                    } else {                                     /* PULSO: dos ondas que salen del botón */
                        for (int j = 0; j < 2; j++) {
                            float q = ph + j * 0.5f; q -= (int)q;
                            float rad = 0.54f + 0.42f * q, al = (1 - q) * (1 - q) * 1.1f;
                            float w = (r - rad) / 0.05f;
                            const float *c = j ? c2 : c1;
                            bc_sumar(a, c[0], c[1], c[2], BC_EXP(-w * w) * al);
                        }
                    }
                }
        } else if (g_bc_aura == 2) {                             /* CHISPAS: salen y se apagan */
            for (int k = 0; k < 22; k++) {
                float q = ph + bc_azar(k, 1); q -= (int)q;
                float ang = 2 * BC_PI * (k / 22.0f + bc_azar(k, 2) * 0.05f) + (bc_azar(k, 3) - 0.5f) * 0.9f * q;
                float rad = (0.55f + 0.42f * q) * H, tam = (2.0f + 2.6f * bc_azar(k, 4)) * (1 - 0.45f * q);
                float al = BC_SIN(BC_PI * q);
                float cx = H + BC_COS(ang) * rad, cy = H + BC_SIN(ang) * rad;
                const float *c = k & 1 ? c2 : c1;
                int x0 = (int)(cx - tam * 3), x1 = (int)(cx + tam * 3) + 1, y0 = (int)(cy - tam * 3), y1 = (int)(cy + tam * 3) + 1;
                for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < BC_A; y++)
                    for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < BC_A; x++) {
                        float ex = (x + 0.5f - cx) / tam, ey = (y + 0.5f - cy) / tam, e = ex * ex + ey * ey;
                        float *a = acc + (y * BC_A + x) * 4;
                        bc_sumar(a, c[0], c[1], c[2], BC_EXP(-e * 0.5f) * al * 0.9f);
                        bc_sumar(a, 1, 1, 1, BC_EXP(-e * 2.5f) * al * 0.8f);
                    }
            }
        } else if (g_bc_aura == 4) {                             /* ÓRBITA: 6 símbolos; en un ciclo giran un tercio */
            for (int k = 0; k < 6; k++) {
                float ang = 2 * BC_PI * (k / 6.0f + ph / 3.0f), rad = 0.74f * H;
                float cx = H + BC_COS(ang) * rad, cy = H + BC_SIN(ang) * rad;
                const float *c = k & 1 ? c2 : c1;
                int ox = (int)(cx - MS / 2.0f), oy = (int)(cy - MS / 2.0f);
                for (int j = 0; j < MS; j++)
                    for (int i = 0; i < MS; i++) {
                        int x = ox + i, y = oy + j;
                        if (x < 0 || y < 0 || x >= BC_A || y >= BC_A) continue;
                        float *a = acc + (y * BC_A + x) * 4;
                        bc_sumar(a, c[0], c[1], c[2], mg[j * MS + i] * 1.3f);
                        float s = mo[j * MS + i] / 255.f;
                        bc_sobre(a, c[0] * 0.5f + 0.5f, c[1] * 0.5f + 0.5f, c[2] * 0.5f + 0.5f, s);
                    }
            }
        }
        DWORD *o = g_bc_aura_px + (SIZE_T)f * BC_A * BC_A;
        for (int i = 0; i < BC_A * BC_A; i++) o[i] = bc_argb(acc + i * 4);
    }
    HeapFree(GetProcessHeap(), 0, acc);
}

static void bc_generar(void)
{
    bc_boton();
    bc_aura();
    lstrcpynW(g_bc_hecho_txt, g_bc_texto, 8);
    g_bc_listo = 1;
    if (g_bc_vista) InvalidateRect(g_bc_vista, NULL, FALSE);
}

/* TGA de 32 bits con RLE, de arriba abajo; `tira` = marcado «N2TIRA» (el aura en cuadros) */
static int bc_tga(const wchar_t *ruta, const DWORD *px, int w, int h, int tira)
{
    SIZE_T total = (SIZE_T)w * h;
    BYTE *b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, total * 5 + 64);
    if (!b) return 0;
    SIZE_T n = 0;
    ZeroMemory(b, 18);
    b[0] = tira ? 6 : 0; b[2] = 10;
    b[12] = (BYTE)(w & 255); b[13] = (BYTE)(w >> 8); b[14] = (BYTE)(h & 255); b[15] = (BYTE)(h >> 8);
    b[16] = 32; b[17] = 0x28;
    n = 18;
    if (tira) { CopyMemory(b + n, "N2TIRA", 6); n += 6; }
#define BC_PX(c) do { DWORD c_ = (c) >> 24 ? (c) : 0; b[n++] = (BYTE)c_; b[n++] = (BYTE)(c_ >> 8); b[n++] = (BYTE)(c_ >> 16); b[n++] = (BYTE)(c_ >> 24); } while (0)
#define BC_IG(a, b_) (((a) >> 24 ? (a) : 0) == ((b_) >> 24 ? (b_) : 0))
    SIZE_T i = 0;
    while (i < total) {
        SIZE_T run = 1;
        while (i + run < total && run < 128 && BC_IG(px[i + run], px[i])) run++;
        if (run >= 2) { b[n++] = (BYTE)(0x80 | (run - 1)); BC_PX(px[i]); i += run; continue; }
        SIZE_T cnt = 1;
        while (i + cnt < total && cnt < 128 && !(i + cnt + 1 < total && BC_IG(px[i + cnt], px[i + cnt + 1]))) cnt++;
        b[n++] = (BYTE)(cnt - 1);
        for (SIZE_T k = 0; k < cnt; k++) BC_PX(px[i + k]);
        i += cnt;
    }
#undef BC_PX
#undef BC_IG
    HANDLE f = CreateFileW(ruta, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD esc = 0;
    int ok = f != INVALID_HANDLE_VALUE && WriteFile(f, b, (DWORD)n, &esc, NULL) && esc == n;
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    HeapFree(GetProcessHeap(), 0, b);
    return ok;
}

static void bc_aviso(const wchar_t *t)
{
    lstrcpynW(g_bc_estado, t, 220);
    if (g_n2_pag[N2P_BC]) InvalidateRect(g_n2_pag[N2P_BC], NULL, FALSE);
}

/* «Crear y poner»: guarda mio_N en los ejemplos y lo pone */
static void bc_crear(void)
{
    bc_generar();
    wchar_t d[MAX_PATH * 2], a[MAX_PATH * 2], nom[32];
    bo_carpeta(d); CreateDirectoryW(d, NULL);
    lstrcatW(d, L"ejemplos\\"); CreateDirectoryW(d, NULL);
    bo_ej_carpeta(0, d); CreateDirectoryW(d, NULL);
    bo_ej_carpeta(2, d); CreateDirectoryW(d, NULL);
    int num = 1;
    for (; num < 1000; num++) {
        bo_ej_carpeta(0, a);
        wsprintfW(nom, L"mio_%d", num);
        lstrcatW(a, nom); lstrcatW(a, L"_sin_carga.tga");
        if (GetFileAttributesW(a) == INVALID_FILE_ATTRIBUTES) break;
    }
    static const wchar_t *SUF[3] = { L"_sin_carga.tga", L"_lleno.tga", L"_lleno_2.tga" };
    wchar_t rutas[3][MAX_PATH * 2];
    for (int q = 0; q < 3; q++) {
        bo_ej_carpeta(0, rutas[q]); lstrcatW(rutas[q], nom); lstrcatW(rutas[q], SUF[q]);
        if (!bc_tga(rutas[q], g_bc_px[q], BC_L, BC_L, 0)) { bc_aviso(TR(L"No se pudo escribir en la carpeta de los ejemplos.")); return; }
    }
    int con_aura = g_bc_aura && g_bc_aura_px;
    if (con_aura) {
        bo_ej_carpeta(2, a); lstrcatW(a, nom); lstrcatW(a, L".tga");
        con_aura = bc_tga(a, g_bc_aura_px, BC_A, BC_A * BC_NC, 1);
    }
    int ok = bo_instalar(0, rutas[0], 1) + bo_instalar(1, rutas[1], 1);
    if (con_aura) ok += bo_instalar(4, a, 1);
    lstrcpynW(g_bo_ej_puesto[0], nom, 64);
    if (con_aura) { lstrcpynW(g_bo_ej_puesto[2], nom, 60); lstrcatW(g_bo_ej_puesto[2], L".tga"); }
    for (int i = 0; i < g_n2n; i++)
        if (g_n2c[i].tipo == C_COMBO && g_n2c[i].h && (g_n2c[i].ref == L_BO_BOTON || (con_aura && g_n2c[i].ref == L_BO_AURA)))
            bo_ej_llenar(g_n2c[i].h, g_n2c[i].ref - L_BO_BOTON);
    ht_pedir_guardar();
    wchar_t t[220], vis[32];
    lstrcpyW(vis, nom); for (wchar_t *c = vis; *c; c++) if (*c == L'_') *c = L' ';
    wsprintfW(t, TR(ok ? (con_aura ? L"Listo: «%s» puesto (botón y aura). Queda en las listas de ejemplos."
                                    : L"Listo: «%s» puesto (el botón). Queda en la lista de ejemplos.")
                       : L"No se pudo poner «%s»."), vis);
    bc_aviso(t);
    bo_aviso(t);
}

/* la vista: sin carga, lleno (parpadea) y el aura con el botón en el medio, animados */
static void bc_pintar_en(DWORD *dst, int dw, int dh, int x0, int y0, int w, int h, const DWORD *src, int sw, int sh)
{
    for (int y = 0; y < h; y++) {
        int yy = y0 + y;
        if (yy < 0 || yy >= dh) continue;
        for (int x = 0; x < w; x++) {
            int xx = x0 + x;
            if (xx < 0 || xx >= dw) continue;
            DWORD c = pdr_muestra(src, sw, sh, (x + 0.5f) / w, (y + 0.5f) / h), a = c >> 24;
            if (!a) continue;
            DWORD o = dst[yy * dw + xx];
            DWORD r = (((c >> 16) & 0xFF) * a + ((o >> 16) & 0xFF) * (255 - a)) / 255;
            DWORD g = (((c >> 8) & 0xFF) * a + ((o >> 8) & 0xFF) * (255 - a)) / 255;
            DWORD b = ((c & 0xFF) * a + (o & 0xFF) * (255 - a)) / 255;
            dst[yy * dw + xx] = (r << 16) | (g << 8) | b;
        }
    }
}
static void bc_caja(DWORD *dst, int dw, int dh, int x0, int y0, int w, int h, COLORREF c)
{
    DWORD v = ((DWORD)GetRValue(c) << 16) | ((DWORD)GetGValue(c) << 8) | GetBValue(c);
    for (int y = y0; y < y0 + h && y < dh; y++) for (int x = x0; x < x0 + w && x < dw; x++) if (x >= 0 && y >= 0) dst[y * dw + x] = v;
}

static LRESULT CALLBACK bc_vista_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_ERASEBKGND) return 1;
    if (m == WM_TIMER) {
        if (!IsWindowVisible(h)) return 0;
        if (g_bc_edit) {
            wchar_t t[8];
            GetWindowTextW(g_bc_edit, t, 4);
            if (lstrcmpW(t, g_bc_texto)) { lstrcpynW(g_bc_texto, t, 8); if (BC_SIMB_G[g_bc_simb] == 1) bc_generar(); ht_pedir_guardar(); }
        }
        if (!g_bc_listo) bc_generar();
        InvalidateRect(h, NULL, FALSE);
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
        DWORD t = GetTickCount();
        bc_caja(px, W, Hh, 0, 0, W, Hh, RGB(14, 16, 30));
        bc_caja(px, W, Hh, 2, 22, 81, 81, RGB(28, 31, 50));
        bc_caja(px, W, Hh, 86, 22, 81, 81, RGB(28, 31, 50));
        int ax = 176, ay = 22, al = 150;
        bc_caja(px, W, Hh, ax, ay, al, al, RGB(28, 31, 50));
        bc_caja(px, W, Hh, 2, 126, 81, 18, g_bc_c1);
        bc_caja(px, W, Hh, 86, 126, 81, 18, g_bc_c2);
        if (g_bc_listo) {
            bc_pintar_en(px, W, Hh, 2, 22, 81, 81, g_bc_px[0], BC_L, BC_L);
            int parp = (t / 400) & 1;
            bc_pintar_en(px, W, Hh, 86, 22, 81, 81, g_bc_px[parp ? 2 : 1], BC_L, BC_L);
            if (g_bc_aura && g_bc_aura_px) {
                DWORD tt = (DWORD)((unsigned long long)t * (unsigned)g_bo_anim_pct / 100u);
                int f = (int)((tt / BC_MS) % BC_NC);
                bc_pintar_en(px, W, Hh, ax, ay, al, al, g_bc_aura_px + (SIZE_T)f * BC_A * BC_A, BC_A, BC_A);
            }
            int lb = al * 100 / 190;
            bc_pintar_en(px, W, Hh, ax + (al - lb) / 2, ay + (al - lb) / 2, lb, lb, g_bc_px[parp ? 2 : 1], BC_L, BC_L);
        }
        SetBkMode(dc, TRANSPARENT);
        HGDIOBJ of = SelectObject(dc, g_n2_f);
        SetTextColor(dc, RGB(200, 206, 220));
        RECT r1 = { 2, 3, 83, 21 }, r2 = { 86, 3, 167, 21 }, r3 = { ax, 3, ax + al, 21 }, r4 = { 2, 106, 167, 124 };
        DrawTextW(dc, TR(L"Sin carga"), -1, &r1, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DrawTextW(dc, TR(L"Lleno"), -1, &r2, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        DrawTextW(dc, TR(L"Lleno, con el aura"), -1, &r3, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SetTextColor(dc, RGB(150, 158, 180));
        DrawTextW(dc, TR(L"Color 1 · Color 2"), -1, &r4, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SelectObject(dc, of);
        BitBlt(d0, 0, 0, W, Hh, dc, 0, 0, SRCCOPY);
        SelectObject(dc, ob);
    }
    if (bm) DeleteObject(bm);
    if (dc) DeleteDC(dc);
    EndPaint(h, &ps);
    return 0;
}

static int bc_num(const char *s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return v; }

/* el ini: #c1,#c2,forma,símbolo,estilo,aura,texto (UTF-8) */
static void bc_leer_ini(void)
{
    char s[128];
    GetPrivateProfileStringA("herramienta", "booster_crear", "", s, sizeof(s), g_ht_ini);
    if (!s[0]) return;
    char *campo[7] = { 0 };
    int n = 0;
    campo[n++] = s;
    for (char *p = s; *p && n < 7; p++) if (*p == ',') { *p = 0; campo[n++] = p + 1; }
    if (n < 6) return;
    g_bc_c1 = n2_hex(campo[0], g_bc_c1);
    g_bc_c2 = n2_hex(campo[1], g_bc_c2);
    int v;
    v = bc_num(campo[2]); if (v >= 0 && v < BC_NFORMAS) g_bc_forma = v;
    v = bc_num(campo[3]); if (v >= 0 && v < BC_NSIMB) g_bc_simb = v;
    v = bc_num(campo[4]); if (v >= 0 && v < BC_NESTILOS) g_bc_estilo = v;
    v = bc_num(campo[5]); if (v >= 0 && v < BC_NAURAS) g_bc_aura = v;
    if (n >= 7 && !MultiByteToWideChar(CP_UTF8, 0, campo[6], -1, g_bc_texto, 4)) g_bc_texto[0] = 0;
}
static void bc_guardar(HT_BUF *x, const char *eol)
{
    char u[128], tx[16];
    if (!WideCharToMultiByte(CP_UTF8, 0, g_bc_texto, -1, tx, sizeof(tx), NULL, NULL)) tx[0] = 0;
    for (char *p = tx; *p; p++) if (*p == ',') *p = ' ';
    wsprintfA(u, "#%02X%02X%02X,#%02X%02X%02X,%d,%d,%d,%d,%s", GetRValue(g_bc_c1), GetGValue(g_bc_c1), GetBValue(g_bc_c1),
              GetRValue(g_bc_c2), GetGValue(g_bc_c2), GetBValue(g_bc_c2), g_bc_forma, g_bc_simb, g_bc_estilo, g_bc_aura, tx);
    ht_buf_poner(x, "booster_crear", u, eol);
}

static void bc_ver(int si)
{
    if (g_n2_pag[N2P_BO]) ShowWindow(g_n2_pag[N2P_BO], si ? SW_HIDE : SW_SHOW);
    if (g_n2_pag[N2P_BC]) ShowWindow(g_n2_pag[N2P_BC], si ? SW_SHOW : SW_HIDE);
    if (si && !g_bc_listo) bc_generar();
}

static void bc_combos(void)
{
    for (int i = 0; i < g_n2n; i++) {
        if (g_n2c[i].tipo != C_COMBO || !g_n2c[i].h) continue;
        int r = g_n2c[i].ref, sel = r == L_BC_FORMA ? g_bc_forma : r == L_BC_SIMB ? g_bc_simb : r == L_BC_ESTILO ? g_bc_estilo
                                    : r == L_BC_AURA ? g_bc_aura : -1;
        if (sel >= 0) SendMessageW(g_n2c[i].h, CB_SETCURSEL, (WPARAM)sel, 0);
    }
    if (g_bc_edit) SetWindowTextW(g_bc_edit, g_bc_texto);
}

static void bc_lista(int ref, int k)
{
    if (k < 0) return;
    if (ref == L_BC_FORMA) g_bc_forma = k;
    else if (ref == L_BC_SIMB) g_bc_simb = k;
    else if (ref == L_BC_ESTILO) g_bc_estilo = k;
    else if (ref == L_BC_AURA) g_bc_aura = k;
    ht_pedir_guardar();
    bc_generar();
}

/* ★ 29-nov · EL BOOSTER DE EQUIPO: «Crear para el equipo» guarda el sin carga y el lleno de lo que está armado en
 *   n2hock_booster/equipo/ (TGA) y lo pone en «Propio»; la lista elige de fábrica / como el mío / propio */
static const wchar_t *const BC_EQ_MODOS[3] = { L"De fábrica", L"Como el mío", L"Propio" };
static void bc_equipo_combo(void)
{
    for (int i = 0; i < g_n2n; i++)
        if (g_n2c[i].tipo == C_COMBO && g_n2c[i].h && g_n2c[i].ref == L_BC_EQUIPO)
            SendMessageW(g_n2c[i].h, CB_SETCURSEL, (WPARAM)g_bo_eq_modo, 0);
}
static void bc_equipo_lista(int k)
{
    if (k < 0 || k > 2) return;
    bo_eq_poner_modo(k);
    ht_pedir_guardar();
    if (k == 2 && !g_bo_eq[0].n && !g_bo_eq[1].n)
        bc_aviso(TR(L"Todavía no hay un booster de equipo propio: arma uno y aprieta «Crear para el equipo»."));
    else bc_aviso(TR(k == 0 ? L"Booster de equipo: de fábrica." : k == 1 ? L"Booster de equipo: igual que el tuyo."
                            : L"Booster de equipo: el propio."));
}
static void bc_crear_equipo(void)
{
    bc_generar();
    wchar_t d[MAX_PATH * 2], a[MAX_PATH * 2];
    bo_carpeta(d); CreateDirectoryW(d, NULL);
    lstrcatW(d, L"equipo\\"); CreateDirectoryW(d, NULL);
    for (int q = 0; q < 2; q++) {
        bo_eq_ruta(q, 0, a); DeleteFileW(a);                     /* un .png viejo taparía al .tga nuevo */
        bo_eq_ruta(q, 1, a);
        if (!bc_tga(a, g_bc_px[q], BC_L, BC_L, 0)) { bc_aviso(TR(L"No se pudo escribir en la carpeta del booster.")); return; }
    }
    bo_eq_cargar();
    bo_eq_poner_modo(2);
    bc_equipo_combo();
    ht_pedir_guardar();
    bc_aviso(TR(L"Listo: el booster de equipo ahora es éste (sin carga y lleno). Se ve en la próxima carrera por equipos."));
}

static int bc_comando(int ref)
{
    switch (ref) {
    case B_BC_ABRIR: bc_ver(1); return 1;
    case B_BC_VOLVER: bc_ver(0); return 1;
    case B_BC_C1: if (n2_elegir_color(&g_bc_c1)) { ht_pedir_guardar(); bc_generar(); } return 1;
    case B_BC_C2: if (n2_elegir_color(&g_bc_c2)) { ht_pedir_guardar(); bc_generar(); } return 1;
    case B_BC_CAMBIAR: { COLORREF t = g_bc_c1; g_bc_c1 = g_bc_c2; g_bc_c2 = t; ht_pedir_guardar(); bc_generar(); return 1; }
    case B_BC_AZAR: {
        DWORD s = GetTickCount() * 2654435761u;
        float h1 = (s & 0xFFFF) / 65535.f, h2 = h1 + 0.25f + ((s >> 16) & 0xFF) / 255.f * 0.5f;
        COLORREF c[2];
        for (int i = 0; i < 2; i++) {                            /* dos tonos vivos, separados en el círculo de colores */
            float hh = (i ? h2 : h1) * 6; hh -= 6 * (int)(hh / 6);
            int sec = (int)hh; float f = hh - sec, q = 1 - f;
            float r = 0, g = 0, b = 0;
            switch (sec) { case 0: r = 1; g = f; break; case 1: r = q; g = 1; break; case 2: g = 1; b = f; break;
                           case 3: g = q; b = 1; break; case 4: r = f; b = 1; break; default: r = 1; b = q; }
            c[i] = RGB((int)(40 + r * 215), (int)(40 + g * 215), (int)(40 + b * 215));
        }
        g_bc_c1 = c[0]; g_bc_c2 = c[1];
        g_bc_forma = (s >> 8) % BC_NFORMAS;
        g_bc_simb = 1 + (s >> 11) % (BC_NSIMB - 2);
        g_bc_estilo = (s >> 15) % BC_NESTILOS;
        g_bc_aura = 1 + (s >> 19) % (BC_NAURAS - 1);
        bc_combos();
        ht_pedir_guardar();
        bc_generar();
        return 1;
    }
    case B_BC_CREAR: bc_crear(); return 1;
    case B_BC_EQUIPO: bc_crear_equipo(); return 1;
    }
    return 0;
}

/* lo arma bo_maquetar: la página N2P_BC (se abre con «Crear el mío…» y vuelve con «◄ Volver») */
static void bc_maquetar(void)
{
    static int registrada = 0;
    if (!registrada) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize = sizeof(wc); wc.hInstance = GetModuleHandleA(NULL); wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.lpfnWndProc = bc_vista_proc; wc.lpszClassName = L"N2HBoCrear";
        RegisterClassExW(&wc);
        registrada = 1;
        bc_leer_ini();
    }
    n2_lienzo(N2P_BC);
    const int Y0 = 8;
    n2_lbl(8, Y0, 230, 20, L"Crea tu propio booster", N2_C_ACENTO, N2_IZQ);
    n2_boton(250, Y0 - 2, 88, 24, L"◄ Volver", B_BC_VOLVER);
    g_bc_vista = CreateWindowExW(0, L"N2HBoCrear", L"", WS_CHILD | WS_VISIBLE, 3 + 8, 3 + Y0 + 26, 332, 176,
                                 g_n2_pag[N2P_BC], NULL, GetModuleHandleA(NULL), NULL);
    if (g_bc_vista) SetTimer(g_bc_vista, 1, 60, NULL);
    int y = Y0 + 210;
    n2_boton(14, y, 100, 26, L"Color 1...", B_BC_C1);
    n2_boton(118, y, 100, 26, L"Color 2...", B_BC_C2);
    n2_boton(222, y, 116, 26, L"Intercambiar", B_BC_CAMBIAR);
    y += 32;
    static const wchar_t *ET[4] = { L"Forma", L"Símbolo", L"Estilo", L"Aura" };
    static const int REF[4] = { L_BC_FORMA, L_BC_SIMB, L_BC_ESTILO, L_BC_AURA };
    for (int t = 0; t < 4; t++, y += 28) {
        n2_lbl(14, y + 2, 60, 22, ET[t], N2_TEXTO, N2_IZQ);
        HWND cb = n2_combo_lista(78, y, 260, 22, REF[t], 0);
        if (!cb) continue;
        const wchar_t *const *lista = t == 0 ? BC_FORMAS : t == 1 ? BC_SIMB_N : t == 2 ? BC_ESTILOS : BC_AURAS;
        int n = t == 0 ? BC_NFORMAS : t == 1 ? BC_NSIMB : t == 2 ? BC_NESTILOS : BC_NAURAS;
        for (int i = 0; i < n; i++) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)TR(lista[i]));
        if (t == 1) {                                            /* el texto, al lado del símbolo de la lista */
            y += 28;
            n2_lbl(14, y + 2, 60, 22, L"Texto", N2_TEXTO, N2_IZQ);
            g_bc_edit = n2_edit_v(78, y, 70, 24, g_bc_texto);
            if (g_bc_edit) SendMessageW(g_bc_edit, EM_LIMITTEXT, 3, 0);
            n2_lbl(156, y + 3, 182, 22, L"(hasta 3 letras: «Ñ», «R2»...)", N2_SUAVE, N2_IZQ);
        }
    }
    bc_combos();
    y += 6;
    n2_boton(14, y, 100, 30, L"Al azar", B_BC_AZAR);
    n2_boton(118, y, 220, 30, L"Crear y poner", B_BC_CREAR);
    y += 38;
    /* ★ 29-nov: el booster de equipo */
    n2_lbl(14, y + 2, 60, 22, L"Equipo", N2_TEXTO, N2_IZQ);
    {
        HWND ce = n2_combo_lista(78, y, 120, 22, L_BC_EQUIPO, 0);
        if (ce) for (int i = 0; i < 3; i++) SendMessageW(ce, CB_ADDSTRING, 0, (LPARAM)TR(BC_EQ_MODOS[i]));
        bc_equipo_combo();
    }
    n2_boton(204, y - 1, 134, 26, L"Crear para el equipo", B_BC_EQUIPO);
    y += 32;
    n2_lbl(14, y, 324, 60, NULL, N2_SUAVE, N2_PARR); g_n2l[g_n2nl - 1].dyn = g_bc_estado;
    if (!g_bc_estado[0])
        lstrcpyW(g_bc_estado, TR(L"Cambia los colores, la forma, el símbolo, el estilo y el aura: la vista se actualiza al momento. "
                                 L"«Crear y poner» lo guarda como «mio N» en las listas de ejemplos y lo pone en la carrera."));
    if (g_n2_pag[N2P_BC]) ShowWindow(g_n2_pag[N2P_BC], SW_HIDE);
}
