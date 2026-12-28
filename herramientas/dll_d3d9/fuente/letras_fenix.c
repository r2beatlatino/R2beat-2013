/* letras_fenix.c — LA LETRA DE FUEGO del «Fénix» (17-dic-2026): el nombre y el círculo como en la imagen del pedido.
 *
 * La imagen, desarmada y medida (en px del juego, con la mayúscula de 10,5 px):
 *   el NOMBRE    relleno de fuego moteado · filo claro de 0,35 · aro de 0,8 · resplandor de 2,5 · lengüitas de llama que
 *                nacen detrás de las puntas de las letras · alguna chispa
 *   el CÍRCULO   degradé claro → color · filo claro · canal oscuro fino · resplandor de neón. Sin llamas.
 * Lo que se mueve: cada lengua se prende SOLA, en un lugar y un momento al azar, sube, se suelta y se apaga (nada de una onda
 * que recorra la palabra: eso se ve como agua); el moteado sube despacio y el resplandor respira por zonas.
 *
 * No sabe nada de Direct3D: recibe la letra ya dibujada ×LF_SS y escribe píxeles premultiplicados. Así la misma cuenta la usan
 * estilos_texto.c y la vista previa (herramientas/fenix/letras.py), y lo que se aprueba es lo que sale. */

#define LF_SS 4
#define LF_PAD 6                 /* el margen a los costados: ahí entra el resplandor (arriba hacen falta ~10 px de aire) */
#define LF_CADA 28               /* ms entre dos cuadros (≈ 35 por segundo alcanza)           */
#define LF_PTOS 96

typedef struct {
    float arriba[3], abajo[3], brasa[3];   /* el relleno y lo oscuro del moteado */
    float filo[3], aro[3], canal[3], halo[3];
    float lengua[3][3];                    /* la llama: raíz, medio, punta       */
    float mancha, f_halo;
    int fuego;                             /* 1 = con moteado, lenguas y chispas */
} LF_COLOR;

static const LF_COLOR g_lf[] = {
    /* 0 · nombre, morado azulado */
    { { 248, 243, 255 }, { 200, 176, 255 }, { 146, 106, 255 }, { 255, 252, 255 }, { 70, 22, 176 }, { 22, 4, 64 }, { 116, 56, 255 },
      { { 212, 188, 255 }, { 150, 98, 255 }, { 100, 44, 236 } }, 0.80f, 1.0f, 1 },
    /* 1 · círculo, rojo */
    { { 255, 176, 172 }, { 255, 46, 54 }, { 226, 20, 36 }, { 255, 204, 200 }, { 150, 8, 24 }, { 96, 4, 16 }, { 236, 16, 38 },
      { { 255, 190, 150 }, { 255, 80, 50 }, { 200, 20, 20 } }, 0.35f, 0.9f, 0 },
    /* 2 · nombre, el oro de fuego de la imagen tal cual (para comparar) */
    { { 255, 243, 198 }, { 250, 224, 146 }, { 240, 164, 78 }, { 255, 246, 214 }, { 206, 34, 46 }, { 96, 10, 18 }, { 222, 26, 34 },
      { { 255, 196, 96 }, { 255, 112, 40 }, { 214, 40, 22 } }, 0.80f, 1.0f, 1 },
};
#define LF_N ((int)(sizeof(g_lf) / sizeof(g_lf[0])))

typedef struct {
    int w, h, np;
    unsigned semilla;
    float px[LF_PTOS], py[LF_PTOS];        /* de dónde puede nacer una lengua: las puntas de las letras */
    int y0, y1;                            /* la tinta, de arriba a abajo */
} LF_FORMA;

static unsigned lf_azar(unsigned a, unsigned b, unsigned c)
{
    unsigned h = a * 374761393u + b * 668265263u + c * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float lf_a01(unsigned a, unsigned b, unsigned c) { return (float)(lf_azar(a, b, c) & 0xFFFF) / 65535.0f; }
static float lf_suave(float x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static float lf_raiz(float x)                /* (sin la librería de C) */
{
    if (x <= 0) return 0;
    union { float f; unsigned i; } u;
    u.f = x;
    u.i = 0x1FBD1DF5u + (u.i >> 1);
    u.f = 0.5f * (u.f + x / u.f);
    return 0.5f * (u.f + x / u.f);
}
static int lf_piso(float x) { int i = (int)x; return x < (float)i ? i - 1 : i; }

/* ruido suave en 2 dimensiones, 0..1 */
static float lf_ruido(float x, float y, unsigned s)
{
    int ix = lf_piso(x), iy = lf_piso(y);
    float fx = lf_suave(x - (float)ix), fy = lf_suave(y - (float)iy);
    float a = lf_a01((unsigned)ix, (unsigned)iy, s), b = lf_a01((unsigned)(ix + 1), (unsigned)iy, s);
    float c = lf_a01((unsigned)ix, (unsigned)(iy + 1), s), d = lf_a01((unsigned)(ix + 1), (unsigned)(iy + 1), s);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

/* la distancia a la tinta, con signo (px del juego; + afuera), a partir de la letra ×LF_SS: un barrido ida y vuelta */
static void lf_distancia(const unsigned char *m, float *d, int W, int H, int afuera)
{
    const float L = 1e6f, D = 1.41421f;
    for (int i = 0; i < W * H; i++) {
        float c = (float)m[i] / 255.0f;
        if (!afuera) c = 1 - c;
        d[i] = c >= 0.999f ? 0 : c > 0.001f ? 1 - c : L;
    }
#define LF_M(dx, dy, p) do { int xx = x + (dx), yy = y + (dy); if (xx >= 0 && xx < W && yy >= 0 && yy < H) {          \
        float q = d[yy * W + xx] + (p); if (q < d[y * W + x]) d[y * W + x] = q; } } while (0)
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) { LF_M(-1, 0, 1); LF_M(0, -1, 1); LF_M(-1, -1, D); LF_M(1, -1, D); }
        for (int x = W - 1; x >= 0; x--) LF_M(1, 0, 1);
    }
    for (int y = H - 1; y >= 0; y--) {
        for (int x = W - 1; x >= 0; x--) { LF_M(1, 0, 1); LF_M(0, 1, 1); LF_M(1, 1, D); LF_M(-1, 1, D); }
        for (int x = 0; x < W; x++) LF_M(-1, 0, 1);
    }
#undef LF_M
}

/* las capas, w×h×5 bytes: letra · filo · aro · canal · resplandor. `m` = la letra ×LF_SS; `t1`, `t2` = W×H floats prestados */
static void lf_armar(LF_FORMA *f, const unsigned char *m, unsigned char *capas, float *t1, float *t2, int w, int h, int cual,
                     unsigned semilla)
{
    int W = w * LF_SS, H = h * LF_SS, n = w * h, fuego = g_lf[cual].fuego;
    f->w = w; f->h = h; f->np = 0; f->semilla = semilla; f->y0 = h; f->y1 = 0;
    lf_distancia(m, t1, W, H, 1);
    lf_distancia(m, t2, W, H, 0);
    float aro = fuego ? 0.85f : 0.30f, canal = fuego ? 1.25f : 0.80f, filo = fuego ? 0.34f : 0.28f;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float s[5] = { 0, 0, 0, 0, 0 };
            for (int j = 0; j < LF_SS; j++)
                for (int i = 0; i < LF_SS; i++) {
                    int k = (y * LF_SS + j) * W + x * LF_SS + i;
                    float a = t1[k] / LF_SS, b = t2[k] / LF_SS, c = (float)m[k] / 255.0f;
                    s[0] += c;
                    if (c > 0.5f) { float q = (filo - b) * LF_SS + 0.5f; s[1] += q < 0 ? 0 : q > 1 ? 1 : q; }
                    float q = (aro - a) * LF_SS + 0.5f;
                    s[2] += q < 0 ? 0 : q > 1 ? 1 : q;
                    q = (canal - a) * LF_SS + 0.5f;
                    s[3] += q < 0 ? 0 : q > 1 ? 1 : q;
                    float g = 1 - a / 4.6f;                  /* el resplandor: fuerte pegado, y una cola larga */
                    if (g > 0) s[4] += g * g * (0.45f + 0.55f * g * g);
                }
            for (int c = 0; c < 5; c++) {
                float v = s[c] / (LF_SS * LF_SS) * 255 + 0.5f;
                capas[c * n + y * w + x] = (unsigned char)(v > 255 ? 255 : v);
            }
            if (s[0] > LF_SS * LF_SS * 0.4f) { if (y < f->y0) f->y0 = y; if (y > f->y1) f->y1 = y; }
        }
    /* las puntas: tinta con aire arriba. Las de más arriba valen doble (de ahí sale casi todo el fuego de la imagen) */
    float altos = (float)f->y0 + (float)(f->y1 - f->y0) * 0.45f;
    int vistos = 0;
    for (int x = 1; x < w - 1; x++)
        for (int y = f->y0; y <= f->y1; y++) {
            if (capas[y * w + x] < 120 || (y > 0 && capas[(y - 1) * w + x] > 90)) continue;
            if ((float)y > altos) break;
            int lugar = f->np < LF_PTOS ? f->np++ : (int)(lf_azar(semilla, (unsigned)x, 7) % (unsigned)(vistos + 1));
            vistos++;
            if (lugar < LF_PTOS) { f->px[lugar] = (float)x + 0.5f; f->py[lugar] = (float)y + 0.9f; }
            break;
        }
}

/* suma una lengua en `l` (w×h×2: cuánto hay y cuán cerca de la raíz). u = su vida, 0..1 */
static void lf_lengua(const LF_FORMA *f, float *l, float x0, float y0, float alto, float ancho, float cae, float u)
{
    float crece = lf_suave(u / 0.42f), suelta = lf_suave((u - 0.46f) / 0.54f);
    float punta = alto * (0.25f + 0.75f * crece) + alto * 0.35f * suelta, raiz = punta * 0.80f * suelta;
    float fuerza = lf_suave(u / 0.12f) * (1 - lf_suave((u - 0.62f) / 0.38f));
    if (fuerza <= 0.01f || punta <= raiz) return;
    int ya = lf_piso(y0 - punta - 1), yb = lf_piso(y0 + 2), xa = lf_piso(x0 - ancho - 1 - (cae < 0 ? -cae : 0)),
        xb = lf_piso(x0 + ancho + 1 + (cae > 0 ? cae : 0));
    if (ya < 0) ya = 0;
    if (yb >= f->h) yb = f->h - 1;
    if (xa < 0) xa = 0;
    if (xb >= f->w) xb = f->w - 1;
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float sa = 0, sb = 0;
            for (int k = 0; k < 9; k++) {
                float s = (y0 - ((float)y + (0.5f + (float)(k / 3)) / 3)) , X = (float)x + (0.5f + (float)(k % 3)) / 3;
                float t = (s - raiz) / (punta - raiz);           /* 0 la raíz, 1 la punta */
                if (t < -0.25f || t >= 1) continue;
                float q = s / alto, eje = x0 + cae * q * q;      /* se inclina cada vez más */
                float panza = t < 0.22f ? 0.72f + 0.28f * lf_suave((t + 0.25f) / 0.47f) : lf_raiz(1 - (t - 0.22f) / 0.78f) * (1 - 0.35f * t);
                float d = X - eje;
                if (d < 0) d = -d;
                float v = (ancho * 0.5f * panza - d) / 0.45f + 0.5f;
                if (v <= 0) continue;
                if (v > 1) v = 1;
                sa += v; sb += v * (1 - (t < 0 ? 0 : t)) * (1 - 0.75f * suelta);   /* suelta se enfría: no queda clarita */
            }
            if (sa <= 0) continue;
            float a = sa / 9 * fuerza, *p = l + 2 * (y * f->w + x);
            if (a > p[0]) p[1] = sb / sa;
            p[0] = p[0] + a - p[0] * a;
        }
}

/* las lenguas de este instante, en `l` (w×h×2). 0 = no lleva (y `l` no se toca) */
static int lf_lenguas(const LF_FORMA *f, const LF_COLOR *c, long long ms, float *l)
{
    int w = f->w, n = w * f->h;
    if (!c->fuego || !f->np) return 0;
    for (int i = 0; i < 2 * n; i++) l[i] = 0;
    {
        int focos = 2 + w / 7;                                 /* cada foco prende UNA lengua, descansa y prende otra en otro lado */
        for (int i = 0; i < focos; i++) {
            int ciclo = 760 + (int)(lf_azar(f->semilla, (unsigned)i, 1) % 900u);
            long long t = ms + lf_azar(f->semilla, (unsigned)i, 2) % 4000u;
            unsigned k = (unsigned)(t / ciclo);
            if (lf_a01(f->semilla + 31u * (unsigned)i, k, 3) > 0.80f) continue;      /* a veces no prende */
            float vive = 0.62f + 0.38f * lf_a01(f->semilla + 31u * (unsigned)i, k, 4);
            float u = (float)(t % ciclo) / (float)ciclo / vive;
            if (u >= 1) continue;
            int p = (int)(lf_azar(f->semilla + 31u * (unsigned)i, k, 5) % (unsigned)f->np);
            float g = lf_a01(f->semilla + 31u * (unsigned)i, k, 6), z = lf_a01(f->semilla + 31u * (unsigned)i, k, 8);
            lf_lengua(f, l, f->px[p], f->py[p], 3.6f + 3.6f * g * g, 1.9f + 1.1f * z, (z - 0.36f) * 3.2f, u);
        }
    }
    return 1;
}

/* la altura dentro de la tinta, 0 arriba .. 1 abajo */
static float lf_alto(const LF_FORMA *f, int y)
{
    float yy = f->y1 > f->y0 ? (float)(y - f->y0) / (float)(f->y1 - f->y0) : 0.5f;
    return yy < 0 ? 0 : yy > 1 ? 1 : yy;
}

/* el resplandor de la columna `x`: respira por zonas */
static float lf_vida(const LF_FORMA *f, const LF_COLOR *c, int x, float T)
{
    float zona = lf_ruido((float)x * 0.085f + 40, T * 0.95f, f->semilla + 11);
    return c->f_halo * (0.62f + 0.62f * lf_suave((zona - 0.18f) / 0.64f));
}

/* las chispas: un punto que sube y se apaga */
static void lf_chispas(const LF_FORMA *f, const LF_COLOR *c, long long ms, unsigned *sale, int paso)
{
    int w = f->w, h = f->h;
    if (c->fuego && f->np) {
        int chispas = 1 + w / 34;
        for (int i = 0; i < chispas; i++) {
            int ciclo = 1500 + (int)(lf_azar(f->semilla, (unsigned)i, 21) % 1300u);
            long long t = ms + lf_azar(f->semilla, (unsigned)i, 22) % 5000u;
            unsigned k = (unsigned)(t / ciclo), s = f->semilla + 977u * (unsigned)i;
            float u = (float)(t % ciclo) / (float)ciclo / 0.55f;
            if (u >= 1) continue;
            int p = (int)(lf_azar(s, k, 23) % (unsigned)f->np);
            float X = f->px[p] + (lf_a01(s, k, 24) - 0.5f) * 7 * u, Y = f->py[p] - 2 - 7.5f * u, b = lf_suave(u / 0.15f) * (1 - u);
            int x0 = lf_piso(X - 0.5f), y0 = lf_piso(Y - 0.5f);
            float fx = X - 0.5f - (float)x0, fy = Y - 0.5f - (float)y0;
            for (int e = 0; e < 4; e++) {
                int x = x0 + (e & 1), y = y0 + (e >> 1);
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                float q = b * ((e & 1) ? fx : 1 - fx) * ((e >> 1) ? fy : 1 - fy);
                unsigned v = sale[y * paso + x], o = 0;
                for (int z = 0; z < 4; z++) {
                    float g = (float)((v >> (24 - 8 * z)) & 255) + (z ? c->lengua[0][z - 1] : 170.0f) * q;
                    o |= (unsigned)(g > 255 ? 255 : g) << (24 - 8 * z);
                }
                sale[y * paso + x] = o;
            }
        }
    }
}

/* el cuadro del instante `ms`, premultiplicado A8R8G8B8, en `sale` (`paso` = píxeles por renglón). `l` = w×h×2 prestados
 * (★ en el juego va la de letras_rapidas.c, que da lo mismo; ésta es el patrón y la de repuesto) */
static void lf_componer(const LF_FORMA *f, const unsigned char *capas, int cual, long long ms, float *l, unsigned *sale, int paso)
{
    const LF_COLOR *c = &g_lf[cual];
    int w = f->w, h = f->h, n = w * h, lenguas = lf_lenguas(f, c, ms, l);
    const unsigned char *letra = capas, *filo = capas + n, *aro = capas + 2 * n, *canal = capas + 3 * n, *halo = capas + 4 * n;
    float T = (float)(ms % 3600000) / 1000.0f;                 /* (una vuelta por hora: los float no pierden finura) */
    for (int x = 0; x < w; x++) {
        float vida = lf_vida(f, c, x, T);
        for (int y = 0; y < h; y++) {
            int i = y * w + x;
            float r[3] = { 0, 0, 0 }, a = 0;
#define LF_SOBRE(col, al, tapa) do { float q_ = (al), t_ = q_ * (tapa); if (q_ > 1) q_ = 1; if (t_ > 1) t_ = 1;                    \
            for (int z = 0; z < 3; z++) r[z] = (col)[z] * q_ + r[z] * (1 - t_); a = t_ + a * (1 - t_); } while (0)
            LF_SOBRE(c->halo, (float)halo[i] / 255.0f * 0.80f * vida, 0.62f);        /* luz: tapa menos de lo que suma */
            float la = lenguas ? l[2 * i] : 0, lb = lenguas ? l[2 * i + 1] : 0;
            if (la > 0.004f) {
                float q[3], k = lb * 2;
                for (int z = 0; z < 3; z++)
                    q[z] = k > 1 ? c->lengua[1][z] + (c->lengua[0][z] - c->lengua[1][z]) * (k - 1) : c->lengua[2][z] + (c->lengua[1][z] - c->lengua[2][z]) * k;
                LF_SOBRE(q, la * 0.95f, 0.75f);
            }
            LF_SOBRE(c->canal, (float)canal[i] / 255.0f * (c->fuego ? 0.55f : 0.70f), 1);
            LF_SOBRE(c->aro, (float)aro[i] / 255.0f * 0.96f, 1);
            if (letra[i]) {
                float yy = lf_alto(f, y), q[3];
                /* el moteado: dos ruidos que suben a distinto paso; apretado, para que sean manchas y no niebla */
                float R = 0.6f * lf_ruido((float)x * 0.34f, (float)y * 0.21f + T * 1.15f, f->semilla + 5) +
                          0.4f * lf_ruido((float)x * 0.62f + 9, (float)y * 0.40f + T * 2.10f, f->semilla + 6);
                float m = lf_suave((R - 0.40f) / 0.34f) * c->mancha * (0.45f + 0.55f * yy);
                for (int z = 0; z < 3; z++) {
                    q[z] = c->arriba[z] + (c->abajo[z] - c->arriba[z]) * lf_suave(yy);
                    q[z] += (c->brasa[z] - q[z]) * m;
                }
                LF_SOBRE(q, (float)letra[i] / 255.0f, 1);
                LF_SOBRE(c->filo, (float)filo[i] / 255.0f * (c->fuego ? 0.50f : 0.34f) * (1 - 0.55f * yy), 1);
            }
#undef LF_SOBRE
            unsigned px = (unsigned)(a * 255 + 0.5f) << 24;
            for (int z = 0; z < 3; z++) { float v = r[z] + 0.5f; px |= (unsigned)(v > 255 ? 255 : v) << (16 - 8 * z); }
            sale[y * paso + x] = px;
        }
    }
    lf_chispas(f, c, ms, sale, paso);
}
