/* npc_globos.c — los GLOBOS DE TEXTO de los NPC de la sala de Navidad (29-nov-2026)
 *
 *   Eñeños (fase 2 de la sala de Navidad): *«globos de texto … que no llenen el chat de los jugadores … interacciones
 *   casuales, sin identidades más allá de sus nombres»*.
 *
 *   La sala (`club_chatting` del pak `rnr_ui_bg_sala_zz_navidad.pak`, armado con
 *   herramientas/isla_temporada/sala_navidad.py del repo privado) trae a Silver, King, Marie y Naree ADENTRO de la
 *   escena, con una «obra» de 48 s horneada en su .ani (sala_navidad_guion.py). Acá sólo se DIBUJAN sus frases, sobre
 *   la cabeza de cada uno y en su momento de la obra. No pasa nada por el server ni por el chat.
 *
 *   CUÁNDO: la sala es la nuestra si se cargó la textura `Nocull_xm_maqueta` (fx_textura_cargada → ng_textura) y si la
 *   VISTA del cuadro es la de la charla (MEDIDA el 29-nov: traslación y = −316,6, z = 1152,3, inclinación −0,031 —
 *   la x no se mira, por si la cámara sigue al personaje). El reloj de la obra arranca cuando la sala aparece después
 *   de ≥ 1,5 s sin verla (la escena se carga de nuevo en cada entrada, y su .ani empieza en 0).
 *   DÓNDE: cada globo sobre la cabeza del NPC (su lugar en la sala + 420 de alto), proyectado con la VISTA y la PROYECCIÓN
 *   del cuadro (fx_settr). Se dibuja en el Present (fx_present), entre un BeginScene/EndScene propio, con el quad de
 *   pausa_barra.c (pb_quad_tam). Aparece y se va con un fundido de 0,25 s.
 *   ⚠ Los lugares de los NPC y los tiempos son los de sala_navidad.py / sala_navidad_guion.py: si cambian allá,
 *     cambian acá (NG_NPC y NG_FRASES).
 *
 *   ⛔ [sala_navidad] globos=0 en d3d9_proxy.ini lo apaga. Va dentro de la isla de temporada (isla_fx): la dll de prod
 *     (sin temporada) no lo engancha.
 */

#include "npc_reaccion_datos.h"     /* ★ etapa 4: la reacción al clic (generada por sala_navidad_reaccion.py) */

#define NG_TW 512
#define NG_TH 512

typedef struct { const char *nombre; float x, y, z; COLORREF color; } NG_NPC_T;
static const NG_NPC_T NG_NPC[] = {      /* (el mismo orden que NR_NPCS: sala_navidad.NPC_TRAJES) */
    { "Silver",  -1150.0f, 350.0f, 690.0f, RGB(90, 110, 150) },
    { "King",     -330.0f, 350.0f, 860.0f, RGB(200, 40, 40) },
    { "Marie",    -700.0f, 350.0f, 330.0f, RGB(220, 110, 30) },
    { "Naree",    -650.0f, 350.0f, 870.0f, RGB(150, 90, 200) },
    { "Lindsey",  -250.0f, 350.0f, 620.0f, RGB(60, 110, 200) },
    { "Sue",       180.0f, 350.0f, 520.0f, RGB(40, 150, 110) },
    { "Mayordomo", -1045.0f, 350.0f, 872.0f, RGB(60, 60, 80) },     /* ★ 30-nov: el que sirve el chocolate */
};
enum { NG_SILVER, NG_KING, NG_MARIE, NG_NAREE, NG_LINDSEY, NG_SUE, NG_MAYORDOMO, NG_NNPC };
/* ★ dónde está cada NPC AHORA (King camina): la cadera de su último dibujo (ng_antes_dip la reconoce por su pieza 0) */
static float g_ng_npc_x[NG_NNPC], g_ng_npc_z[NG_NNPC];
static float g_ng_npc_fx[NG_NNPC], g_ng_npc_fz[NG_NNPC];   /* ★ 30-nov: hacia dónde mira (eje z de la cadera, en x-z) */
/* ★ EL RELOJ DE LA OBRA, leído de la sala misma: el nodo `xm_reloj` (sala_navidad.py) es un triángulo degenerado — firma
 *   (3 vértices, 2 triángulos) — cuya escala es 1 + cuadro/1000 de la animación de la escena (~40 cuadros por segundo).
 *   Antes el reloj era propio y se perdía: el cartel «Ha recibido…» frena el dibujo de la sala y volvía a empezar. */
static float g_ng_obra_ms = -1.0f;
static DWORD g_ng_obra_t = 0;
static DWORD g_ng_npc_t[NG_NNPC];
static void ng_donde(int k, float *x, float *z)
{
    if (g_ng_npc_t[k] && GetTickCount() - g_ng_npc_t[k] < 500) { *x = g_ng_npc_x[k]; *z = g_ng_npc_z[k]; }
    else { *x = NG_NPC[k].x; *z = NG_NPC[k].z; }
}

typedef struct { int npc; int desde, hasta; const wchar_t *txt; } NG_FRASE_T;   /* ms dentro de la obra */
#include "npc_globos_frases.h"    /* ★ 3.ª obra: las frases y sus tiempos, GENERADOS del guion (sala_navidad_guion.py) */
#define NG_NFRASES ((int)(sizeof(NG_FRASES) / sizeof(NG_FRASES[0])))
/* ★ 30-nov 2.ª (Eñeños: «se ve un parpadeo nada agradable al pasar el mouse … en lugar de eso, un globo de texto con
 *   PUNTITOS EN SECUENCIA, para que el jugador se dé cuenta que puede interactuar»): con el mouse sobre un NPC, arriba
 *   suyo un globito «•», «• •», «• • •» que se va llenando (como «está escribiendo»). Son tres frases más, después de
 *   las de la obra (índices NG_NFRASES … +2), con el NPC que está bajo el mouse. */
#define NG_NPUNTOS 3
static NG_FRASE_T g_ng_puntos[NG_NPUNTOS] = { { 0, 0, 0, L"\x2022" }, { 0, 0, 0, L"\x2022 \x2022" },
                                              { 0, 0, 0, L"\x2022 \x2022 \x2022" } };
#define NG_NTODAS (NG_NFRASES + NG_NPUNTOS)
static const NG_FRASE_T *ng_frase(int i) { return i < NG_NFRASES ? &NG_FRASES[i] : &g_ng_puntos[i - NG_NFRASES]; }
/* ★ un globo de SÍMBOLOS (sin letras): chico, redondo, sin el nombre, los símbolos grandes y del color del NPC */
static int ng_es_simbolo(const wchar_t *s)
{
    for (; *s; s++)
        if ((*s >= L'a' && *s <= L'z') || (*s >= L'A' && *s <= L'Z') || (*s >= 0xC0 && *s < 0x250)) return 0;
    return 1;
}

static float  g_ng_cam_zmax = -9999.0f;          /* ★ 29-nov: la cámara de la charla no pasa de acá (ver ng_matriz) */
static int    g_ng_activo = -1;          /* -1 sin leer el ini */
static int    g_ng_cargada = 0;          /* se cargó la textura de nuestra sala */
static float  g_ng_vista[16], g_ng_proy[16], g_ng_mundo[16];
static DWORD  g_ng_vista_t = 0;          /* GetTickCount de la última VISTA de la charla */
static DWORD  g_ng_visto_t = 0, g_ng_t0 = 0;
static void  *g_ng_tex = NULL, *g_ng_dev = NULL;
static int    g_ng_pool = 1, g_ng_fallo = 0, g_ng_dibujos = 0;
static HDC    g_ng_dc = NULL;
static DWORD *g_ng_gdi = NULL;
static HFONT  g_ng_f = NULL, g_ng_fn = NULL;
static HFONT g_ng_fs = NULL;          /* ★ 30-nov: la de los símbolos (Segoe UI Symbol) */
static int    g_ng_firma = -1, g_ng_alto_letra = 0;
static int    g_ng_vw = 0, g_ng_vh = 0;              /* ★ etapa 4: el backbuffer del último cuadro (para el clic) */
/* ★ 30-nov (Eñeños: «que el char tenga como el efecto al tener el mouse sobre monturas, para que el jugador sepa que
 *   puede hacer clic»): el NPC bajo el mouse BRILLA (cada pieza suya se dibuja otra vez encima, aditiva, con
 *   contorno.hlsl: un borde dorado que late) y el cursor pasa a la mano de las monturas (el 7, action01). */
static int    g_ng_hover = -1, g_ng_rim = 0, g_ng_cursor_puesto = 0;
static float  g_ng_mx = -1.0f, g_ng_my = -1.0f;      /* el mouse, en píxeles del backbuffer */
static DWORD  g_ng_mouse_t = 0;
static int    g_nr_npc;                           /* (declarados más abajo, con la reacción al clic) */
static DWORD  g_nr_fin;
static int    ng_npc_bajo(float mx, float my, int vw, int vh);
static int    ng_ui_bajo(float mx, float my);       /* ★ 01-dic: ¿hay interfaz del juego bajo el mouse? */
static void   ng_ui_cuadro(void);
static void   nd_present(void *dev, int vw, int vh);
static int    g_nr_npc;
static int    g_ng_caja[NG_NTODAS][4];  /* dónde quedó cada globo en la textura: x, y, w, h (0 = no está) */

static void ng_leer_ini(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    g_ng_activo = GetPrivateProfileIntA("sala_navidad", "globos", 1, ini);
    g_ng_cam_zmax = (float)(int)GetPrivateProfileIntA("sala_navidad", "camara_fondo", -9999, ini);   /* ★ de fábrica: sin tope (avanza) */
    apuntar("  [sala_navidad] globos de los NPC %s", g_ng_activo ? "prendidos" : "APAGADOS ([sala_navidad] globos=0)");
}

/* lo llama fx_textura_cargada con el nombre base (sin carpeta ni extensión) de cada textura que carga el juego */
static void ng_textura(const char *base)
{
    if (!g_ng_cargada && lstrcmpiA(base, "nocull_xm_maqueta") == 0) {
        g_ng_cargada = 1;
        apuntar("  [sala_navidad] se cargó la sala de Navidad: los globos de los NPC quedan listos");
    }
}

/* ★ 29-nov (Eñeños: «la cámara hace como un zambullido hacia adelante al ir hacia la ventana»): la cámara de la charla
 *   SIGUE al personaje (MEDIDO: con el personaje en (−500, −140) la cámara está en (−500, 352, −1142,5): 1002,5 detrás).
 *   Con la zona de fábrica (z ≤ 198) nunca pasaba de z = −804,5; con la zona más honda se metía en la sala. ⇒ la VISTA de
 *   la charla se corrige acá: la cámara sigue al personaje de costado, pero hacia el fondo no pasa de NG_CAM_ZMAX
 *   (el personaje se aleja de ella). [sala_navidad] camara_fondo=-804 (−9999 = no tocar). */
static float g_ng_vista_aj[16], g_ng_vista_normal[16], g_ng_cam_y = 352.3f;
static int   g_ng_hay_normal = 0;

/* lo llama fx_settr con cada matriz que pone el juego. Devuelve la matriz a usar (la VISTA de la charla, corregida) */
/* ★ 01-dic (Eñeños: «¿por qué el minichar no se ve?»): MEDIDO en el espejo, Entrenamiento: con [sala_navidad] jugar=1 el
 *   recuadro del minichar sale VACÍO; con jugar=0 sale el muñeco. El log lo explicaba: «la sala de Navidad a la vista»
 *   EN PLENA CARRERA. Una vez cargada la sala (g_ng_cargada no vuelve a 0), cualquier vista que «mira derecho y está arriba
 *   del piso» pasaba por la de la charla — también la del minichar (y la de la carrera) — y ng_matriz la PISABA con la
 *   vista corregida de la sala. ⇒ sólo se toca la vista cuando la escena ACTIVA es la sala: [[0x9314CC]+0xAFFC] ==
 *   [0x9314C0] (cRoom), el mismo gate que usa el juego (0x5965D8). Medido: en carrera da «otra». */
/* ★ 06-dic · EL LAG DESPUÉS DE LA SALA (laptop HD 5500, 12 jugadores: isla 60 → sala/carrera/isla al volver 24-46).
 *   MEDIDO con un muestreador del hilo principal: en la sala el 59 % del tiempo estaba en ZwQueryVirtualMemory, llamado
 *   desde ACÁ — ng_matriz corre con CADA SetTransform (decenas de miles por segundo: una matriz por objeto) y fl_leible
 *   hacía un VirtualQuery (una llamada al núcleo) en cada una. Arranca al cargarse la sala (g_ng_cargada no vuelve a 0),
 *   por eso la isla del principio andaba a 60 y todo lo de después no. ⇒ la respuesta se guarda mientras GetTickCount no
 *   cambie (~16 ms: un cuadro) y los dos punteros del juego sean los mismos: ~60 VirtualQuery por segundo en vez de
 *   decenas de miles. Un cuadro de atraso al cambiar de escena no se nota (la vista de la sala sólo se corrige en la sala). */
static int ng_en_sala(void)
{
    static BYTE *b = NULL, *g0 = NULL, *sala0 = NULL;
    static DWORD t0 = 0;
    static int r0 = 0;
    if (!b) b = (BYTE *)GetModuleHandleA(NULL);
    BYTE *g = *(BYTE **)(b + (0x9314CC - 0x400000));
    BYTE *sala = *(BYTE **)(b + (0x9314C0 - 0x400000));
    DWORD t = GetTickCount();
    if (g == g0 && sala == sala0 && t == t0) return r0;
    g0 = g; sala0 = sala; t0 = t;
    r0 = g && sala && fl_leible(g + 0xAFFC, 4) && *(BYTE **)(g + 0xAFFC) == sala;
    return r0;
}

static const float *ng_matriz(DWORD estado, const float *m)
{
    if (!g_ng_cargada || !m) return m;
    if (!ng_en_sala()) return m;                                   /* ★ 01-dic: en carrera (y el minichar) no se toca */
    if (estado == 2) {
        /* ★ 29-nov (2.ª vuelta, Eñeños: «al acercarse a la ventana pasa de una vista a otra, como si agachara la cabeza»):
         *   al llevar al personaje al fondo, la cámara de la charla además de avanzar se INCLINA. La sala se reconoce ahora
         *   por lo que no cambia: mira derecho (sin giro de costado: m[0], m[10] ≈ 1) y está ARRIBA del piso (la
         *   traslación y < −100: las vistas 2D de la interfaz tienen y = 0). Y pasado el fondo no se corrige sólo el lugar:
         *   se usa la VISTA DE SIEMPRE (el giro guardado de cuando la cámara estaba en su zona) en (x de ahora, la altura de
         *   siempre, el fondo). */
        if (m[13] < -100.0f && m[0] > 0.95f && m[10] > 0.8f) {
            const float *q = m;
            float c[3];
            for (int j = 0; j < 3; j++) c[j] = -(m[12] * m[j * 4 + 0] + m[13] * m[j * 4 + 1] + m[14] * m[j * 4 + 2]);
            /* ★ 29-nov (3.ª vuelta, Eñeños: «que sí se acerque como normalmente funciona su acercamiento, sin bajar hacia
             *   abajo»): la cámara AVANZA como la del juego (su x y su z), pero con la inclinación y la altura de siempre
             *   (las de cuando está en su zona de fábrica, z ≤ −804,5). Ya no se frena en el fondo. */
            if (c[2] <= -804.5f) {
                CopyMemory(g_ng_vista_normal, m, sizeof(g_ng_vista_normal));        /* la vista de siempre */
                g_ng_cam_y = c[1];
                g_ng_hay_normal = 1;
            } else if (g_ng_hay_normal) {
                const float *r = g_ng_vista_normal;
                float cc[3] = { c[0], g_ng_cam_y, g_ng_cam_zmax > -9000.0f && c[2] > g_ng_cam_zmax ? g_ng_cam_zmax : c[2] };
                CopyMemory(g_ng_vista_aj, r, sizeof(g_ng_vista_aj));
                for (int i = 0; i < 3; i++)
                    g_ng_vista_aj[12 + i] = -(cc[0] * r[0 * 4 + i] + cc[1] * r[1 * 4 + i] + cc[2] * r[2 * 4 + i]);
                q = g_ng_vista_aj;
            }
            CopyMemory(g_ng_vista, q, sizeof(g_ng_vista));
            g_ng_vista_t = GetTickCount();
            return q;
        }
    } else if (estado == 256) {
        CopyMemory(g_ng_mundo, m, sizeof(g_ng_mundo));                 /* ★ etapa 4: la del próximo dibujo */
    } else if (estado == 3 && m[11] > 0.5f && m[5] > 1.0f) {
        CopyMemory(g_ng_proy, m, sizeof(g_ng_proy));
    }
    return m;
}

static int ng_textura_lista(void *dev)
{
    if (g_ng_tex && dev == g_ng_dev) return 1;
    if (g_ng_fallo) return 0;
    void **vt = *(void ***)dev;
    g_ng_tex = NULL;
    g_ng_pool = g_dispositivo_es_ex ? 0 : 1;
    long hr = ((D_CREARTEX)vt[23])(dev, NG_TW, NG_TH, 1, g_ng_pool ? 0 : 0x200, 21 /* A8R8G8B8 */, (DWORD)g_ng_pool,
                                   &g_ng_tex, NULL);
    if (hr != 0 || !g_ng_tex) {
        apuntar("  [sala_navidad] ⛔ no pude crear la textura de los globos (hr=%08lX): sin globos", (unsigned long)hr);
        g_ng_fallo = 1;
        return 0;
    }
    g_ng_dev = dev;
    g_ng_firma = -1;
    return 1;
}

/* arma en la textura TODOS los globos que se ven ahora (la «firma» = cuáles: si no cambió, no se vuelve a pintar) */
/* ★ 30-nov 3.ª (Eñeños: «no está mal, pero está algo feíto y como baja res»): GDI dibuja las formas SIN suavizar (los
 *   bordes en serrucho) ⇒ cada globo se dibuja al TRIPLE en un lienzo aparte — el color en uno, la forma en blanco en
 *   otro (la «máscara») — y se achica promediando 3×3: el borde queda suave (alfa = cuánto de la forma cae en el píxel),
 *   el contorno más fino, y una sombrita abajo a la derecha (la máscara corrida, al 30 %). */
#define NG_SS 3
#define NG_SW 1200
#define NG_SH 720
static HDC    g_ng_sdc = NULL, g_ng_mdc = NULL;                  /* el color y la forma, ×3 */
static DWORD *g_ng_sg = NULL, *g_ng_mg = NULL;
static HFONT  g_ng_f3 = NULL, g_ng_fn3 = NULL, g_ng_fs3 = NULL;

static int ng_lienzos(void)
{
    if (g_ng_sdc) return 1;
    for (int k = 0; k < 2; k++) {
        BITMAPINFO bi;
        ZeroMemory(&bi, sizeof(bi));
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = NG_SW;
        bi.bmiHeader.biHeight = -NG_SH;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        HDC dc = CreateCompatibleDC(NULL);
        DWORD *px = NULL;
        HBITMAP bm = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&px, NULL, 0) : NULL;
        if (!dc || !bm || !px) return 0;
        SelectObject(dc, bm);
        SetBkMode(dc, TRANSPARENT);
        if (k) { g_ng_mdc = dc; g_ng_mg = px; } else { g_ng_sdc = dc; g_ng_sg = px; }
    }
    return 1;
}

/* la forma del globo (cuerpo redondeado + cola) en `dc`, en el lienzo ×3 */
static void ng_forma(HDC dc, int w3, int cuerpo3, int h3, int radio3, int cola3, int grosor, COLORREF borde, COLORREF relleno)
{
    int g = grosor / 2 + 1;
    HPEN lapiz = CreatePen(PS_SOLID, grosor, borde);
    HBRUSH fondo = CreateSolidBrush(relleno);
    HGDIOBJ pv = SelectObject(dc, lapiz), bv = SelectObject(dc, fondo);
    RoundRect(dc, g, g, w3 - g, cuerpo3 - g, radio3, radio3);
    POINT t[3] = { { w3 / 2 - cola3, cuerpo3 - g - grosor }, { w3 / 2 + cola3 / 2, cuerpo3 - g - grosor },
                   { w3 / 2 - cola3 / 3, h3 - g } };
    Polygon(dc, t, 3);
    HPEN tapa = CreatePen(PS_SOLID, grosor + 2, relleno);          /* borra el borde entre el cuerpo y la cola */
    SelectObject(dc, tapa);
    MoveToEx(dc, t[0].x + grosor, t[0].y - grosor / 2, NULL);
    LineTo(dc, t[1].x - grosor, t[1].y - grosor / 2);
    SelectObject(dc, pv);
    SelectObject(dc, bv);
    DeleteObject(lapiz); DeleteObject(fondo); DeleteObject(tapa);
}

/* achica el lienzo ×3 (w3 × h3) al globo final en g_ng_gdi (x, y), con alfa suave y la sombrita. -> ancho, alto */
static void ng_achicar(int x, int y, int w, int h)
{
    const int S = NG_SS, SOX = 4, SOY = 6;                        /* la sombra: 1,3 y 2 píxeles finales */
    int w3 = w * S, h3 = h * S;
    for (int j = 0; j < h + 2; j++)
        for (int i = 0; i < w + 2; i++) {
            if (x + i >= NG_TW || y + j >= NG_TH) continue;
            unsigned r = 0, gg = 0, b = 0, m = 0, sm = 0;
            for (int bb = 0; bb < S; bb++)
                for (int a = 0; a < S; a++) {
                    int u = i * S + a, v = j * S + bb;
                    if (u < w3 && v < h3) {
                        DWORD c = g_ng_sg[v * NG_SW + u];
                        r += (c >> 16) & 0xFF; gg += (c >> 8) & 0xFF; b += c & 0xFF;
                        m += g_ng_mg[v * NG_SW + u] & 0xFF;
                    }
                    int us = u - SOX, vs = v - SOY;
                    if (us >= 0 && vs >= 0 && us < w3 && vs < h3) sm += g_ng_mg[vs * NG_SW + us] & 0xFF;
                }
            const unsigned N = S * S;
            unsigned ma = m / N, sa = sm / N;
            unsigned A = ma + (sa * 77 / 255) * (255 - ma) / 255;   /* la sombra al 30 % */
            unsigned R = r / N, Gc = gg / N, B = b / N;
            if (R > A) R = A;
            if (Gc > A) Gc = A;
            if (B > A) B = A;
            g_ng_gdi[(y + j) * NG_TW + x + i] = (A << 24) | (R << 16) | (Gc << 8) | B;
        }
}

static int ng_pintar(const int *vivas, int n, int alto_pantalla)
{
    int letra = alto_pantalla / 46;
    if (letra < 13) letra = 13;
    if (letra > 24) letra = 24;
    int firma = letra;
    for (int i = 0; i < n; i++) firma = firma * 31 + vivas[i] + 1;
    firma = firma * 31 + g_ng_puntos[0].npc;                       /* (los puntitos: de qué NPC son) */
    if (firma == g_ng_firma) return 1;
    if (!g_ng_dc) {
        BITMAPINFO bi;
        ZeroMemory(&bi, sizeof(bi));
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = NG_TW;
        bi.bmiHeader.biHeight = -NG_TH;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        g_ng_dc = CreateCompatibleDC(NULL);
        HBITMAP bm = CreateDIBSection(g_ng_dc, &bi, DIB_RGB_COLORS, (void **)&g_ng_gdi, NULL, 0);
        if (!g_ng_dc || !bm || !g_ng_gdi) { g_ng_fallo = 1; return 0; }
        SelectObject(g_ng_dc, bm);
        SetBkMode(g_ng_dc, TRANSPARENT);
    }
    if (letra != g_ng_alto_letra) {
        if (g_ng_f) DeleteObject(g_ng_f);
        if (g_ng_fn) DeleteObject(g_ng_fn);
        g_ng_f = CreateFontW(-letra, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
        g_ng_fn = CreateFontW(-(letra * 4 / 5), 0, 0, 0, FW_HEAVY, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
        /* ★ 30-nov (Eñeños: «como en Animal Crossing, cambiar el texto por símbolos»): los globos de la obra son
         *   SÍMBOLOS (♪ ♥ ★ ! ? …): globo chico y redondo, sin el nombre, el símbolo grande y del color del NPC.
         *   Segoe UI Symbol los trae todos (Tahoma no tiene ♥). */
        if (g_ng_fs) DeleteObject(g_ng_fs);
        g_ng_fs = CreateFontW(-(letra * 3 / 2), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                              L"Segoe UI Symbol");
        if (g_ng_f3) DeleteObject(g_ng_f3);
        if (g_ng_fn3) DeleteObject(g_ng_fn3);
        if (g_ng_fs3) DeleteObject(g_ng_fs3);                      /* ★ las mismas, ×3 (para el lienzo grande) */
        g_ng_f3 = CreateFontW(-letra * NG_SS, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
        g_ng_fn3 = CreateFontW(-(letra * 4 / 5) * NG_SS, 0, 0, 0, FW_HEAVY, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0,
                               L"Tahoma");
        g_ng_fs3 = CreateFontW(-(letra * 3 / 2) * NG_SS, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY,
                               0, L"Segoe UI Symbol");
        g_ng_alto_letra = letra;
    }
    ZeroMemory(g_ng_gdi, NG_TW * NG_TH * 4);
    ZeroMemory(g_ng_caja, sizeof(g_ng_caja));
    int cx = 2, cy = 2, fila = 0;
    for (int i = 0; i < n; i++) {
        const NG_FRASE_T *f = ng_frase(vivas[i]);
        int simbolo = ng_es_simbolo(f->txt);                       /* ★ símbolos: globo chico, sin nombre */
        RECT r = { 0, 0, letra * 13, 0 };
        int puntos = vivas[i] >= NG_NFRASES;                       /* (los puntitos: el ancho de los TRES, fijo) */
        SelectObject(g_ng_dc, simbolo ? g_ng_fs : g_ng_f);
        DrawTextW(g_ng_dc, puntos ? g_ng_puntos[NG_NPUNTOS - 1].txt : f->txt, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_CENTER);
        int ancho_txt = r.right - r.left;
        int pad = simbolo ? letra / 3 : letra / 2, nombre_h = simbolo ? 0 : letra * 4 / 5 + 2, cola = letra * 2 / 3;
        int w = (r.right - r.left) + pad * 2, h = (r.bottom - r.top) + pad * 2 + nombre_h + cola;
        if (w < (simbolo ? letra * 5 / 2 : letra * 5)) w = simbolo ? letra * 5 / 2 : letra * 5;
        if (cx + w + 4 > NG_TW) { cx = 2; cy += fila + 4; fila = 0; }
        if (cy + h + 4 > NG_TH) break;
        int x = cx, y = cy, cuerpo_h = h - cola;
        const int S = NG_SS;
        int w3 = w * S, h3 = h * S, c3 = cuerpo_h * S;
        if (!ng_lienzos() || w3 + 8 > NG_SW || h3 + 8 > NG_SH) continue;
        for (int v = 0; v < h3 + 8; v++) {                         /* (sólo lo que usa este globo) */
            ZeroMemory(g_ng_sg + v * NG_SW, (w3 + 8) * 4);
            ZeroMemory(g_ng_mg + v * NG_SW, (w3 + 8) * 4);
        }
        int radio3 = (simbolo ? cuerpo_h : letra) * S, cola3 = cola * S, grosor = 5;
        ng_forma(g_ng_sdc, w3, c3, h3, radio3, cola3, grosor, RGB(128, 92, 64), RGB(255, 253, 246));
        ng_forma(g_ng_mdc, w3, c3, h3, radio3, cola3, grosor, RGB(255, 255, 255), RGB(255, 255, 255));
        if (simbolo) {
            SelectObject(g_ng_sdc, g_ng_fs3);
            SetTextColor(g_ng_sdc, NG_NPC[f->npc].color);
            RECT rs = { 0, 0, w3, c3 };
            if (puntos) rs.left = (w3 - ancho_txt * S) / 2;        /* (se llenan de izquierda a derecha) */
            DrawTextW(g_ng_sdc, f->txt, -1, &rs, (puntos ? DT_LEFT : DT_CENTER) | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else {
            wchar_t nom[16];
            MultiByteToWideChar(CP_ACP, 0, NG_NPC[f->npc].nombre, -1, nom, 16);
            SelectObject(g_ng_sdc, g_ng_fn3);
            SetTextColor(g_ng_sdc, NG_NPC[f->npc].color);
            RECT rn = { pad * S, pad / 2 * S, w3 - pad * S, (pad / 2 + nombre_h) * S };
            DrawTextW(g_ng_sdc, nom, -1, &rn, DT_CENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(g_ng_sdc, g_ng_f3);
            SetTextColor(g_ng_sdc, RGB(50, 35, 25));
            RECT rt = { pad * S, (pad / 2 + nombre_h) * S, w3 - pad * S, c3 - pad / 2 * S };
            DrawTextW(g_ng_sdc, f->txt, -1, &rt, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        }
        GdiFlush();
        ng_achicar(x, y, w, h);
        g_ng_caja[vivas[i]][0] = x; g_ng_caja[vivas[i]][1] = y; g_ng_caja[vivas[i]][2] = w + 2; g_ng_caja[vivas[i]][3] = h + 2;
        cx += w + 6;
        if (h + 2 > fila) fila = h + 2;
    }
    void **vt = *(void ***)g_ng_tex;
    CALC_BLOQUEO b;
    if (((T_BLOQUEAR)vt[19])(g_ng_tex, 0, &b, NULL, g_ng_pool ? 0 : 0x2000) != 0) return 0;
    for (int y = 0; y < NG_TH; y++) CopyMemory((BYTE *)b.pBits + y * b.Pitch, g_ng_gdi + y * NG_TW, NG_TW * 4);
    ((T_SOLTAR)vt[20])(g_ng_tex, 0);
    g_ng_firma = firma;
    return 1;
}

/* el punto del mundo en la pantalla (fila-vector: p · VISTA · PROYECCIÓN). 0 si queda detrás de la cámara */
static int ng_proyectar(float x, float y, float z, int vw, int vh, float *sx, float *sy)
{
    const float *v = g_ng_vista, *p = g_ng_proy;
    float ex = x * v[0] + y * v[4] + z * v[8] + v[12];
    float ey = x * v[1] + y * v[5] + z * v[9] + v[13];
    float ez = x * v[2] + y * v[6] + z * v[10] + v[14];
    float cxp = ex * p[0] + ey * p[4] + ez * p[8] + p[12];
    float cyp = ex * p[1] + ey * p[5] + ez * p[9] + p[13];
    float cw = ex * p[3] + ey * p[7] + ez * p[11] + p[15];
    if (cw < 1.0f) return 0;
    *sx = (cxp / cw * 0.5f + 0.5f) * (float)vw;
    *sy = (0.5f - cyp / cw * 0.5f) * (float)vh;
    return 1;
}

/* lo llama fx_present, antes del Present real */
static void ng_present(void *dev)
{
    if (g_ng_activo < 0) ng_leer_ini();
    ng_ui_cuadro();                                                       /* ★ 01-dic: las figuritas 2D, por cuadro */
    if (!g_ng_activo || !g_ng_cargada || !dev || g_ng_fallo) return;
    DWORD ahora = GetTickCount();
    if (!g_ng_vista_t || ahora - g_ng_vista_t > 150) return;             /* este cuadro no es la sala */
    if (!g_ng_visto_t || ahora - g_ng_visto_t > 1500) {
        g_ng_t0 = ahora;                                                  /* recién entró: la obra empieza */
        apuntar("  [sala_navidad] la sala de Navidad a la vista: la obra empieza");
    }
    g_ng_visto_t = ahora;
    {                                                                     /* ★ el hover y su cursor */
        int k = -1;
        if (g_ng_mx >= 0.0f && g_ng_vw && !(g_nr_npc >= 0 && !g_nr_fin) && !ng_ui_bajo(g_ng_mx, g_ng_my))
            k = ng_npc_bajo(g_ng_mx, g_ng_my, g_ng_vw, g_ng_vh);
        if (k != g_ng_hover && k >= 0) apuntar("  [sala_navidad] el mouse sobre %s: sus puntitos", NG_NPC[k].nombre);
        g_ng_hover = k;                                           /* (★ 2.ª: sin brillo ni cursor: los puntitos) */
    }
    int t = (int)((ahora - g_ng_t0) % NG_OBRA);
    if (g_ng_obra_ms >= 0.0f && ahora - g_ng_obra_t < 1000)        /* ★ el reloj de la sala manda */
        t = (int)((DWORD)g_ng_obra_ms + (ahora - g_ng_obra_t)) % NG_OBRA;
    int vivas[NG_NTODAS], n = 0, ocupado = 0;
    for (int i = 0; i < NG_NFRASES; i++)
        if (t >= NG_FRASES[i].desde && t < NG_FRASES[i].hasta && NG_FRASES[i].npc != g_nr_npc) {
            vivas[n++] = i;
            if (NG_FRASES[i].npc == g_ng_hover) ocupado = 1;
        }
    if (g_ng_hover >= 0 && !ocupado) {                             /* ★ los puntitos del NPC bajo el mouse */
        int k = (int)((ahora / 380) % NG_NPUNTOS);
        for (int j = 0; j < NG_NPUNTOS; j++) g_ng_puntos[j].npc = g_ng_hover;
        vivas[n++] = NG_NFRASES + k;
    }
    void **vt = *(void ***)dev;
    DWORD vp[6] = { 0 };
    ((FX_GETVP_F)vt[FX_GETVIEWPORT])(dev, vp);
    int vw = (int)vp[2], vh = (int)vp[3];
    if (vw < 200 || vh < 150) return;
    g_ng_vw = vw; g_ng_vh = vh;
    if (!n && g_nr_npc < 0) return;
    if (!ng_textura_lista(dev)) return;
    if (n && !ng_pintar(vivas, n, vh)) n = 0;
    if (((FX_ESCENA_F)vt[FX_BEGINSCENE])(dev) != 0) return;
    for (int i = 0; i < n; i++) {
        const NG_FRASE_T *f = ng_frase(vivas[i]);
        const int *c = g_ng_caja[vivas[i]];
        float sx, sy;
        float nx, nz;
        ng_donde(f->npc, &nx, &nz);
        if (!c[2] || !ng_proyectar(nx, NG_NPC[f->npc].y, nz, vw, vh, &sx, &sy)) continue;
        int dentro = t - f->desde, falta = f->hasta - t;
        int a = dentro < 250 ? dentro * 255 / 250 : (falta < 250 ? falta * 255 / 250 : 255);
        if (vivas[i] >= NG_NFRASES) a = 255;                       /* (los puntitos: enteros) */
        if (a < 0) a = 0;
        if (a > 255) a = 255;
        int x = (int)sx - c[2] / 2, y = (int)sy - c[3];
        if (x < 4) x = 4;
        if (x + c[2] > vw - 4) x = vw - 4 - c[2];
        if (y < 4) y = 4;
        g_pb_quad_color = ((DWORD)a << 24) | ((DWORD)a << 16) | ((DWORD)a << 8) | (DWORD)a;   /* premultiplicado */
        /* pb_quad_tam toma la textura desde (0,0): el globo es un PEDAZO de ella ⇒ se le pasan los vértices ya armados */
        {
            struct { float x, y, z, w; DWORD col; float u, v; } q[4];
            float x0 = (float)x - 0.5f, y0 = (float)y - 0.5f, x1 = x0 + c[2], y1 = y0 + c[3];
            float u0 = (float)c[0] / NG_TW, v0 = (float)c[1] / NG_TH, u1 = (float)(c[0] + c[2]) / NG_TW, v1 = (float)(c[1] + c[3]) / NG_TH;
            float px[4][4] = { { x0, y0, u0, v0 }, { x1, y0, u1, v0 }, { x0, y1, u0, v1 }, { x1, y1, u1, v1 } };
            for (int k = 0; k < 4; k++) {
                q[k].x = px[k][0]; q[k].y = px[k][1]; q[k].z = 0; q[k].w = 1;
                q[k].col = g_pb_quad_color; q[k].u = px[k][2]; q[k].v = px[k][3];
            }
            g_pb_quad_q = q;
            pb_quad_tam(dev, g_ng_tex, x, y, c[2], c[3], NG_TW, NG_TH);
            g_pb_quad_q = NULL;
        }
        g_ng_dibujos++;
    }
    g_pb_quad_color = 0xFFFFFFFF;
    nd_present(dev, vw, vh);                                     /* ★ etapa 4: el diálogo abierto */
    ((FX_ESCENA_F)vt[FX_ENDSCENE])(dev);
}

/* ═══ LA ZONA CAMINABLE de la charla, más honda (★ 29-nov, Eñeños: «que el jugador logre moverse más libremente, hasta
 *   la par de un NPC») ═══════════════════════════════════════════════════════════════════════════════════════════
 *   MEDIDO (sonda de sólo lectura en el juego vivo, _trabajo/sala_navidad/zona_caminable.md del repo privado): la caja
 *   de la charla vive en cRoom+0x88..0x94 (cRoom = [0x9314C0]): x −2100…+2100, z −330…+198. La escribe 0x59AB80 al
 *   armar la sala, con cuatro fld; el de z máx es `0x59AC8E: D9 05 F8 22 88 00` (fld [0x8822F8] = 198). ⛔ La
 *   constante 0x8822F8 la lee TAMBIÉN club_multi (0x58C5A4): no se toca; se cambia sólo el OPERANDO de ese fld, que es
 *   de la charla, para que lea nuestro float. Lectores de la caja: el paso de cada personaje (0x58C430, no deja dar
 *   el paso) y el FF23 que llega de otro (0x58BE60, recorta) — los dos son lo que se quiere ampliar.
 *   Sólo si el cliente tiene la sala de Navidad (su pak junto al exe). ⚠ Un cliente SIN esta dll recorta a z = 198 al
 *   que camine más al fondo (lo ve pegado al borde). [sala_navidad] fondo=820 (0 = no tocar). */
static float g_ng_zmax = 820.0f;
/* ★ 29-nov (Eñeños: «de este punto no puedo ir más hacia la izquierda … quitarle un poco al límite derecho para que el
 *   izquierdo pueda caminar un poco más»): la x de la caja (de fábrica −2100…+2100) se corre a la izquierda. Los dos fld
 *   (0x59AC6A x mín, 0x59AC76 x máx: un solo lector cada constante, zona_caminable.md) leen nuestros floats.
 *   [sala_navidad] izquierda=-2750 derecha=1550. Se comprueba que cada operando apunte a un float que valga ∓2100. */
static float g_ng_xmin = -2750.0f, g_ng_xmax = 1550.0f;

static void ng_operando(BYTE *base, DWORD sitio, float vale, float *nuevo, const char *que)
{
    BYTE *s = base + (sitio - 0x400000);
    if (IsBadReadPtr(s, 6) || s[0] != 0xD9 || s[1] != 0x05) {
        apuntar("  [sala_navidad] ⚠ %s: no es el fld esperado en %08lX: no lo toco", que, (unsigned long)sitio);
        return;
    }
    float *viejo = *(float **)(s + 2);
    if (IsBadReadPtr(viejo, 4) || *viejo != vale) {
        apuntar("  [sala_navidad] ⚠ %s: el fld de %08lX no lee %d: no lo toco", que, (unsigned long)sitio, (int)vale);
        return;
    }
    DWORD v = 0;
    VirtualProtect(s + 2, 4, PAGE_EXECUTE_READWRITE, &v);
    *(DWORD *)(s + 2) = (DWORD)nuevo;
    VirtualProtect(s + 2, 4, v, &v);
    FlushInstructionCache(GetCurrentProcess(), s, 6);
    apuntar("  [sala_navidad] %s de la charla: %d (de fábrica %d)", que, (int)*nuevo, (int)vale);
}

/* ★ 30-nov (Eñeños: «que la sala de jugar también sea como la sala de charla, con el mismo espacio para moverse» → eligió
 *   «todo: escena + espacio»): cRoom::LoadStage (0x59AB80) elige la escena con dos centinelas — si cRoom+0x9580 dice
 *   CHARLA carga club_chatting.md9/.ani y escribe la caja de la charla en línea (los fld de arriba); si no, club_multi o
 *   club_single con su propia caja (0x58C580 / 0x58C5C0: x ±1600). El salto que separa las dos ramas es
 *   `0x59AC0B: 0F 84 94 00 00 00` (je → 0x59ACA5, «no es charla»). Con ese je en NOP, TODA sala que no sea el círculo
 *   ni «mi sala» arma la escena de la charla (= la sala de Navidad, que pisa club_chatting) y su caja ampliada. El
 *   centinela no se toca: el resto del juego sigue sabiendo que es una sala de carrera (botones, listo, mapa).
 *   [sala_navidad] jugar=1 (0 = la sala de jugar de fábrica). */
static void ng_sala_jugar(BYTE *base, const char *ini)
{
    if (!GetPrivateProfileIntA("sala_navidad", "jugar", 1, ini)) {
        apuntar("  [sala_navidad] la sala de jugar queda de fábrica ([sala_navidad] jugar=0)");
        return;
    }
    static const BYTE JE[6] = { 0x0F, 0x84, 0x94, 0x00, 0x00, 0x00 };
    BYTE *s = base + (0x59AC0B - 0x400000);
    if (IsBadReadPtr(s, 6) || memcmp(s, JE, 6) != 0) {
        apuntar("  [sala_navidad] ⚠ el salto de la escena de la sala (0x59AC0B) no es el esperado: la sala de jugar queda "
                "de fábrica");
        return;
    }
    DWORD v = 0;
    VirtualProtect(s, 6, PAGE_EXECUTE_READWRITE, &v);
    memset(s, 0x90, 6);
    VirtualProtect(s, 6, v, &v);
    FlushInstructionCache(GetCurrentProcess(), s, 6);
    apuntar("  [sala_navidad] la sala de jugar arma la escena y la zona de la charla (la sala de Navidad)");
}

/* ★ 01-dic (Eñeños: «al dar en OK se activa el NPC de atrás… ocurre lo mismo en el picker de música»): el clic en un
 *   NPC no miraba si encima había interfaz del juego. Ahora el clic es del JUEGO si cae sobre cualquier figurita 2D que
 *   el juego dibujó en el último cuadro (ventanas, botones, barras), o si hay un cartel modal encima.
 *   MEDIDO (Frida, _trabajo/sala_navidad/medir_ventana/): TODAS las figuritas del HUD pasan por c2DImage::Draw
 *   (0x64EE40), que copia la entrada de 0x50 B a la cola de [0x93149C] con `call 0x554D30` en 0x64EF08. La entrada:
 *   +8 x · +0xC y · +0x10 z · +0x14 ancho · +0x18 alto (floats, en píxeles de pantalla). Con la ventana de pista abierta:
 *   (96,92) 508×426 y (600,92) 121×426 en z 0.32; el HUD de la sala va en 0.6/0.9; en el medio de la sala, sin ventanas,
 *   no hay ninguna. Se engancha esa llamada (no 0x554D30: ahí engancha el diagnóstico de top5.c).
 *   El cartel modal («Ha recibido…», los OK): [[0x9314B4]+0x18] != 0 (0x413970, el mismo que mira el juego, 0x4D01BB). */
#define NG_UI_MAX 1024
static float g_ng_ui[2][NG_UI_MAX][4];          /* x0, y0, x1, y1 de cada figurita: [cuadro en curso] y [el anterior] */
static int   g_ng_ui_n[2], g_ng_ui_cur = 0;
static BYTE *g_ng_base = NULL;
typedef void (TCK *F_NG_ENCOLAR)(void *cola, void *ent);
static F_NG_ENCOLAR g_ng_encolar_real = NULL;

static void TCK ng_encolar(void *cola, void *ent)
{
    if (g_ng_cargada && ent) {
        const float *e = (const float *)((BYTE *)ent + 8);
        float x = e[0], y = e[1], w = e[3], h = e[4];
        int n = g_ng_ui_n[g_ng_ui_cur];
        if (w >= 8.0f && h >= 8.0f && w < 4096.0f && h < 4096.0f && n < NG_UI_MAX) {
            float *r = g_ng_ui[g_ng_ui_cur][n];
            r[0] = x; r[1] = y; r[2] = x + w; r[3] = y + h;
            g_ng_ui_n[g_ng_ui_cur] = n + 1;
        }
    }
    g_ng_encolar_real(cola, ent);
}

/* lo llama ng_present: empieza un cuadro nuevo (el que terminó queda para el clic) */
static void ng_ui_cuadro(void)
{
    g_ng_ui_cur ^= 1;
    g_ng_ui_n[g_ng_ui_cur] = 0;
}

/* ¿(mx, my) cae sobre interfaz del juego? (en píxeles del backbuffer, que son los de la interfaz) */
static int ng_ui_bajo(float mx, float my)
{
    if (g_ng_base) {
        BYTE *m = *(BYTE **)(g_ng_base + (0x9314B4 - 0x400000));
        if (m && fl_leible(m + 0x18, 4) && *(DWORD *)(m + 0x18)) return 1;       /* un cartel modal encima */
    }
    if (!g_ng_encolar_real) return 0;
    int o = g_ng_ui_cur ^ 1;
    for (int i = 0; i < g_ng_ui_n[o]; i++) {
        const float *r = g_ng_ui[o][i];
        if (mx >= r[0] && mx < r[2] && my >= r[1] && my < r[3]) return 1;
    }
    return 0;
}

static void ng_ui_enganchar(BYTE *base)
{
    g_ng_base = base;
    BYTE *s = base + (0x64EF08 - 0x400000);
    DWORD destino = (DWORD)base + (0x554D30 - 0x400000);
    if (IsBadReadPtr(s, 5) || s[0] != 0xE8 || (DWORD)(s + 5) + *(DWORD *)(s + 1) != destino) {
        apuntar("  [sala_navidad] ⚠ la llamada de c2DImage::Draw (0x64EF08) no es la esperada: el clic en los NPC no mira "
                "la interfaz");
        return;
    }
    g_ng_encolar_real = (F_NG_ENCOLAR)destino;
    DWORD v = 0;
    VirtualProtect(s, 5, PAGE_EXECUTE_READWRITE, &v);
    *(DWORD *)(s + 1) = (DWORD)ng_encolar - (DWORD)(s + 5);
    VirtualProtect(s, 5, v, &v);
    FlushInstructionCache(GetCurrentProcess(), s, 5);
    apuntar("  [sala_navidad] el clic en los NPC respeta la interfaz del juego (0x64EF08 enganchado)");
}

static void ng_zona_iniciar(void)
{
    char ini[MAX_PATH], pak[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    lstrcpyA(pak, g_carpeta);
    lstrcatA(pak, "rnr_ui_bg_sala_zz_navidad.pak");
    int fondo = GetPrivateProfileIntA("sala_navidad", "fondo", 820, ini);
    if (fondo <= 198) { apuntar("  [sala_navidad] zona caminable de fábrica ([sala_navidad] fondo=%d)", fondo); return; }
    if (GetFileAttributesA(pak) == INVALID_FILE_ATTRIBUTES) {
        apuntar("  [sala_navidad] sin la sala de Navidad en el cliente: la zona caminable queda de fábrica");
        return;
    }
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    BYTE *s = base + (0x59AC8E - 0x400000);
    DWORD esperado = (DWORD)base + (0x8822F8 - 0x400000);
    if (IsBadReadPtr(s, 6) || s[0] != 0xD9 || s[1] != 0x05 || *(DWORD *)(s + 2) != esperado) {
        apuntar("  [sala_navidad] ⚠ el fld de la zona de la charla no es el esperado (%02X %02X %08lX): no lo toco",
                s[0], s[1], (unsigned long)*(DWORD *)(s + 2));
        return;
    }
    g_ng_zmax = (float)fondo;
    DWORD viejo = 0;
    VirtualProtect(s + 2, 4, PAGE_EXECUTE_READWRITE, &viejo);
    *(DWORD *)(s + 2) = (DWORD)&g_ng_zmax;
    VirtualProtect(s + 2, 4, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, 6);
    apuntar("  [sala_navidad] zona caminable de la charla: hasta z = %d (de fábrica 198)", fondo);
    g_ng_xmin = (float)(int)GetPrivateProfileIntA("sala_navidad", "izquierda", -2750, ini);
    g_ng_xmax = (float)(int)GetPrivateProfileIntA("sala_navidad", "derecha", 1550, ini);
    ng_operando(base, 0x59AC6A, -2100.0f, &g_ng_xmin, "borde izquierdo");
    ng_operando(base, 0x59AC76, 2100.0f, &g_ng_xmax, "borde derecho");
    ng_sala_jugar(base, ini);
    ng_ui_enganchar(base);
}

/* ═══ ★ ETAPA 4 · EL CLIC: el NPC se gira, saluda, se queda mirándote mientras lees su diálogo y te da un regalo ═══
 *   Eñeños: *«como saludar "gesto" al hacerles clic, con fade fluidez … o hasta podrían "dar un regalo" luego de
 *   terminar de hacerles clic "leer sus diálogos"»*.
 *   · LA REACCIÓN: MEDIDO el 29-nov — en la charla el juego dibuja cada pieza de cada NPC con un DrawIndexedPrimitive
 *     propio y pone su WORLD justo antes (fx_settr → ng_matriz guarda la última). En ng_antes_dip, si el dibujo es una
 *     pieza del NPC que reacciona (reconocida por (vértices, triángulos): sala_navidad.py los hace ÚNICOS por NPC, y
 *     el WORLD tiene que caer a < 300 de su lugar), se pone NUESTRA matriz (npc_reaccion_datos.h: saludo + espera,
 *     mirando a la cámara) mezclada con la del juego: entra en 0,35 s y sale en 0,4 s al cerrar el diálogo.
 *     ng_despues_dip devuelve la del juego. Sólo en ESTE cliente: los demás siguen viendo la obra.
 *   · EL DIÁLOGO: un panel abajo, al centro; cada clic pasa de página (el clic no le llega al juego); Esc lo cierra.
 *   · EL REGALO: al cerrar la última página, «R2NPC regalo <npc>» por el FF59 (la cola del antitrampa, at_encolar). El
 *     server decide (uno por día y por personaje) y acredita. */
typedef struct { int npc; const wchar_t *pag[4]; } NG_DIALOGO_T;
static const NG_DIALOGO_T NG_DIALOGOS[NG_NNPC] = {
    { NG_SILVER, { L"¡Hola! Pasá, pasá, que afuera está helando.",
                   L"Acá cerca del fuego se está de maravilla. Traje leña para toda la noche.",
                   L"¿Ya viste el árbol? Lo armaron entre todos.",
                   L"Esto es para vos. ¡Feliz Navidad!" } },
    { NG_KING,   { L"¡Jo, jo, jo! ¿Me reconociste con este traje?",
                   L"Estamos terminando de decorar el árbol. Falta una estrella más brillante… ¡ah, no, ya está!",
                   L"Si escuchás cascabeles afuera, no es casualidad.",
                   L"Tomá, uno de mis regalos. ¡No lo abras antes de tiempo! (Bueno, sí.)" } },
    { NG_MARIE,  { L"¡Hola! ¿Te gustan las campanitas? Las colgamos recién.",
                   L"Cada vez que suenan, alguien en la sala sonríe. Probá.",
                   L"Gracias por pasar a vernos.",
                   L"¡Te guardé esto! Feliz Navidad." } },
    { NG_NAREE,  { L"Shh… mirá cómo cae la nieve.",
                   L"Me gusta quedarme acá en la ventana. Todo se ve tranquilo.",
                   L"¿Querés mirar un ratito conmigo?",
                   L"Tomá, para que te acuerdes de esta noche." } },
    { NG_LINDSEY, { L"¡Hola! Estamos decorando el árbol, ¿nos ayudás?",
                   L"Los adornos están en el baúl. Uno por uno, con paciencia.",
                   L"Aunque alguien los sigue guardando… ¿lo viste?",
                   L"Tomá, este es para vos. ¡Felices fiestas!" } },
    { NG_SUE,    { L"¿Viste qué lindo está quedando?",
                   L"Yo cuelgo los de abajo, Lindsey los de arriba.",
                   L"Si los volvemos a colgar todos, ¿cuenta doble?",
                   L"¡Te toca un regalito! Feliz Navidad." } },
    { NG_MAYORDOMO, { L"Buenas noches. Bienvenido a la casita de dulces.",
                   L"El chocolate está a punto: con malvaviscos, como les gusta a las señoritas.",
                   L"Si necesita algo, no dude en llamarme. Para eso estoy.",
                   L"Permítame obsequiarle esto. Feliz Navidad." } },
};
#define NG_NPAG 4
/* ★ 30-nov (Eñeños: «que el diálogo de premio no se repita si el premio fue reclamado: "vuelve más tarde por otro
 *   regalo"… los premios se darán cada 3 horas»): la dll anota CUÁNDO le dio cada NPC su regalo a este personaje
 *   (npc_regalos.ini, al lado de la dll: «<usn>_<npc> = hora unix»). Si no pasaron 3 h, la última página es la de
 *   «volvé más tarde» (con lo que falta) y no se le pide nada al server. El server (npc_regalo.py) decide igual con la
 *   misma regla: la dll sólo evita prometer un regalo que no va a llegar. */
#define NG_REGALO_CADA 3600               /* ★ Eñeños: «mejor que sea cada hora» */
static const wchar_t *const NG_VOLVE[NG_NNPC] = {      /* (★ sin la hora: Eñeños «sólo un "vuelva más tarde"») */
    L"Ya te di tu regalo. Volvé más tarde y te tengo otro.",
    L"¡Jo, jo! Ya te llevaste uno… Volvé más tarde, que el trineo se recarga.",
    L"¡Ya te di tu regalito! Volvé más tarde y te guardo otro.",
    L"Ya tenés el tuyo… Volvé más tarde, ¿sí?",
    L"¡Ya te tocó! Volvé más tarde por otro.",
    L"Ya te di uno… ¡volvé más tarde por otro regalito!",
    L"Ya recibió su obsequio. Vuelva más tarde, por favor: tendré otro preparado.",
};
static int g_nr_falta = 0;
/* ★ (Eñeños: «el cartel de premio es difícil darle en aceptar, ya que choca con el NPC»): el cartel «Ha recibido …» del
 *   juego sale en el medio de la pantalla, encima del NPC. Desde que se pide el regalo y hasta 60 s (o hasta el primer
 *   clic en el medio), un clic en el medio de la pantalla es del CARTEL: no abre un NPC. */
static DWORD g_ng_cartel_t = 0;                       /* segundos que faltan para el próximo regalo del NPC abierto (0 = ya) */
static wchar_t g_nr_volve[200];

static DWORD ng_usn(void)
{
    BYTE *u = *(BYTE **)FLV(0x9314E0);
    return u && fl_leible(u + 0x7C, 4) ? *(DWORD *)(u + 0x7C) : 0;
}

static void ng_regalo_clave(int k, char *ini, char *clave)
{
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "npc_regalos.ini");
    wsprintfA(clave, "%lu_%s", (unsigned long)ng_usn(), NR_NPCS[k].nombre);
}

/* segundos que faltan para que el NPC k le dé otro regalo a este personaje (0 = ya puede) */
static int ng_regalo_falta(int k)
{
    char ini[MAX_PATH], clave[64], v[32];
    ng_regalo_clave(k, ini, clave);
    GetPrivateProfileStringA("regalos", clave, "0", v, sizeof(v), ini);
    unsigned long antes = 0;
    for (const char *p = v; *p >= '0' && *p <= '9'; p++) antes = antes * 10 + (unsigned long)(*p - '0');
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    unsigned long long t = (((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime) / 10000000ULL - 11644473600ULL;
    long long falta = (long long)antes + NG_REGALO_CADA - (long long)t;
    return falta > 0 ? (int)falta : 0;
}

static void ng_regalo_anotar(int k)
{
    char ini[MAX_PATH], clave[64], v[32];
    ng_regalo_clave(k, ini, clave);
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    unsigned long long t = (((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime) / 10000000ULL - 11644473600ULL;
    wsprintfA(v, "%lu", (unsigned long)t);
    WritePrivateProfileStringA("regalos", clave, v, ini);
}

/* «2 h 15 min» / «45 min» */
static void ng_tiempo(int s, wchar_t *out)
{
    int m = (s + 59) / 60, h = m / 60;
    m %= 60;
    if (h && m) wsprintfW(out, L"%d h %d min", h, m);
    else if (h) wsprintfW(out, L"%d h", h);
    else wsprintfW(out, L"%d min", m ? m : 1);
}
static int    g_nr_npc = -1, g_nr_pag = 0, g_nr_puesta = 0;
static DWORD  g_nr_t0 = 0, g_nr_fin = 0;
/* ★ 30-nov (Eñeños: «cuando están de espaldas y se dan vuelta al hacerles clic es muy brusco y el modelo se deforma»):
 *   antes la reacción MEZCLABA número a número la matriz del juego con la del saludo (que mira a la cámara) en 0,35 s:
 *   con un giro de 180° la mezcla pasa por matrices aplastadas (las deformidades). Ahora son DOS cosas separadas:
 *   (1) el cuerpo entero GIRA de verdad alrededor de su eje vertical (por la cadera), suave (arranca y frena), en un
 *   tiempo que crece con el ángulo (0,30 s + 0,45 s por cada 180°); (2) recién cuando ya casi mira a la cámara, la POSE
 *   pasa a la del saludo (la mezcla ahora es chica: las dos miran para el mismo lado). Al cerrar, al revés. */
static float  g_nr_delta = 0.0f, g_nr_giro_s = 0.3f;     /* cuánto gira (rad) y en cuánto tiempo (s) */
static float nr_suave(float x) { if (x <= 0) return 0; if (x >= 1) return 1; return x * x * (3.0f - 2.0f * x); }
static void  *g_nd_tex = NULL, *g_nd_dev = NULL;
static int    g_nd_firma = -1, g_nd_fallo = 0;
static HDC    g_nd_dc = NULL;
static DWORD *g_nd_gdi = NULL;
#define ND_TW 1024
#define ND_TH 256

static void nr_matriz(const NR_NPC_T *N, int pieza, float *out, float *peso)
{
    DWORD ahora = GetTickCount();
    float t = (float)(ahora - g_nr_t0) / 1000.0f * (float)NR_HZ;
    float f;
    int total = N->n_saludo + N->n_espera;
    if (t < (float)(N->n_saludo - 1)) f = t;
    else {
        f = t - (float)(N->n_saludo - 1);
        while (f >= (float)N->n_espera) f -= (float)N->n_espera;
        f += (float)N->n_saludo;
    }
    int i0 = (int)f, i1 = i0 + 1;
    float a = f - (float)i0;
    if (i1 >= total) i1 = N->n_saludo;                       /* la espera es un bucle */
    if (i0 >= total) i0 = total - 1;
    const float *m0 = N->m + ((size_t)i0 * N->piezas + pieza) * 16, *m1 = N->m + ((size_t)i1 * N->piezas + pieza) * 16;
    for (int k = 0; k < 16; k++) out[k] = m0[k] + (m1[k] - m0[k]) * a;
    float w = (float)(ahora - g_nr_t0) / 350.0f;
    if (w > 1) w = 1;
    if (g_nr_fin) {
        float s = 1.0f - (float)(ahora - g_nr_fin) / 400.0f;
        if (s < w) w = s;
    }
    *peso = w < 0 ? 0 : w;
}

/* lo llama fx_d82 antes de cada DrawIndexedPrimitive. 1 = puso su matriz (ng_despues_dip la devuelve) */
static int ng_antes_dip(void *dev, UINT nv, UINT pc)
{
    g_nr_puesta = 0;
    if (!g_ng_cargada) return 0;
    if (nv == 3 && pc == 2) {                                     /* el reloj de la obra */
        float l = __builtin_sqrtf(g_ng_mundo[0] * g_ng_mundo[0] + g_ng_mundo[1] * g_ng_mundo[1] + g_ng_mundo[2] * g_ng_mundo[2]);
        if (l >= 1.0f && l < 20.0f) { g_ng_obra_ms = (l - 1.0f) * 1000.0f / 40.0f * 1000.0f; g_ng_obra_t = GetTickCount(); }
        return 0;
    }
    for (int k = 0; k < NR_NPC && k < NG_NNPC; k++)               /* la pieza 0 (la cadera) de cada uno: dónde está */
        if (NR_NPCS[k].pieza[0][0] == nv && NR_NPCS[k].pieza[0][1] == pc) {
            g_ng_npc_x[k] = g_ng_mundo[12]; g_ng_npc_z[k] = g_ng_mundo[14]; g_ng_npc_t[k] = GetTickCount();
            g_ng_npc_fx[k] = g_ng_mundo[8]; g_ng_npc_fz[k] = g_ng_mundo[10];
        }
    g_ng_rim = 0;
    if (0 && g_ng_hover >= 0 && g_ng_hover < NR_NPC) {             /* (★ 2.ª: el brillo, APAGADO: Eñeños «parpadeo nada agradable») */
        const NR_NPC_T *H = &NR_NPCS[g_ng_hover];
        float hx, hz;
        ng_donde(g_ng_hover, &hx, &hz);
        float ddx = g_ng_mundo[12] - hx, ddz = g_ng_mundo[14] - hz;
        if (ddx * ddx + ddz * ddz < 300.0f * 300.0f)
            for (int i = 0; i < H->piezas; i++) if (H->pieza[i][0] == nv && H->pieza[i][1] == pc) { g_ng_rim = 1; break; }
    }
    if (g_nr_npc < 0 || !g_fx_settr_real) return g_ng_rim ? 2 : 0;
    const NR_NPC_T *N = &NR_NPCS[g_nr_npc];
    float ax, az;
    ng_donde(g_nr_npc, &ax, &az);
    float dx = g_ng_mundo[12] - ax, dz = g_ng_mundo[14] - az;
    if (dx * dx + dz * dz > 300.0f * 300.0f) return 0;
    int p = -1;
    for (int i = 0; i < N->piezas; i++) if (N->pieza[i][0] == nv && N->pieza[i][1] == pc) { p = i; break; }
    if (p < 0) return g_ng_rim ? 2 : 0;
    float nuestra[16], w, out[16], w_viejo;
    nr_matriz(N, p, nuestra, &w_viejo);
    /* ★ el giro y la mezcla (ver g_nr_delta) */
    float T = g_nr_giro_s, tita;
    DWORD ahora = GetTickCount();
    if (!g_nr_fin) {
        float tau = (float)(ahora - g_nr_t0) / 1000.0f;
        tita = g_nr_delta * nr_suave(tau / T);
        w = nr_suave((tau - 0.5f * T) / (0.5f * T + 0.15f));
    } else {
        float tau = (float)(ahora - g_nr_fin) / 1000.0f;
        w = 1.0f - nr_suave(tau / 0.30f);
        tita = g_nr_delta * (1.0f - nr_suave((tau - 0.15f) / T));
    }
    if (w <= 0.0f && (tita < 1e-4f && tita > -1e-4f)) return 0;
    nuestra[12] += ax - N->x;                                    /* donde está AHORA (King camina) */
    nuestra[14] += az - N->z;
    /* la pieza del juego, girada tita alrededor del eje vertical que pasa por la cadera (fila-vector: q' = (q·M − p)·Ry + p) */
    float c = __builtin_cosf(tita), sn = __builtin_sinf(tita), girada[16];
    for (int r = 0; r < 4; r++) {
        float x = g_ng_mundo[r * 4 + 0], y = g_ng_mundo[r * 4 + 1], z = g_ng_mundo[r * 4 + 2];
        if (r == 3) { x -= ax; z -= az; }
        girada[r * 4 + 0] = x * c + z * sn;
        girada[r * 4 + 1] = y;
        girada[r * 4 + 2] = -x * sn + z * c;
        girada[r * 4 + 3] = g_ng_mundo[r * 4 + 3];
        if (r == 3) { girada[12] += ax; girada[14] += az; }
    }
    (void)w_viejo;
    for (int k = 0; k < 16; k++) out[k] = girada[k] + (nuestra[k] - girada[k]) * w;
    for (int r = 0; r < 3; r++) {                            /* que la mezcla no achique la pieza: el largo de la nuestra */
        float ln = 0, lo = 0;
        for (int c = 0; c < 3; c++) { ln += nuestra[r * 4 + c] * nuestra[r * 4 + c]; lo += out[r * 4 + c] * out[r * 4 + c]; }
        if (lo > 1e-6f) { float f = __builtin_sqrtf(ln / lo); for (int c = 0; c < 3; c++) out[r * 4 + c] *= f; }
    }
    g_fx_settr_real(dev, 256, out);
    g_nr_puesta = 1;
    return 1;
}

/* ★ el brillo de «se puede hacer clic»: la misma pieza otra vez, encima, aditiva, con contorno.hlsl */
static void ng_brillo(void *dev, int t, DWORD tipo, INT base, UINT minimo, UINT nv, UINT ini, UINT n)
{
    if (g_fx_creados <= 0 || !g_fx_ps[FX_SH_PS_CONTORNO] || t < 0 || !g_fx_t[t].real[1]) return;
    void **vt = FXV(dev);
    void *vs0 = NULL, *ps0 = NULL;
    ((FX_GETSH_F)vt[FX_GETVS])(dev, &vs0);
    ((FX_GETSH_F)vt[FX_GETPS])(dev, &ps0);
    int libres = !vs0 && !ps0;
    fx_soltar(vs0);
    fx_soltar(ps0);
    if (!libres) return;
    DWORD fvf = 0;
    ((FX_GETF_F)vt[FX_GETFVF])(dev, &fvf);
    void *vs = fvf == 0x112 ? g_fx_vs[0] : fvf == 0x152 ? g_fx_vs[1] : fvf == 0x102 ? g_fx_vs[2] : NULL;
    if (!vs) return;
    float m[16], v[16], p[16], vp[16], vsc[36], pc[11][4];
    if (((FX_GETTR_F)vt[FX_GETTRANSFORM])(dev, 256, m) != 0 || ((FX_GETTR_F)vt[FX_GETTRANSFORM])(dev, 2, v) != 0
        || ((FX_GETTR_F)vt[FX_GETTRANSFORM])(dev, 3, p) != 0) return;
    fx_mul44(v, p, vp);
    CopyMemory(vsc, m, 64);
    CopyMemory(vsc + 16, vp, 64);
    vsc[32] = v[2]; vsc[33] = v[6]; vsc[34] = v[10]; vsc[35] = v[14];
    ZeroMemory(pc, sizeof(pc));
    float seg = (float)(GetTickCount() % 3600000u) / 1000.0f;
    pc[0][0] = seg;                                                   /* c0: w = 0 (el color del vértice no multiplica) */
    pc[1][0] = pc[1][1] = pc[1][2] = pc[1][3] = 1.0f;                 /* c1: cMul */
    pc[2][0] = 1.00f; pc[2][1] = 0.86f; pc[2][2] = 0.36f;             /* c2: dorado … */
    pc[2][3] = 0.75f + 0.25f * __builtin_sinf(seg * 6.2831853f * 1.1f); /* … que late */
    pc[3][0] = 1.6f;                                                  /* c3: el borde (exponente) */
    pc[10][0] = -(v[12] * v[0] + v[13] * v[1] + v[14] * v[2]);       /* c10: la cámara en el mundo */
    pc[10][1] = -(v[12] * v[4] + v[13] * v[5] + v[14] * v[6]);
    pc[10][2] = -(v[12] * v[8] + v[13] * v[9] + v[14] * v[10]);
    if (((FX_SETSH_F)vt[FX_SETVS])(dev, vs) != 0) return;
    if (((FX_SETSH_F)vt[FX_SETPS])(dev, g_fx_ps[FX_SH_PS_CONTORNO]) != 0) { ((FX_SETSH_F)vt[FX_SETVS])(dev, NULL); return; }
    ((FX_SETC_F)vt[FX_SETVSCF])(dev, 0, vsc, 9);
    ((FX_SETC_F)vt[FX_SETPSCF])(dev, 0, &pc[0][0], 11);
    static const DWORD EST[] = { FX_RS_ALPHABLEND, FX_RS_SRCBLEND, FX_RS_DESTBLEND, FX_RS_ZWRITE, FX_RS_ALPHATEST,
                                 FX_RS_FOGENABLE, FX_RS_BLENDOP, FX_RS_SEPALPHA, 23 /* ZFUNC */ };
    static const DWORD VAL[] = { 1, 2 /* ONE */, 2 /* ONE */, 0, 0, 0, 1 /* ADD */, 0, 4 /* LESSEQUAL */ };
    DWORD antes[9];
    for (int i = 0; i < 9; i++) { antes[i] = fx_rs(vt, dev, EST[i]); ((FX_SETRS_F)vt[FX_SETRS])(dev, EST[i], VAL[i]); }
    ((FX_D82)g_fx_t[t].real[1])(dev, tipo, base, minimo, nv, ini, n);
    for (int i = 0; i < 9; i++) ((FX_SETRS_F)vt[FX_SETRS])(dev, EST[i], antes[i]);
    ((FX_SETSH_F)vt[FX_SETVS])(dev, NULL);
    ((FX_SETSH_F)vt[FX_SETPS])(dev, NULL);
}

static void ng_despues_dip(void *dev, int ngr, int t, DWORD tipo, INT base, UINT minimo, UINT nv, UINT ini, UINT n)
{
    if (g_ng_rim) ng_brillo(dev, t, tipo, base, minimo, nv, ini, n);   /* (con la matriz con que se dibujó) */
    g_ng_rim = 0;
    (void)ngr;
    if (g_nr_puesta && g_fx_settr_real) g_fx_settr_real(dev, 256, g_ng_mundo);
    g_nr_puesta = 0;
}

/* el panel del diálogo (nombre, la página, «clic para seguir»), pintado con GDI cuando cambia */
static int nd_pintar(int ancho, int letra)
{
    int firma = g_nr_npc * 100 + g_nr_pag * 7 + ancho + letra * 3 + (g_nr_falta > 0) * 7919;
    if (firma == g_nd_firma) return 1;
    if (!g_nd_dc) {
        BITMAPINFO bi;
        ZeroMemory(&bi, sizeof(bi));
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = ND_TW;
        bi.bmiHeader.biHeight = -ND_TH;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        g_nd_dc = CreateCompatibleDC(NULL);
        HBITMAP bm = CreateDIBSection(g_nd_dc, &bi, DIB_RGB_COLORS, (void **)&g_nd_gdi, NULL, 0);
        if (!g_nd_dc || !bm || !g_nd_gdi) { g_nd_fallo = 1; return 0; }
        SelectObject(g_nd_dc, bm);
        SetBkMode(g_nd_dc, TRANSPARENT);
    }
    int alto = letra * 6;
    if (ancho > ND_TW) ancho = ND_TW;
    if (alto > ND_TH) alto = ND_TH;
    ZeroMemory(g_nd_gdi, ND_TW * ND_TH * 4);
    HPEN lapiz = CreatePen(PS_SOLID, 3, RGB(120, 70, 30));
    HBRUSH fondo = CreateSolidBrush(RGB(255, 250, 238));
    HGDIOBJ pv = SelectObject(g_nd_dc, lapiz), bv = SelectObject(g_nd_dc, fondo);
    RoundRect(g_nd_dc, 2, 2, ancho - 2, alto - 2, letra, letra);
    SelectObject(g_nd_dc, pv); SelectObject(g_nd_dc, bv);
    DeleteObject(lapiz); DeleteObject(fondo);
    HFONT fn = CreateFontW(-letra, 0, 0, 0, FW_HEAVY, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
    HFONT ft = CreateFontW(-letra, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
    HFONT fp = CreateFontW(-(letra * 3 / 4), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Tahoma");
    wchar_t nom[16];
    MultiByteToWideChar(CP_ACP, 0, NG_NPC[g_nr_npc].nombre, -1, nom, 16);
    SelectObject(g_nd_dc, fn);
    SetTextColor(g_nd_dc, NG_NPC[g_nr_npc].color);
    RECT rn = { letra, letra / 2, ancho - letra, letra * 2 };
    DrawTextW(g_nd_dc, nom, -1, &rn, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(g_nd_dc, ft);
    SetTextColor(g_nd_dc, RGB(50, 35, 25));
    RECT rt = { letra, letra * 2, ancho - letra, alto - letra * 3 / 2 };
    const wchar_t *pag = NG_DIALOGOS[g_nr_npc].pag[g_nr_pag];
    if (g_nr_pag == NG_NPAG - 1 && g_nr_falta > 0) {               /* ★ ya se lo dio: «volvé más tarde» */
        pag = NG_VOLVE[g_nr_npc];
    }
    DrawTextW(g_nd_dc, pag, -1, &rt, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(g_nd_dc, fp);
    SetTextColor(g_nd_dc, RGB(150, 110, 80));
    RECT rp = { letra, alto - letra * 3 / 2, ancho - letra, alto - letra / 3 };
    DrawTextW(g_nd_dc, g_nr_pag + 1 < NG_NPAG ? L"\x25B6 clic para seguir" : g_nr_falta > 0 ? L"clic para cerrar"
              : L"clic para recibir tu regalo", -1, &rp,
              DT_RIGHT | DT_SINGLELINE | DT_NOPREFIX);
    DeleteObject(fn); DeleteObject(ft); DeleteObject(fp);
    GdiFlush();
    for (int y = 0; y < alto; y++)
        for (int x = 0; x < ancho; x++) {
            DWORD *p = &g_nd_gdi[y * ND_TW + x];
            if (*p & 0x00FFFFFF) *p |= 0xFF000000;
        }
    void **vt = *(void ***)g_nd_tex;
    CALC_BLOQUEO b;
    if (((T_BLOQUEAR)vt[19])(g_nd_tex, 0, &b, NULL, g_ng_pool ? 0 : 0x2000) != 0) return 0;
    for (int y = 0; y < ND_TH; y++) CopyMemory((BYTE *)b.pBits + y * b.Pitch, g_nd_gdi + y * ND_TW, ND_TW * 4);
    ((T_SOLTAR)vt[20])(g_nd_tex, 0);
    g_nd_firma = firma;
    return 1;
}

/* lo llama ng_present: el panel del diálogo, si hay uno abierto */
static void nd_present(void *dev, int vw, int vh)
{
    if (g_nr_npc < 0) return;
    if (g_nr_fin) {                                            /* cerrado: sólo queda el fundido de la reacción */
        if (GetTickCount() - g_nr_fin > (DWORD)((0.15f + g_nr_giro_s) * 1000.0f) + 60) { g_nr_npc = -1; g_nr_fin = 0; }
        return;
    }
    if (g_nd_fallo) return;
    if (!g_nd_tex || dev != g_nd_dev) {
        void **vt = *(void ***)dev;
        g_nd_tex = NULL;
        if (((D_CREARTEX)vt[23])(dev, ND_TW, ND_TH, 1, g_ng_pool ? 0 : 0x200, 21, (DWORD)g_ng_pool, &g_nd_tex, NULL) != 0
            || !g_nd_tex) { g_nd_fallo = 1; return; }
        g_nd_dev = dev;
        g_nd_firma = -1;
    }
    int letra = vh / 40;
    if (letra < 14) letra = 14;
    if (letra > 26) letra = 26;
    int ancho = vw * 3 / 5, alto = letra * 6;
    if (ancho > ND_TW) ancho = ND_TW;
    if (!nd_pintar(ancho, letra)) return;
    g_pb_quad_color = 0xFFFFFFFF;
    pb_quad_tam(dev, g_nd_tex, (vw - ancho) / 2, vh - alto - vh / 7, ancho, alto, ND_TW, ND_TH);
}

/* ¿el clic (en píxeles del backbuffer) cae sobre un NPC? → su número o −1 */
static int ng_npc_bajo(float mx, float my, int vw, int vh)
{
    for (int k = 0; k < NG_NNPC; k++) {
        float x0, y0, x1, y1, nx, nz;
        ng_donde(k, &nx, &nz);
        if (!ng_proyectar(nx, 0.0f, nz, vw, vh, &x0, &y0)) continue;
        if (!ng_proyectar(nx, 320.0f, nz, vw, vh, &x1, &y1)) continue;
        float alto = y0 - y1, medio = alto * 0.28f;
        if (mx > x0 - medio && mx < x0 + medio && my > y1 && my < y0) return k;
    }
    return -1;
}

static int ng_quiere_ventana(void) { return 1; }

/* los mensajes de la ventana del juego (mi_wndproc): 1 = el mensaje es nuestro y no le llega al juego */
static int ng_mensaje(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)wp;
    if (!g_ng_activo || !g_ng_cargada || !g_ng_vista_t || GetTickCount() - g_ng_vista_t > 300) return 0;
    if (msg == WM_MOUSEMOVE) {                                 /* ★ el hover: dónde está el mouse (el juego lo recibe igual) */
        RECT rm;
        GetClientRect(h, &rm);
        if (rm.right > 0 && rm.bottom > 0 && g_ng_vw) {
            g_ng_mx = (float)(short)LOWORD(lp) * (float)g_ng_vw / (float)rm.right;
            g_ng_my = (float)(short)HIWORD(lp) * (float)g_ng_vh / (float)rm.bottom;
            g_ng_mouse_t = GetTickCount();
        }
    }
    if (g_nr_npc >= 0 && !g_nr_fin) {                          /* con el diálogo abierto, el mouse es del diálogo */
        if (msg == WM_KEYDOWN && wp == VK_ESCAPE) { g_nr_fin = GetTickCount(); return 1; }
        if (msg == WM_LBUTTONUP || msg == WM_MOUSEMOVE) return 1;
        if (msg != WM_LBUTTONDOWN) return 0;
        if (++g_nr_pag >= NG_NPAG) {
            g_nr_pag = NG_NPAG - 1;
            g_nr_fin = GetTickCount();
            if (g_nr_falta > 0) {
                apuntar("  [sala_navidad] %s: ya dio su regalo (faltan %d min): no se pide", NG_NPC[g_nr_npc].nombre,
                        g_nr_falta / 60);
            } else {
                at_encolar("R2NPC regalo %s", NR_NPCS[g_nr_npc].nombre);
                ng_regalo_anotar(g_nr_npc);
                g_ng_cartel_t = GetTickCount();
                apuntar("  [sala_navidad] %s: diálogo leído, pido el regalo al server", NG_NPC[g_nr_npc].nombre);
            }
        }
        return 1;
    }
    if (msg != WM_LBUTTONDOWN || (g_nr_npc >= 0 && g_nr_fin)) return 0;
    RECT rc;
    GetClientRect(h, &rc);
    if (rc.right <= 0 || rc.bottom <= 0 || !g_ng_vw) return 0;
    float mx = (float)(short)LOWORD(lp) * (float)g_ng_vw / (float)rc.right;
    float my = (float)(short)HIWORD(lp) * (float)g_ng_vh / (float)rc.bottom;
    if (g_ng_cartel_t && GetTickCount() - g_ng_cartel_t < 60000) {
        if (mx > g_ng_vw * 0.30f && mx < g_ng_vw * 0.70f && my > g_ng_vh * 0.30f && my < g_ng_vh * 0.70f) {
            g_ng_cartel_t = 0;                                     /* (el clic es del cartel: el juego lo recibe) */
            return 0;
        }
    } else g_ng_cartel_t = 0;
    if (ng_ui_bajo(mx, my)) return 0;                              /* ★ 01-dic: encima hay interfaz: el clic es del juego */
    int k = ng_npc_bajo(mx, my, g_ng_vw, g_ng_vh);
    if (k < 0) return 0;
    g_nr_npc = k;
    g_nr_pag = 0;
    g_nr_t0 = GetTickCount();
    g_nr_fin = 0;
    g_nr_falta = ng_regalo_falta(k);                               /* ★ ¿ya le dio su regalo? */
    {
        const NR_NPC_T *N = &NR_NPCS[k];
        float a_juego = __builtin_atan2f(g_ng_npc_fx[k], g_ng_npc_fz[k]);
        float a_saludo = __builtin_atan2f(N->m[8], N->m[10]);      /* la cadera del 1.er cuadro del saludo */
        float d = a_saludo - a_juego;
        while (d > 3.14159265f) d -= 6.2831853f;
        while (d < -3.14159265f) d += 6.2831853f;
        if (!g_ng_npc_t[k]) d = 0.0f;                              /* (no se lo vio dibujarse: sin giro) */
        g_nr_delta = d;
        g_nr_giro_s = 0.30f + 0.45f * (d < 0 ? -d : d) / 3.14159265f;
    }
    g_nd_firma = -1;
    apuntar("  [sala_navidad] clic en %s: se gira, saluda y abre su diálogo", NG_NPC[k].nombre);
    return 1;
}
