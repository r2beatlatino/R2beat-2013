/* letras_rapidas.c — LAS MISMAS LETRAS, PINTADAS RÁPIDO (28-dic-2026) · CRAYONES_MAZINO.md
 *
 * Eñeños: «quizá hay otra posible optimización, para los fps en carrera». Medido en la laptop vieja con 12 corredores con crayón: 165 ms de
 * cada segundo. En el banco (pruebas/letras_banco.c): el 45 % era volver a medir el ancho de un nombre que no cambia, el
 * 38 % esta cuenta y el resto subirla a la placa.
 *
 * En cada cuadro casi todo es FIJO: el dibujo de la letra no cambia, cambia un color (el tono, el resplandor) y un destello o un rayito. Así
 * que por cada píxel se guarda, UNA vez,      píxel = fijo + parte × color      y en cada cuadro sólo se hace esa cuenta, de a dos píxeles
 * (SSE2); lo que se mueve va encima, sólo donde pasa. El resultado es el de la cuenta larga (± 2 de 255, por el redondeo; lo comprueba
 * pruebas/probar_letras_rapidas.py): la larga queda de repuesto, si falta memoria, y para el estilo 15, que cambia letra y halo a la vez. */
#include <emmintrin.h>

typedef struct { short *fijo, *parte, *mueve; unsigned char *deja; } LR_HORNO;   /* n×4 (b g r a, ×64) · n (×32768) · fénix: n×4 y n */

static short lr_64(float v) { v = v * 64 + 0.5f; return (short)(v < 0 ? 0 : v > 16320 ? 16320 : v); }
static short lr_k(float v) { v = v * 32768 + 0.5f; return (short)(v < 0 ? 0 : v > 32767 ? 32767 : v); }
static short lr_c(float v) { v = v * 128 + 0.5f; return (short)(v < 0 ? 0 : v > 32640 ? 32640 : v); }     /* un color, 0..255 */
static void lr_color(short *o, const float *rgb, float a) { o[0] = lr_c(rgb[2]); o[1] = lr_c(rgb[1]); o[2] = lr_c(rgb[0]); o[3] = lr_c(a); }

/* un renglón: `col` = 4 shorts por columna, o los mismos 4 para todas (salto 0) */
static void lr_renglon(const short *f, const short *k, const short *col, int salto, unsigned *o, int w)
{
    const __m128i medio = _mm_set1_epi16(32);
    __m128i c = _mm_loadl_epi64((const __m128i *)col);
    c = _mm_unpacklo_epi64(c, c);
    int x = 0;
    for (; x + 1 < w; x += 2) {
        __m128i p = _mm_unpacklo_epi16(_mm_cvtsi32_si128((int)(unsigned short)k[x] | (int)k[x + 1] << 16), _mm_setzero_si128());
        p = _mm_or_si128(p, _mm_slli_epi32(p, 16));
        p = _mm_unpacklo_epi32(p, p);
        if (salto) c = _mm_loadu_si128((const __m128i *)(col + 4 * x));
        __m128i s = _mm_add_epi16(_mm_loadu_si128((const __m128i *)(f + 4 * x)), _mm_mulhi_epi16(p, c));
        s = _mm_srai_epi16(_mm_add_epi16(s, medio), 6);
        _mm_storel_epi64((__m128i *)(o + x), _mm_packus_epi16(s, s));
    }
    if (x < w) {
        const short *q = salto ? col + 4 * x : col;
        unsigned v = 0;
        for (int z = 0; z < 4; z++) { int s = (f[4 * x + z] + ((k[x] * q[z]) >> 16) + 32) >> 6; v |= (unsigned)(s > 255 ? 255 : s) << (8 * z); }
        o[x] = v;
    }
}

/* un color blanco o de otro tono por encima: v + (c − v) × q, en los cuatro canales */
static unsigned lr_encima(unsigned v, const float *bgra, float q)
{
    unsigned o = 0;
    for (int z = 0; z < 4; z++) { float g = (float)((v >> (8 * z)) & 255); o |= (unsigned)(g + (bgra[z] - g) * q + 0.5f) << (8 * z); }
    return o;
}

static int lr_pedir(LR_HORNO *h, int n, int fenix)
{
    ZeroMemory(h, sizeof(*h));
    h->fijo = (short *)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)n * (fenix ? 19 : 10));
    if (!h->fijo) return 0;
    h->parte = h->fijo + 4 * n;
    if (fenix) { h->mueve = h->fijo + 5 * n; h->deja = (unsigned char *)(h->fijo + 9 * n); }
    return 1;
}

/* ── la eléctrica ── */
static int lr_electrica_horno(LR_HORNO *o, const LF_FORMA *f, const unsigned char *capas, int cual)
{
    int w = f->w, n = w * f->h;
    if (!lr_pedir(o, n, 0)) return 0;
    for (int y = 0; y < f->h; y++) {
        float le[3], tu[3];
        le_tonos(f, &g_le[cual], y, le, tu);
        for (int i = y * w; i < (y + 1) * w; i++) {
            float r[3] = { 0, 0, 0 }, a = 0, deja = 1;
            const float *col[4] = { g_le[cual].oscuro, tu, g_le[cual].oscuro, le };
            float al[4] = { (float)capas[3 * n + i] / 255, (float)capas[2 * n + i] / 255, (float)capas[n + i] / 255 * 0.92f, (float)capas[i] / 255 };
            for (int c = 0; c < 4; c++) {
                for (int z = 0; z < 3; z++) r[z] = col[c][z] * al[c] + r[z] * (1 - al[c]);
                a = al[c] + a * (1 - al[c]); deja *= 1 - al[c];
            }
            for (int z = 0; z < 3; z++) o->fijo[4 * i + z] = lr_64(r[2 - z]);
            o->fijo[4 * i + 3] = lr_64(a * 255);
            o->parte[i] = lr_k((float)capas[4 * n + i] / 255 * 0.78f * deja);
        }
    }
    return 1;
}

static void lr_electrica(const LR_HORNO *o, const LF_FORMA *f, int cual, long long ms, float *l, unsigned *sale, int paso)
{
    const LE_COLOR *c = &g_le[cual];
    int w = f->w, h = f->h;
    float u = (float)(int)(ms % LE_VUELTA) / LE_VUELTA, late = le_late(u), col[3];
    short q[4];
    for (int z = 0; z < 3; z++) col[z] = c->halo[z] * late;
    lr_color(q, col, 255 * 0.60f * late);
    for (int y = 0; y < h; y++) lr_renglon(o->fijo + 4 * y * w, o->parte + y * w, q, 0, sale + y * paso, w);
    if (le_rayitos(f, ms, l))
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                float nu = l[2 * (y * w + x)], lu = l[2 * (y * w + x) + 1];
                if (lu <= 0) continue;
                unsigned v = sale[y * paso + x], s = 0;
                float a = (float)(v >> 24);
                a += (255 - a) * lu * 0.40f;
                if (nu > 0) a += (255 - a) * nu;
                for (int z = 0; z < 3; z++) {
                    float g = (float)((v >> (16 - 8 * z)) & 255) + c->rayo[z] * lu * 0.50f;
                    if (nu > 0) g += (255 - g) * (nu > 0.92f ? 0.92f : nu);
                    s |= (unsigned)(g > 255 ? 255 : g + 0.5f) << (16 - 8 * z);
                }
                sale[y * paso + x] = s | (unsigned)(a > 255 ? 255 : a + 0.5f) << 24;
            }
    le_estrellita(f, ms, sale, paso);
}

/* ── la de fuego ── */
#define LR_VIDA 1.24f                                          /* lo más que respira el resplandor */
static int lr_fuego_horno(LR_HORNO *o, const LF_FORMA *f, const unsigned char *capas, int cual)
{
    const LF_COLOR *c = &g_lf[cual];
    int w = f->w, n = w * f->h;
    if (!lr_pedir(o, n, 1)) return 0;
    for (int i = 0; i < n; i++) {
        float yy = lf_alto(f, i / w), r[3] = { 0, 0, 0 }, mu[3] = { 0, 0, 0 }, a = 0, deja = 1, base[3];
        for (int z = 0; z < 3; z++) base[z] = c->arriba[z] + (c->abajo[z] - c->arriba[z]) * lf_suave(yy);
        const float *col[4] = { c->canal, c->aro, base, c->filo };
        float al[4] = { (float)capas[3 * n + i] / 255 * (c->fuego ? 0.55f : 0.70f), (float)capas[2 * n + i] / 255 * 0.96f, (float)capas[i] / 255,
                        capas[i] ? (float)capas[n + i] / 255 * (c->fuego ? 0.50f : 0.34f) * (1 - 0.55f * yy) : 0 };
        for (int k = 0; k < 4; k++) {
            for (int z = 0; z < 3; z++) r[z] = col[k][z] * al[k] + r[z] * (1 - al[k]);
            a = al[k] + a * (1 - al[k]); deja *= 1 - al[k];
        }
        for (int z = 0; z < 3; z++) mu[z] = (c->brasa[z] - base[z]) * c->mancha * (0.45f + 0.55f * yy) * al[2] * (1 - al[3]);
        for (int z = 0; z < 3; z++) { o->fijo[4 * i + z] = lr_64(r[2 - z]); o->mueve[4 * i + z] = (short)(mu[2 - z] * 64); }
        o->fijo[4 * i + 3] = lr_64(a * 255);
        o->parte[i] = lr_k((float)capas[4 * n + i] / 255 * 0.80f * LR_VIDA * deja);
        o->deja[i] = (unsigned char)(deja * 255 + 0.5f);
    }
    return 1;
}

/* el mismo ruido de lf_ruido, por renglones: el renglón de la cuadrícula sirve para varios de la letra */
typedef struct { int iy; float arriba[512], abajo[512]; } LR_RUIDO;
static void lr_ruido_fila(float *o, int w, float px, float ox, int iy, unsigned s)
{
    int antes = -2147483647;
    float a = 0, b = 0;
    for (int x = 0; x < w; x++) {
        float X = (float)x * px + ox;
        int ix = lf_piso(X);
        if (ix != antes) { a = lf_a01((unsigned)ix, (unsigned)iy, s); b = lf_a01((unsigned)(ix + 1), (unsigned)iy, s); antes = ix; }
        o[x] = a + (b - a) * lf_suave(X - (float)ix);
    }
}
static float lr_ruido_poner(LR_RUIDO *r, int w, float px, float ox, float Y, unsigned s)
{
    int iy = lf_piso(Y);
    if (iy == r->iy + 1) { CopyMemory(r->arriba, r->abajo, (SIZE_T)w * 4); lr_ruido_fila(r->abajo, w, px, ox, iy + 1, s); }
    else if (iy != r->iy) { lr_ruido_fila(r->arriba, w, px, ox, iy, s); lr_ruido_fila(r->abajo, w, px, ox, iy + 1, s); }
    r->iy = iy;
    return lf_suave(Y - (float)iy);
}

static void lr_fuego(const LR_HORNO *o, const LF_FORMA *f, const unsigned char *capas, int cual, long long ms, float *l, unsigned *sale, int paso)
{
    static short col[512 * 4];
    static LR_RUIDO A, B;
    const LF_COLOR *c = &g_lf[cual];
    int w = f->w, h = f->h, lenguas = lf_lenguas(f, c, ms, l);
    float T = (float)(ms % 3600000) / 1000.0f;
    for (int x = 0; x < w; x++) {
        float v = lf_vida(f, c, x, T) / LR_VIDA, r[3] = { c->halo[0] * v, c->halo[1] * v, c->halo[2] * v };
        lr_color(col + 4 * x, r, 255 * 0.62f * v);
    }
    A.iy = B.iy = -1000000;
    for (int y = 0; y < h; y++) {
        lr_renglon(o->fijo + 4 * y * w, o->parte + y * w, col, 4, sale + y * paso, w);
        if (lenguas)
            for (int x = 0; x < w; x++) {
                int i = y * w + x;
                float la = l[2 * i], lb = l[2 * i + 1];
                if (la <= 0.004f || !o->deja[i]) continue;
                float q[4], k = lb * 2, t = la * 0.95f, dj = (float)o->deja[i] / 255, tapa = t * 0.75f;
                for (int z = 0; z < 3; z++)
                    q[2 - z] = k > 1 ? c->lengua[1][z] + (c->lengua[0][z] - c->lengua[1][z]) * (k - 1) : c->lengua[2][z] + (c->lengua[1][z] - c->lengua[2][z]) * k;
                q[3] = 255 * 0.75f;
                unsigned v = sale[y * paso + x], s = 0;
                for (int z = 0; z < 4; z++) {                   /* tapa parte del resplandor de atrás y pone lo suyo */
                    float g = (float)((v >> (8 * z)) & 255) - (float)o->parte[i] * (float)col[4 * x + z] / (32768.0f * 128.0f) * tapa + q[z] * t * dj;
                    s |= (unsigned)(g < 0 ? 0 : g > 255 ? 255 : g + 0.5f) << (8 * z);
                }
                sale[y * paso + x] = s;
            }
        int hay = 0;                                            /* el moteado: sólo en los renglones con tinta */
        for (int x = 0; x < w && !hay; x++) hay = capas[y * w + x];
        if (!hay) continue;
        float fa = lr_ruido_poner(&A, w, 0.34f, 0, (float)y * 0.21f + T * 1.15f, f->semilla + 5);
        float fb = lr_ruido_poner(&B, w, 0.62f, 9, (float)y * 0.40f + T * 2.10f, f->semilla + 6);
        for (int x = 0; x < w; x++) {
            if (!capas[y * w + x]) continue;
            float R = 0.6f * (A.arriba[x] * (1 - fa) + A.abajo[x] * fa) + 0.4f * (B.arriba[x] * (1 - fb) + B.abajo[x] * fb);
            float m = lf_suave((R - 0.40f) / 0.34f) / 64;
            if (m <= 0) continue;
            const short *mu = o->mueve + 4 * (y * w + x);
            unsigned v = sale[y * paso + x], s = v & 0xFF000000u;
            for (int z = 0; z < 3; z++) { float g = (float)((v >> (8 * z)) & 255) + (float)mu[z] * m; s |= (unsigned)(g < 0 ? 0 : g > 255 ? 255 : g + 0.5f) << (8 * z); }
            sale[y * paso + x] = s;
        }
    }
    lf_chispas(f, c, ms, sale, paso);
}
