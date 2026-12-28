/* letras_electricas.c — LA LETRA ELÉCTRICA (28-dic-2026): dos videos de referencia, en azul y en rosa.
 *
 * El video, desarmado y medido (es una tarjeta ×6,6; en px del juego, con la mayúscula de ~11 px):
 *   relleno en degradé · canal oscuro fino · TUBO claro alrededor · filo oscuro · resplandor del color
 *   y unos RAYITOS que recorren la palabra de izquierda a derecha y la encandilan al pasar; después, calma. Vuelta: 1,8 s.
 * El círculo va casi blanco y el nombre lleno de color, como en el pedido.
 * A tamaño real el tubo y el relleno se juntan: acá el tubo es de un tono medio (no blanco) y el canal más marcado, para que se LEA.
 *
 * Como letras_fenix.c (de ahí vienen LF_FORMA, el azar y la distancia): no sabe nada de Direct3D; recibe la letra ×LF_SS y escribe
 * píxeles premultiplicados. La vista previa (herramientas/letras_electricas/vista.py) usa esta misma cuenta. */

#define LE_VUELTA 1800           /* ms */
#define LE_PASO 60               /* cada cuánto cambian de forma los rayitos, como en el video */

typedef struct { float arriba[3], abajo[3], tubo1[3], tubo2[3], oscuro[3], halo[3], rayo[3]; } LE_COLOR;

static const LE_COLOR g_le[] = {
    /* 0 · azul, el nombre */
    { { 78, 170, 255 }, { 158, 236, 255 }, { 74, 128, 244 }, { 22, 62, 196 }, { 4, 12, 62 }, { 30, 120, 255 }, { 170, 226, 255 } },
    /* 1 · azul, el círculo */
    { { 255, 255, 255 }, { 178, 218, 255 }, { 132, 176, 255 }, { 52, 98, 214 }, { 4, 12, 62 }, { 30, 120, 255 }, { 170, 226, 255 } },
    /* 2 · rosa, el nombre */
    { { 255, 98, 182 }, { 255, 190, 228 }, { 236, 60, 156 }, { 170, 14, 104 }, { 62, 4, 44 }, { 255, 44, 156 }, { 255, 204, 238 } },
    /* 3 · rosa, el círculo */
    { { 255, 255, 255 }, { 255, 196, 230 }, { 255, 150, 208 }, { 206, 48, 138 }, { 62, 4, 44 }, { 255, 44, 156 }, { 255, 204, 238 } },
};

static unsigned char le_byte(float v) { v = v * 255 + 0.5f; return (unsigned char)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* las capas, w×h×5 bytes: letra · canal · tubo · filo de afuera · resplandor. `gordo` = cuánto se engrosa la letra (px del juego) */
static void le_armar(LF_FORMA *f, const unsigned char *m, unsigned char *capas, float *t1, int w, int h, float gordo, unsigned semilla)
{
    int W = w * LF_SS, H = h * LF_SS, n = w * h;
    static const float radio[4] = { 0, 0.46f, 1.12f, 1.62f };
    f->w = w; f->h = h; f->np = 0; f->semilla = semilla; f->y0 = h; f->y1 = 0;
    lf_distancia(m, t1, W, H, 1);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float s[5] = { 0, 0, 0, 0, 0 };
            for (int j = 0; j < LF_SS; j++)
                for (int i = 0; i < LF_SS; i++) {
                    float a = t1[(y * LF_SS + j) * W + x * LF_SS + i] / LF_SS - gordo;
                    for (int c = 0; c < 4; c++) { float q = (radio[c] - a) * LF_SS + 0.5f; s[c] += q < 0 ? 0 : q > 1 ? 1 : q; }
                    float g = 1 - (a < 0 ? 0 : a) / 5.0f;
                    if (g > 0) s[4] += g * g * (0.40f + 0.60f * g * g);
                }
            for (int c = 0; c < 5; c++) capas[c * n + y * w + x] = le_byte(s[c] / (LF_SS * LF_SS));
            if (s[0] > LF_SS * LF_SS * 0.4f) { if (y < f->y0) f->y0 = y; if (y > f->y1) f->y1 = y; }
        }
    /* px[0], px[1] = de dónde a dónde va la palabra; el resto, puntas de letras donde puede brillar una estrellita */
    int x0 = w, x1 = 0;
    for (int i = 0; i < n; i++) if (capas[i] > 100) { int x = i % w; if (x < x0) x0 = x; if (x > x1) x1 = x; }
    if (x1 < x0) return;
    f->px[0] = (float)x0; f->px[1] = (float)x1; f->py[0] = f->py[1] = 0; f->np = 2;
    for (int x = x0; x <= x1 && f->np < LF_PTOS; x += 2)
        for (int y = f->y0; y <= f->y1; y++)
            if (capas[y * w + x] > 150) { f->px[f->np] = (float)x + 0.5f; f->py[f->np++] = (float)y + 0.5f; break; }
}

/* un tramo de rayo en `l` (w×h×2: el núcleo y la luz que tira) */
static void le_tramo(float *l, int w, int h, float ax, float ay, float bx, float by, float fuerza)
{
    const float R = 2.6f;
    int x0 = lf_piso((ax < bx ? ax : bx) - R), x1 = lf_piso((ax > bx ? ax : bx) + R), y0 = lf_piso((ay < by ? ay : by) - R), y1 = lf_piso((ay > by ? ay : by) + R);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= w) x1 = w - 1;
    if (y1 >= h) y1 = h - 1;
    float dx = bx - ax, dy = by - ay, ll = dx * dx + dy * dy + 1e-4f;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float X = (float)x + 0.5f - ax, Y = (float)y + 0.5f - ay, t = (X * dx + Y * dy) / ll;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            X -= dx * t; Y -= dy * t;
            float d = lf_raiz(X * X + Y * Y), nu = (0.80f - d) * 1.15f * fuerza, lu = 1 - d / R, *p = l + 2 * (y * w + x);
            if (nu > p[0]) p[0] = nu > 1 ? 1 : nu;
            if (lu > 0 && lu * lu * fuerza > p[1]) p[1] = lu * lu * fuerza;
        }
}

/* los colores del renglón `y`: el relleno y el tubo */
static void le_tonos(const LF_FORMA *f, const LE_COLOR *c, int y, float *le, float *tu)
{
    float yy = f->y1 > f->y0 ? ((float)y - (float)f->y0) / (float)(f->y1 - f->y0) : 0.5f;
    yy = yy < 0 ? 0 : yy > 1 ? 1 : yy;
    float brillo = yy < 0.36f ? (0.36f - yy) / 0.36f * 0.30f : 0;
    for (int z = 0; z < 3; z++) {
        le[z] = c->arriba[z] + (c->abajo[z] - c->arriba[z]) * lf_suave(yy);
        le[z] += (255 - le[z]) * brillo;
        tu[z] = c->tubo1[z] + (c->tubo2[z] - c->tubo1[z]) * lf_suave(yy * 1.15f);
    }
}

/* cuánto late el resplandor en el punto `u` de la vuelta */
static float le_late(float u) { return 0.86f + 0.14f * (u < 0.5f ? 1 - 2 * lf_suave(2 * u) : 2 * lf_suave(2 * u - 1) - 1); }

/* los rayitos que cruzan la palabra, en `l` (w×h×2). 0 = ahora no hay (y `l` no se toca) */
static int le_rayitos(const LF_FORMA *f, long long ms, float *l)
{
    int w = f->w, h = f->h, ahora = (int)(ms % LE_VUELTA);
    unsigned vuelta = (unsigned)((ms / LE_VUELTA) & 0xFFFF);
    float u = (float)ahora / LE_VUELTA, x0 = f->px[0], x1 = f->px[1], y0 = (float)f->y0, y1 = (float)f->y1 + 1;
    if (f->np < 2 || u <= 0.04f || u >= 0.60f) return 0;
    for (int i = 0; i < 2 * w * h; i++) l[i] = 0;
    float fz = lf_suave((u - 0.04f) / 0.05f) * lf_suave((0.60f - u) / 0.10f), va = x0 + (x1 - x0) * (u - 0.04f) / 0.56f;
    unsigned q = f->semilla + vuelta * 977u + (unsigned)(ahora / LE_PASO) * 131u;
    float abre = (x1 - x0) * 0.09f;
    if (abre < 4) abre = 4;
    for (unsigned j = 0; j < 3; j++) {
        float x = va + (lf_a01(q, j, 1) + lf_a01(q, j, 2) - 1) * abre * 1.4f, y = y0 - 2.6f * lf_a01(q, j, 3), fin = y1 + 3.0f * lf_a01(q, j, 4) - 0.6f;
        float k = fz * (0.55f + 0.45f * lf_a01(q, j, 5));
        for (unsigned p = 0; y < fin && p < 14; p++) {
            float nx = x + (lf_a01(q + j * 71u, p, 6) - 0.5f) * 5.0f, ny = y + 1.1f + 1.7f * lf_a01(q + j * 71u, p, 7);
            le_tramo(l, w, h, x, y, nx, ny, k);
            if (lf_a01(q + j * 71u, p, 8) > 0.78f)          /* una rama corta */
                le_tramo(l, w, h, nx, ny, nx + (lf_a01(q + j * 71u, p, 9) - 0.5f) * 8, ny + 1.6f * lf_a01(q + j * 71u, p, 10), k * 0.6f);
            x = nx; y = ny;
        }
    }
    return 1;
}

/* en la calma, una estrellita en la punta de una letra */
static void le_estrellita(const LF_FORMA *f, long long ms, unsigned *sale, int paso)
{
    int w = f->w, h = f->h;
    unsigned vuelta = (unsigned)((ms / LE_VUELTA) & 0xFFFF);
    float u = (float)(int)(ms % LE_VUELTA) / LE_VUELTA;
    if (f->np > 2 && u > 0.62f && u < 0.98f) {
        float b = lf_suave((u - 0.62f) / 0.12f) * lf_suave((0.98f - u) / 0.20f);
        int p = 2 + (int)(lf_azar(f->semilla, vuelta, 41) % (unsigned)(f->np - 2)), cx = (int)f->px[p], cy = (int)f->py[p];
        for (int k = -3; k <= 3; k++)
            for (int e = 0; e < (k ? 2 : 1); e++) {
                int x = cx + (e ? 0 : k), y = cy + (e ? k : 0), d = k < 0 ? -k : k;
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                float q = b * (d == 0 ? 1 : d == 1 ? 0.72f : d == 2 ? 0.34f : 0.10f);
                unsigned v = sale[y * paso + x], o = 0;
                for (int z = 0; z < 4; z++) { float g = (float)((v >> (24 - 8 * z)) & 255); g += (255 - g) * q; o |= (unsigned)(g + 0.5f) << (24 - 8 * z); }
                sale[y * paso + x] = o;
            }
    }
}

/* el cuadro del instante `ms`, premultiplicado A8R8G8B8 (`paso` = píxeles por renglón). `l` = w×h×2 prestados
 * (★ en el juego va la de letras_rapidas.c, que da lo mismo; ésta es el patrón, la de la imagen fija y la de repuesto) */
static void le_componer(const LF_FORMA *f, const unsigned char *capas, int cual, long long ms, float *l, unsigned *sale, int paso)
{
    const LE_COLOR *c = &g_le[cual];
    int quieto = ms < 0;                                       /* para una imagen fija: ni rayos, ni estrellita, ni resplandor */
    if (quieto) ms = LE_VUELTA * 61 / 100;
    int w = f->w, h = f->h, n = w * h, rayos = le_rayitos(f, ms, l);
    float late = le_late((float)(int)(ms % LE_VUELTA) / LE_VUELTA);
    for (int y = 0; y < h; y++) {
        float le[3], tu[3];
        le_tonos(f, c, y, le, tu);
        for (int x = 0; x < w; x++) {
            int i = y * w + x;
            float r[3] = { 0, 0, 0 }, a = 0, nu = rayos ? l[2 * i] : 0, lu = rayos ? l[2 * i + 1] : 0;
#define LE_SOBRE(col, al, tapa) do { float q_ = (al), t_ = q_ * (tapa); if (q_ > 1) q_ = 1; if (t_ > 1) t_ = 1;                    \
            for (int z = 0; z < 3; z++) r[z] = (col)[z] * q_ + r[z] * (1 - t_); a = t_ + a * (1 - t_); } while (0)
            if (!quieto) LE_SOBRE(c->halo, (float)capas[4 * n + i] / 255.0f * 0.78f * late, 0.60f);
            LE_SOBRE(c->oscuro, (float)capas[3 * n + i] / 255.0f, 1);
            LE_SOBRE(tu, (float)capas[2 * n + i] / 255.0f, 1);
            LE_SOBRE(c->oscuro, (float)capas[n + i] / 255.0f * 0.92f, 1);
            LE_SOBRE(le, (float)capas[i] / 255.0f, 1);
#undef LE_SOBRE
            if (lu > 0) {                                       /* la luz del rayo: suma (y encandila la letra) */
                for (int z = 0; z < 3; z++) r[z] += c->rayo[z] * lu * 0.50f;
                a += (1 - a) * lu * 0.40f;
                if (nu > 0) { for (int z = 0; z < 3; z++) r[z] += (255 - r[z]) * (nu > 0.92f ? 0.92f : nu); a += (1 - a) * nu; }
            }
            unsigned px = (unsigned)((a > 1 ? 1 : a) * 255 + 0.5f) << 24;
            for (int z = 0; z < 3; z++) { float v = r[z] + 0.5f; px |= (unsigned)(v > 255 ? 255 : v) << (16 - 8 * z); }
            sale[y * paso + x] = px;
        }
    }
    le_estrellita(f, ms, sale, paso);
}
