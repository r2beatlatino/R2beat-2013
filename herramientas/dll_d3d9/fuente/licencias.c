/* licencias.c — LAS LICENCIAS «LUNA ROJA» Y «SOL NOVA»: se GANAN con una misión y tienen su ícono animado (06-dic-2026)
 *
 *   Pedido: dos licencias nuevas con su ícono animado (los GIF del usuario). Investigación entera en
 *   R2BEAT_RESEARCH/LICENCIAS_NUEVAS.md (cliente). Lo que importa acá:
 *   · El código de licencia del exe es 1..8 y TODO el juego piensa en 4 familias (Novato, Estrella, Luna, Sol).
 *     Un código 9/10 rompería canales, salas y el botón Multi ⇒ NO se toca el código: Luna Roja sigue siendo Luna (5)
 *     y Sol Nova sigue siendo Sol (7) para el juego. Lo nuevo es la MISIÓN (premio en RCoin) y el DIBUJO.
 *   · Decidido con el usuario (06-dic): se ganan con una misión de licencia (máscaras propias 0x0F05 / 0x0F06, tarjetas
 *     3845 / 3846), premio 50 000 / 150 000 RCoin una sola vez; el ícono lo ve TODO el mundo pero sólo en quien la ganó;
 *     un Luna Roja que pasa el nivel 59 sigue con Luna Roja hasta que saca Sol. Sin canales nuevos.
 *
 *   1 · ¿QUIÉN LA TIENE? El server lo dice por el canal del selector: `FFEE [usn][vcode]` -> `[st][n:u16]{[bits][largo]
 *       [nick]}*n` (servidor/misiones.py responder_licencias; bits 1 = Luna Roja, 2 = Sol Nova). Un hilo lo pide al
 *       entrar, al ENTRAR o SALIR de una sala ([0x9314C0] cambia; como mucho uno cada 10 s) y cada `refresco_s` (120);
 *       la tabla nick -> bits se cambia entera (dos tablas, se publica el índice). ★ 06-dic: antes era cada 15 s
 *       TODO el tiempo = una conexión nueva al puerto del login cada 15 s por jugador (100 jugadores ≈ 7/s); el
 *       20-nov el login ya se cayó por archivos abiertos. Lo que importa es tenerla fresca al ver la sala.
 *   2 · ¿DE QUIÉN ES ESTE ÍCONO? Un único lugar dibuja el ícono de licencia de cualquiera: 0x413B20(x, y, nivel, código,
 *       z) → 0x413360 (thiscall, this = la UI, la hoja de íconos es el c2DImage en this+0x28B4, ret 0x14). No dice de
 *       quién es, así que se marca ANTES de llamarlo (medido con un diagnóstico de llamadores, 06-dic):
 *       · el SLOT de la sala de espera: 0x44B424 CALL 0x44B1E0 (ecx = el objeto del jugador: nick +0x1FC8, exp +0x1FE8,
 *         nivel +0x1FEC, código +0x1FED; ret 0x28) -> lic_slot guarda el objeto mientras dibuja.
 *       · el PANEL de info del mismo objeto: 0x44B766 CALL 0x44B430 (ecx = el objeto; ret 0x18) -> lic_panel.
 *       · la FILA de 6 jugadores de 0x5980F0: 0x598E82 CALL 0x413B20 con EDI = la fila (nick en +0x17C, el que dibuja
 *         0x595250 sobre EDI+0x10 en +0x16C) -> un stub de 11 bytes guarda EDI y salta a 0x413B20.
 *       Cualquier otro llamador dibuja el ícono de fábrica (no sabemos de quién es).
 *   3 · EL DIBUJO: el CALL de 0x413B42 (el único que llama a 0x413360) va a lic_icono: si el dueño tiene Luna Roja y su
 *       código es Luna (4/5), o tiene Sol Nova y su código es Sol (6/7) y nivel < sol_nova_hasta+1, dibuja un cuadro de
 *       NUESTRA hoja donde iba el ícono, del tamaño del original (recorte 1 = luna o 2 = sol) × la escala; si no, el de
 *       fábrica. La hoja: rnr_game/image/licencias_nuevas.tga en rnr_licencias_nuevas.pak (herramientas/licencias/
 *       armar_pak.py): 512×256, cuadros de 64×64, 8 por fila: Luna Roja 0..8, Sol Nova 9..17.
 *   4 · LAS MISIONES: como mision_nueva.c, se encadena la llamada de 0x493F8C (la lista de 0x492990, ya envuelta por
 *       mision_nueva) y se agregan las tarjetas con 0x48CC10 / 0x491B60 / 0x414DE0. «Se puede jugar» (bit 2 de +3) si
 *       el código propio y el nivel alcanzan; «hecha» (bit 1) si el server dice que ya la tiene. El guion
 *       rnr_script/mission/3845.txt y 3846.txt va en rnr_script_licencias.pak, montado en el mapa de rnr_script con
 *       0x67AE70(ruta, 1); las tarjetas rnr_mission/3845*.bmp, 3846*.bmp en rnr_ui_lt_licencias.pak.
 *   Perillas: [licencias] activo=1 · misiones=1 · refresco_s=120 · sol_nova_hasta=89 (de ahí arriba, el sol arcoíris)
 *             luna_roja_nivel=50 · sol_nova_nivel=80 (para jugar la misión) · por_nivel=0 (1 = el prototipo: ícono por
 *             rango de nivel a cualquiera, luna_roja_desde/hasta, sol_nova_desde)
 *             luna_roja_escala=110 · sol_nova_escala=140 · mover_x=-3 · mover_y=-3
 *             luna_roja_cuadros=9 · luna_roja_ms=140 · sol_nova_cuadros=9 · sol_nova_ms=200 · pak_guion=rnr_script_licencias.pak
 *             pd_mision=1 (la PD de TODAS las misiones: 1 Valofe · 0 original · -1 no se toca)
 */
#define LICV(x) (g_lic_base + ((DWORD)(x) - 0x400000))
#define LIC_TC __attribute__((thiscall))
#define LIC_LADO 64
#define LIC_POR_FILA 8
#define LIC_MAX 600
#define LIC_LR 1                         /* bits de FFEE */
#define LIC_SN 2
#define LIC_MASK_LR 0x0F05
#define LIC_MASK_SN 0x0F06

typedef void (LIC_TC *F_LIC_ICONO)(void *self, int x, int y, int nivel, int codigo, float z);   /* 0x413360 */
typedef void *(LIC_TC *F_LIC_CREAR)(void *self);                                              /* 0x64E560 */
typedef int   (LIC_TC *F_LIC_CARGAR)(void *self, const char *ruta, const char *prefijo);      /* 0x64E1E0 */
typedef void  (LIC_TC *F_LIC_RECORTE)(void *self, float x, float y, int u, int v, int w, int h, float p); /* 0x64EC40 */
typedef void  (LIC_TC *F_LIC_POSZ)(void *self, int n, int x, int y, float z);                 /* 0x64DA00 */
typedef void  (LIC_TC *F_LIC_TAMANO)(void *self, int n, int ancho, int alto);                 /* 0x64DB90 */
typedef void  (LIC_TC *F_LIC_FILTRO)(void *self, int n, BYTE lineal);                         /* 0x64DC00 */
typedef void  (LIC_TC *F_LIC_DIBUJAR)(void *self, int n, int banderas);                       /* 0x64EE40 */
typedef void  (LIC_TC *F_LIC_SLOT)(void *obj, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD); /* 0x44B1E0 */
typedef void  (LIC_TC *F_LIC_PANEL)(void *obj, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);    /* 0x44B430 */
typedef DWORD (LIC_TC *F_LIC_JUG)(void *jugador);                                             /* 0x4852A0 nivel · 0x4863C0 código */

typedef struct { char nick[26]; BYTE bits; } LIC_TIT;

static BYTE *g_lic_base = NULL;
static BYTE  g_lic_img[0x100];          /* nuestro c2DImage (la clase ocupa 0x40) */
static int   g_lic_estado = 0;          /* 0 sin cargar · 1 lista · -1 no se usa (falta el pak) */
static int   g_lic_por_nivel = 0, g_lic_lr_desde = 50, g_lic_lr_hasta = 59, g_lic_sn_desde = 80, g_lic_sn_hasta = 89;
static int   g_lic_lr_n = 9, g_lic_lr_ms = 140, g_lic_sn_n = 9, g_lic_sn_ms = 200;
static int   g_lic_lr_esc = 110, g_lic_sn_esc = 140, g_lic_mx = -3, g_lic_my = -3; /* % del original (cada una) y corrimiento en px */
static int   g_lic_lr_nivel = 50, g_lic_sn_nivel = 80, g_lic_refresco = 120, g_lic_misiones = 1;
static long  g_lic_dibujos = 0;

static LIC_TIT g_lic_tab[2][LIC_MAX];   /* nick -> bits, dos tablas: el hilo llena la que no se usa y publica el índice */
static int     g_lic_ntab[2] = { 0, 0 };
static volatile LONG g_lic_act = 0;
static BYTE   *volatile g_lic_obj = NULL;   /* el objeto del jugador cuyo slot / panel se está dibujando */
static BYTE   *volatile g_lic_fila = NULL;  /* EDI de 0x5980F0 (lo escribe el stub) */
static BYTE   *g_lic_stub = NULL;
static char    g_lic_pak[MAX_PATH];
static int     g_lic_montado = 0;
static DWORD   g_lic_armar_orig = 0;        /* a quién llamaba 0x493F8C antes que nosotros (0x492990 o mn_armar) */
static int     g_lic_pd_mision = 1;         /* 1 = PD Valofe · 0 = la original · -1 = no se toca */

/* ── 1 · la tabla de quién tiene qué ──────────────────────────────────────────────────────────────────────────── */
static int lic_bits_de(const char *nick)
{
    if (!nick || !nick[0]) return 0;
    int t = (int)g_lic_act;
    for (int i = 0; i < g_lic_ntab[t]; i++)
        if (!lstrcmpA(g_lic_tab[t][i].nick, nick)) return g_lic_tab[t][i].bits;
    return 0;
}

static const char *lic_nick_propio(void)
{
    BYTE *u = *(BYTE **)LICV(0x9314E0);
    return (u && fl_leible(u + 0x1A8, 16)) ? (const char *)(u + 0x1A8) : NULL;
}

/* ── 2 · el dibujo ────────────────────────────────────────────────────────────────────────────────────────────── */
static void lic_cargar(void)
{
    g_lic_estado = -1;
    ((F_LIC_CREAR)LICV(0x64E560))(g_lic_img);
    if (!((F_LIC_CARGAR)LICV(0x64E1E0))(g_lic_img, "rnr_game/image/licencias_nuevas.tga", NULL)) {
        apuntar("  [licencias] ⛔ no encontré licencias_nuevas.tga (falta rnr_licencias_nuevas.pak): íconos de fábrica");
        return;
    }
    int total = g_lic_lr_n + g_lic_sn_n;
    for (int i = 0; i < total; i++) {
        ((F_LIC_RECORTE)LICV(0x64EC40))(g_lic_img, 0, 0, (i % LIC_POR_FILA) * LIC_LADO, (i / LIC_POR_FILA) * LIC_LADO,
                                        LIC_LADO, LIC_LADO, 0.5f);
        ((F_LIC_FILTRO)LICV(0x64DC00))(g_lic_img, i, 1);           /* LINEAR: achicado sin dientes */
    }
    int n = (int)((*(DWORD *)(g_lic_img + 0x1c) - *(DWORD *)(g_lic_img + 0x18)) / 0x50);
    g_lic_estado = (n == total) ? 1 : -1;
    apuntar("  [licencias] hoja cargada: %d cuadros (esperados %d)%s", n, total, n == total ? "" : "  ⛔ NO DIBUJO");
}

/* de quién es el ícono que se está pidiendo: el nick, o NULL si no lo sabemos */
static const char *lic_dueno(void)
{
    BYTE *o = g_lic_obj;
    if (o) return fl_leible(o + 0x1FC8, 16) ? (const char *)(o + 0x1FC8) : NULL;
    BYTE *f = g_lic_fila;
    if (f) {
        g_lic_fila = NULL;                                          /* el stub lo pone justo antes de cada llamada */
        return fl_leible(f + 0x17C, 13) ? (const char *)(f + 0x17C) : NULL;
    }
    return NULL;
}

static void __fastcall lic_icono(BYTE *self, void *edx, int x, int y, int nivel, int codigo, float z)
{
    int cod = codigo & 0xFF, primero = -1, cuantos = 0, ms = 100, orig = 0, esc = 100;
    (void)edx;
    const char *nick = lic_dueno();
    if (g_lic_por_nivel) {
        if (cod == 5 && nivel >= g_lic_lr_desde && nivel <= g_lic_lr_hasta) orig = 1;
        else if (cod == 7 && nivel >= g_lic_sn_desde && nivel <= g_lic_sn_hasta) orig = 2;
    } else if (nick) {
        int b = lic_bits_de(nick);
        if ((b & LIC_SN) && (cod == 6 || cod == 7) && nivel <= g_lic_sn_hasta) orig = 2;    /* Sol Nova */
        else if ((b & LIC_LR) && (cod == 4 || cod == 5)) orig = 1;                         /* Luna Roja: hasta que saque Sol */
    }
    if (orig == 1) { primero = 0; cuantos = g_lic_lr_n; ms = g_lic_lr_ms; esc = g_lic_lr_esc; }
    else if (orig == 2) { primero = g_lic_lr_n; cuantos = g_lic_sn_n; ms = g_lic_sn_ms; esc = g_lic_sn_esc; }
    if (primero >= 0 && g_lic_estado == 0) lic_cargar();
    if (primero >= 0 && g_lic_estado == 1) {
        BYTE *hoja = self + 0x28B4;
        BYTE *v0 = *(BYTE **)(hoja + 0x18), *v1 = *(BYTE **)(hoja + 0x1c);
        if (v0 && v1 > v0 && (DWORD)(v1 - v0) / 0x50 > (DWORD)orig) {
            float w = *(float *)(v0 + orig * 0x50 + 0x14), h = *(float *)(v0 + orig * 0x50 + 0x18);
            int f = primero + (int)((GetTickCount() / (DWORD)(ms > 0 ? ms : 100)) % (DWORD)cuantos);
            /* 06-dic, el usuario: «más grandecito, el 85 le opaca». El número lo pinta 0x413310 DESPUÉS, en
             * (x+9, y+8): se agranda desde el centro y se corre hacia arriba a la izquierda. */
            int nw = (int)(w * esc / 100.0f + 0.5f), nh = (int)(h * esc / 100.0f + 0.5f);
            int nx = x - (nw - (int)(w + 0.5f)) / 2 + g_lic_mx, ny = y - (nh - (int)(h + 0.5f)) / 2 + g_lic_my;
            ((F_LIC_POSZ)LICV(0x64DA00))(g_lic_img, f, nx, ny, z);
            ((F_LIC_TAMANO)LICV(0x64DB90))(g_lic_img, f, nw, nh);
            ((F_LIC_DIBUJAR)LICV(0x64EE40))(g_lic_img, f, 0);
            if (g_lic_dibujos++ == 0)
                apuntar("  [licencias] primer ícono nuevo: %s de «%s» nv %d en (%d,%d) %dx%d",
                        orig == 1 ? "Luna Roja" : "Sol Nova", nick ? nick : "?", nivel, x, y, (int)w, (int)h);
            return;
        }
    }
    ((F_LIC_ICONO)LICV(0x413360))(self, x, y, nivel, codigo, z);
}

static void __fastcall lic_slot(BYTE *obj, void *edx, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f, DWORD g,
                                DWORD h, DWORD i, DWORD j)
{
    (void)edx;
    BYTE *antes = g_lic_obj;
    g_lic_obj = obj;
    ((F_LIC_SLOT)LICV(0x44B1E0))(obj, a, b, c, d, e, f, g, h, i, j);
    g_lic_obj = antes;
}

static void __fastcall lic_panel(BYTE *obj, void *edx, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f)
{
    (void)edx;
    BYTE *antes = g_lic_obj;
    g_lic_obj = obj;
    ((F_LIC_PANEL)LICV(0x44B430))(obj, a, b, c, d, e, f);
    g_lic_obj = antes;
}

/* ── 4 · las misiones ─────────────────────────────────────────────────────────────────────────────────────────── */
static BYTE *lic_registro(BYTE *jugador, WORD mascara)
{
    BYTE *p = *(BYTE **)(jugador + 0x3C), *fin = *(BYTE **)(jugador + 0x40);
    if (!p || !fin || fin < p) return NULL;
    for (; p + 0x7C <= fin; p += 0x7C)
        if (*(WORD *)p == mascara) return p;
    return NULL;
}

static int lic_agregar_una(BYTE *jugador, WORD mascara, DWORD tipo, DWORD nivel, const char *titulo,
                           const char *objetivo, const char *premio)
{
    if (lic_registro(jugador, mascara)) return 0;
    BYTE tmp[0x7C];
    ZeroMemory(tmp, sizeof(tmp));
    ((F_MN_CREAR)LICV(0x48CC10))(tmp, NULL, mascara, tipo, nivel, titulo, objetivo, premio, "", 0);
    ((F_MN_AGREGAR)LICV(0x491B60))(jugador + 0x30, NULL, tmp);
    ((F_MN_BORRAR)LICV(0x414DE0))(tmp, NULL);
    return 1;
}

/* «se puede jugar» (bit 2) y «hecha» (bit 1) de las dos tarjetas, según el jugador y lo que dijo el server */
static void lic_estado_tarjetas(BYTE *jugador)
{
    if (!jugador || !fl_leible(jugador, 0x1D0)) return;
    int nivel = (int)(((F_LIC_JUG)LICV(0x4852A0))(jugador) & 0xFF);
    int cod = (int)(((F_LIC_JUG)LICV(0x4863C0))(jugador) & 0xFF);
    int b = lic_bits_de((const char *)(jugador + 0x1A8));
    BYTE *r = lic_registro(jugador, LIC_MASK_LR);
    if (r) {
        BYTE st = r[3] & ~3;
        if (b & LIC_LR) st |= 1;
        if (cod == 5 && nivel >= g_lic_lr_nivel) st |= 2;              /* Luna (no Sol), nivel 50+ */
        r[3] = st;
    }
    r = lic_registro(jugador, LIC_MASK_SN);
    if (r) {
        BYTE st = r[3] & ~3;
        if (b & LIC_SN) st |= 1;
        if (cod == 7 && nivel >= g_lic_sn_nivel) st |= 2;              /* Sol, nivel 80+ */
        r[3] = st;
    }
}

static void lic_montar_guion(void)
{
    static const BYTE e_montar[7] = { 0x80, 0x3D, 0x95, 0x72, 0xA0, 0x00, 0x00 };  /* cmp byte [0xA07295],0 */
    if (g_lic_montado || !g_lic_pak[0]) return;
    g_lic_montado = 1;
    if (memcmp(LICV(0x67AE70), e_montar, 7) || *(DWORD *)LICV(0xA074C0) == 0) {
        apuntar("  [licencias] ⛔ no puedo montar el guion (montador distinto o mapa de rnr_script vacío)");
        return;
    }
    if (GetFileAttributesA(g_lic_pak) == INVALID_FILE_ATTRIBUTES) {
        apuntar("  [licencias] ⚠ no está %s: las misiones no tendrán guion", g_lic_pak);
        return;
    }
    int r = ((F_MN_MONTAR)LICV(0x67AE70))(g_lic_pak, 1);
    apuntar("  [licencias] guion: %s montado -> %s", g_lic_pak, r ? "ok" : "⛔ FALLÓ");
}

static int lic_agregar(BYTE *jugador)
{
    int n = 0;
    n += lic_agregar_una(jugador, LIC_MASK_LR, 6, (DWORD)g_lic_lr_nivel, "Licencia Luna Roja",
                         "Objetivo: Obtener la\nLicencia Luna Roja",
                         "Premio:\n50000 RCoin y el \xED" "cono\nLuna Roja");
    n += lic_agregar_una(jugador, LIC_MASK_SN, 6, (DWORD)g_lic_sn_nivel, "Licencia Sol Nova",
                         "Objetivo: Obtener la\nLicencia Sol Nova",
                         "Premio:\n150000 RCoin y el \xED" "cono\nSol Nova");
    lic_estado_tarjetas(jugador);
    return n;
}

static void __fastcall lic_armar(void *jugador, void *edx)
{
    (void)edx;
    ((F_MN_ARMAR)g_lic_armar_orig)(jugador, NULL);                 /* las de fábrica (y la nº 20, si está) */
    lic_montar_guion();
    int n = lic_agregar((BYTE *)jugador);
    apuntar("  [licencias] lista de misiones: +%d (Luna Roja 0x%X, Sol Nova 0x%X)", n, LIC_MASK_LR, LIC_MASK_SN);
}

/* ── 1 · el hilo: FFEE al entrar, al entrar a una sala y cada refresco_s ────────────────────────────────────────────────────────────── */
static int lic_pedir_tabla(DWORD usn, unsigned long long vc)
{
    BYTE c[12], r[2048];
    *(DWORD *)c = usn;
    *(unsigned long long *)(c + 4) = vc;
    int n = sp_pedir(0xEE, c, 12, r, sizeof(r));
    if (n < 3 || r[0] != 0) return -1;
    int total = r[1] | r[2] << 8, k = 3;
    int t = 1 - (int)g_lic_act, m = 0;
    for (int i = 0; i < total && k + 2 <= n && m < LIC_MAX; i++) {
        int bits = r[k], largo = r[k + 1];
        k += 2;
        if (k + largo > n) break;
        if (largo > 0 && largo < (int)sizeof(g_lic_tab[0][0].nick)) {
            CopyMemory(g_lic_tab[t][m].nick, r + k, largo);
            g_lic_tab[t][m].nick[largo] = 0;
            g_lic_tab[t][m].bits = (BYTE)bits;
            m++;
        }
        k += largo;
    }
    g_lic_ntab[t] = m;
    InterlockedExchange(&g_lic_act, t);
    return m;
}

static DWORD WINAPI lic_hilo(LPVOID nada)
{
    (void)nada;
    int ultimo = -2, falla = 0;
    DWORD t_pedido = 0;                                   /* GetTickCount del último FFEE (0 = nunca) */
    BYTE *sala_vista = NULL;
    for (;;) {
        Sleep(1000);
        /* ★ 06-dic: se pide al ENTRAR o SALIR de una sala (mín. 10 s entre pedidos: al salir de la misión ya se ve el
         *   ícono ganado) o cada refresco_s; si no, a esperar */
        BYTE *sala = *(BYTE **)LICV(0x9314C0);
        DWORD ahora = GetTickCount();
        int sala_nueva = sala != sala_vista;
        sala_vista = sala;
        if (t_pedido && !(sala_nueva && ahora - t_pedido >= 10000u) && ahora - t_pedido < (DWORD)g_lic_refresco * 1000u)
            continue;
        BYTE *u = *(BYTE **)LICV(0x9314E0);
        if (!u || !fl_leible(u, 0x1D0)) continue;
        DWORD usn = *(DWORD *)(u + 0x7C);
        unsigned long long vc = *(unsigned long long *)(u + 0x1C8);
        if (!usn || !vc) continue;
        if (!sp_send && !sp_red_cargar()) { apuntar("  [licencias] ⛔ sin red: nadie tendrá el ícono nuevo"); return 0; }
        if (!g_sp_ip[0]) sp_linea_de_comandos();
        if (!g_sp_ip[0]) { apuntar("  [licencias] ⛔ no sé cuál es el server: nadie tendrá el ícono nuevo"); return 0; }
        int m = lic_pedir_tabla(usn, vc);
        t_pedido = GetTickCount();
        if (!t_pedido) t_pedido = 1;
        if (m < 0) {
            if (falla++ < 3) apuntar("  [licencias] ⚠ FFEE sin respuesta buena: reintento en 10 s");
            t_pedido -= (DWORD)(g_lic_refresco - 10) * 1000u;        /* el próximo, a los 10 s (no a los refresco_s) */
            if (!t_pedido) t_pedido = 1;
            continue;
        }
        if (m != ultimo) {
            const char *yo = lic_nick_propio();
            apuntar("  [licencias] FFEE: %d con Luna Roja / Sol Nova · yo «%s» = %d", m, yo ? yo : "?", lic_bits_de(yo));
            ultimo = m;
        }
        if (g_lic_misiones) lic_estado_tarjetas(u);
    }
}

/* ── el arranque ─────────────────────────────────────────────────────────────────────────────────────────────── */
static int lic_pisar_call(DWORD va, DWORD destino_viejo, const void *nuevo_destino, const char *que)
{
    BYTE *call = LICV(va);
    if (call[0] != 0xE8 || (DWORD)(call + 5 + *(int *)(call + 1)) != (DWORD)LICV(destino_viejo)) {
        apuntar("  [licencias] ⛔ %s (0x%06X → 0x%06X) no es el de fábrica: no se engancha", que, va, destino_viejo);
        return 0;
    }
    BYTE s[5] = { 0xE8, 0, 0, 0, 0 };
    *(int *)(s + 1) = (int)((DWORD)nuevo_destino - ((DWORD)call + 5));
    DWORD viejo = 0;
    if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &viejo)) return 0;
    CopyMemory(call, s, 5);
    VirtualProtect(call, 5, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    return 1;
}

/* ★ 06-dic (usuario: «PD Valofe»): las misiones miden la precisión con la PD que quedó de la ÚLTIMA sala o práctica
 *   (el byte 0xA16B40 lo escribe el LOADGAME de cada sala y pausa.c en la práctica, pero el FF3A tipo 4/5 —entrar a una
 *   misión— no lo toca). En 0x5E2875 (`mov ecx,[0x9314CC]`, 6 bytes, justo antes de pasar a la carrera) va un CALL a
 *   un stub: `mov byte [0xA16B40],pd · mov ecx,[0x9314CC] · ret` + NOP. Vale para TODAS las misiones. */
static void lic_pd_mision_iniciar(void)
{
    static const BYTE espera[6] = { 0x8B, 0x0D, 0xCC, 0x14, 0x93, 0x00 };   /* mov ecx,[0x9314CC] */
    static const BYTE sigue[5] = { 0xE8, 0, 0, 0, 0 };
    BYTE *s = LICV(0x5E2875);
    if (g_lic_pd_mision < 0) return;
    if (memcmp(s, espera, 6) || s[6] != sigue[0] || (DWORD)(s + 11 + *(int *)(s + 7)) != (DWORD)LICV(0x413760)
        || memcmp(LICV(0x5E2818), "\x3C\x04", 2)) {
        apuntar("  [licencias] ⛔ 0x5E2875 (entrar a la misión) no es el de fábrica: la PD de las misiones no se fija");
        return;
    }
    BYTE *c = (BYTE *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!c) return;
    BYTE *q = c;
    *q++ = 0xC6; *q++ = 0x05; *(DWORD *)q = (DWORD)LICV(0xA16B40); q += 4; *q++ = (BYTE)(g_lic_pd_mision ? 1 : 0);
    *q++ = 0x8B; *q++ = 0x0D; *(DWORD *)q = (DWORD)LICV(0x9314CC); q += 4;
    *q++ = 0xC3;
    FlushInstructionCache(GetCurrentProcess(), c, 32);
    BYTE p[6] = { 0xE8, 0, 0, 0, 0, 0x90 };
    *(int *)(p + 1) = (int)((DWORD)c - ((DWORD)s + 5));
    DWORD viejo = 0;
    if (!VirtualProtect(s, 6, PAGE_EXECUTE_READWRITE, &viejo)) return;
    CopyMemory(s, p, 6);
    VirtualProtect(s, 6, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, 6);
    apuntar("  [licencias] las misiones se miden con PD %s ([licencias] pd_mision=%d)",
            g_lic_pd_mision ? "Valofe" : "original", g_lic_pd_mision);
}

/* ★ 06-dic: el RETRATO del cartel de la misión. 0x557D49 elige rnr_mission/img_*.tga por el personaje del guion
 *   ([[0x931664]+0x454]: 130902 Marie · 130903 Lindsey · 130905 Silver · 130906 Naree · el resto KING, en 0x557D92
 *   `push 0x87FD3C`). Sue (10120906, la de Luna Roja) salía con King. En 0x557D92 va un JMP a un stub:
 *   `cmp eax,10120906 · jne · push "rnr_mission/img_sue.tga" · jmp 0x557D97` / `push 0x87FD3C · jmp 0x557D97`.
 *   La imagen va en rnr_ui_lt_licencias.pak (herramientas/licencias/armar_misiones.py, retrato_sue). */
static const char g_lic_img_sue[] = "rnr_mission/img_sue.tga";
static void lic_retrato_iniciar(void)
{
    static const BYTE e_push[5] = { 0x68, 0x3C, 0xFD, 0x87, 0x00 };          /* push 0x87FD3C (img_king) */
    static const BYTE e_lea[6] = { 0x8D, 0xBE, 0xD4, 0x01, 0x00, 0x00 };     /* lea edi,[esi+1D4] */
    BYTE *s = LICV(0x557D92);
    if (memcmp(s, e_push, 5) || memcmp(LICV(0x557D97), e_lea, 6) || *(DWORD *)LICV(0x557D5B) != 0x1FF56) {
        apuntar("  [licencias] ⛔ 0x557D92 (el retrato de la misión) no es el de fábrica: Sue saldrá con King");
        return;
    }
    BYTE *c = (BYTE *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!c) return;
    BYTE *q = c;
    *q++ = 0x3D; *(DWORD *)q = 10120906; q += 4;                                       /* cmp eax,10120906 */
    *q++ = 0x75; *q++ = 0x0A;                                                          /* jne +10          */
    *q++ = 0x68; *(DWORD *)q = (DWORD)g_lic_img_sue; q += 4;                           /* push img_sue     */
    *q++ = 0xE9; *(int *)q = (int)((DWORD)LICV(0x557D97) - ((DWORD)q + 4)); q += 4;   /* jmp 0x557D97     */
    *q++ = 0x68; *(DWORD *)q = (DWORD)LICV(0x87FD3C); q += 4;                          /* push img_king    */
    *q++ = 0xE9; *(int *)q = (int)((DWORD)LICV(0x557D97) - ((DWORD)q + 4)); q += 4;   /* jmp 0x557D97     */
    FlushInstructionCache(GetCurrentProcess(), c, 32);
    BYTE p[5] = { 0xE9, 0, 0, 0, 0 };
    *(int *)(p + 1) = (int)((DWORD)c - ((DWORD)s + 5));
    DWORD viejo = 0;
    if (!VirtualProtect(s, 5, PAGE_EXECUTE_READWRITE, &viejo)) return;
    CopyMemory(s, p, 5);
    VirtualProtect(s, 5, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, 5);
    apuntar("  [licencias] retrato de la misión: Sue (10120906) -> %s", g_lic_img_sue);
}

static void lic_misiones_iniciar(const char *ini)
{
    BYTE *call = LICV(0x493F8C);
    if (call[0] != 0xE8 || memcmp(LICV(0x48CC10), "\x6A\xFF\x68", 3) || *(DWORD *)LICV(0x493233) != 0xF04) {
        apuntar("  [licencias] ⛔ la lista de misiones no es la esperada: sin misiones de licencia");
        return;
    }
    char nombre[MAX_PATH];
    GetPrivateProfileStringA("licencias", "pak_guion", "rnr_script_licencias.pak", nombre, sizeof(nombre), ini);
    if (nombre[0]) { lstrcpyA(g_lic_pak, g_carpeta); lstrcatA(g_lic_pak, nombre); }
    BYTE *jug = *(BYTE **)LICV(0x9314E0);                                /* la dll llegó tarde */
    if (jug && *(BYTE **)(jug + 0x3C) && *(BYTE **)(jug + 0x40) > *(BYTE **)(jug + 0x3C)) {
        lic_montar_guion();
        apuntar("  [licencias] la lista ya estaba armada: +%d", lic_agregar(jug));
        return;
    }
    g_lic_armar_orig = (DWORD)(call + 5 + *(int *)(call + 1));          /* 0x492990, o mn_armar si ya está mision_nueva */
    BYTE s[5] = { 0xE8, 0, 0, 0, 0 };
    *(int *)(s + 1) = (int)((DWORD)lic_armar - ((DWORD)call + 5));
    DWORD viejo = 0;
    if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &viejo)) return;
    CopyMemory(call, s, 5);
    VirtualProtect(call, 5, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
    apuntar("  [licencias] misiones 0x%X / 0x%X: entran a la lista cuando el exe la arme (antes llamaba a %p)",
            LIC_MASK_LR, LIC_MASK_SN, (void *)g_lic_armar_orig);
}

static void licencias_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("licencias", "activo", 1, ini)) {
        apuntar("  [licencias] apagado ([licencias] activo=0)");
        return;
    }
    g_lic_base = (BYTE *)GetModuleHandleA(NULL);
    g_lic_por_nivel = GetPrivateProfileIntA("licencias", "por_nivel", 0, ini);
    g_lic_misiones = GetPrivateProfileIntA("licencias", "misiones", 1, ini);
    g_lic_pd_mision = GetPrivateProfileIntA("licencias", "pd_mision", 1, ini);
    g_lic_refresco = GetPrivateProfileIntA("licencias", "refresco_s", 120, ini);
    g_lic_lr_nivel = GetPrivateProfileIntA("licencias", "luna_roja_nivel", 50, ini);
    g_lic_sn_nivel = GetPrivateProfileIntA("licencias", "sol_nova_nivel", 80, ini);
    g_lic_lr_desde = GetPrivateProfileIntA("licencias", "luna_roja_desde", 50, ini);
    g_lic_lr_hasta = GetPrivateProfileIntA("licencias", "luna_roja_hasta", 59, ini);
    g_lic_sn_desde = GetPrivateProfileIntA("licencias", "sol_nova_desde", 80, ini);
    g_lic_sn_hasta = GetPrivateProfileIntA("licencias", "sol_nova_hasta", 89, ini);
    g_lic_lr_n  = GetPrivateProfileIntA("licencias", "luna_roja_cuadros", 9, ini);
    g_lic_lr_ms = GetPrivateProfileIntA("licencias", "luna_roja_ms", 140, ini);
    g_lic_sn_n  = GetPrivateProfileIntA("licencias", "sol_nova_cuadros", 9, ini);
    g_lic_sn_ms = GetPrivateProfileIntA("licencias", "sol_nova_ms", 200, ini);
    g_lic_lr_esc = GetPrivateProfileIntA("licencias", "luna_roja_escala", 110, ini);
    g_lic_sn_esc = GetPrivateProfileIntA("licencias", "sol_nova_escala", 140, ini);
    g_lic_mx = GetPrivateProfileIntA("licencias", "mover_x", -3, ini);
    g_lic_my = GetPrivateProfileIntA("licencias", "mover_y", -3, ini);
    if (g_lic_refresco < 5) g_lic_refresco = 5;
    if (g_lic_lr_esc < 50 || g_lic_lr_esc > 300) g_lic_lr_esc = 110;
    if (g_lic_sn_esc < 50 || g_lic_sn_esc > 300) g_lic_sn_esc = 140;
    if (g_lic_lr_n < 1 || g_lic_sn_n < 1 || g_lic_lr_n + g_lic_sn_n > 32) {
        apuntar("  [licencias] ⛔ cuadros fuera de rango (%d + %d, máximo 32): no se engancha", g_lic_lr_n, g_lic_sn_n);
        return;
    }
    static const BYTE e_icono[7] = { 0x56, 0x8B, 0xF1, 0x8A, 0x4C, 0x24, 0x14 };   /* push esi · mov esi,ecx · mov cl,[esp+14] */
    if (memcmp(LICV(0x413360), e_icono, sizeof(e_icono)) || *(DWORD *)LICV(0x413384) != 0x28B4C681) {
        apuntar("  [licencias] ⛔ el dibujo del ícono (0x413360) no es el de fábrica: no se engancha");
        return;
    }
    if (!lic_pisar_call(0x413B42, 0x413360, lic_icono, "el dibujo del ícono")) return;
    int quien = 0;
    if (!g_lic_por_nivel) {
        /* de quién es cada ícono: el slot, el panel y la fila de 6 (stub: mov [g_lic_fila],edi · jmp 0x413B20) */
        static const BYTE e_slot[6] = { 0x8D, 0x81, 0xC4, 0x1F, 0x00, 0x00 };      /* 0x44B3E0 lea eax,[ecx+1FC4] */
        if (!memcmp(LICV(0x44B3E0), e_slot, 6) && lic_pisar_call(0x44B424, 0x44B1E0, lic_slot, "el slot")) quien |= 1;
        if (lic_pisar_call(0x44B766, 0x44B430, lic_panel, "el panel")) quien |= 2;
        g_lic_stub = (BYTE *)VirtualAlloc(NULL, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (g_lic_stub) {
            BYTE *q = g_lic_stub;
            *q++ = 0x89; *q++ = 0x3D; *(DWORD *)q = (DWORD)&g_lic_fila; q += 4;             /* mov [g_lic_fila],edi */
            *q++ = 0xE9; *(int *)q = (int)((DWORD)LICV(0x413B20) - ((DWORD)q + 4)); q += 4;  /* jmp 0x413B20 */
            FlushInstructionCache(GetCurrentProcess(), g_lic_stub, 16);
            if (lic_pisar_call(0x598E82, 0x413B20, g_lic_stub, "la fila de 6")) quien |= 4;
        }
    }
    if (g_lic_misiones) lic_misiones_iniciar(ini);
    lic_pd_mision_iniciar();
    if (g_lic_misiones) lic_retrato_iniciar();
    if (!g_lic_por_nivel) {
        HANDLE h = CreateThread(NULL, 0, lic_hilo, NULL, 0, NULL);
        if (h) CloseHandle(h);
    }
    apuntar("  [licencias] ok: %s · dueños: slot %s, panel %s, fila %s · Luna Roja %d cuadros/%d ms · Sol Nova %d cuadros/%d ms (hasta nv %d)",
            g_lic_por_nivel ? "POR NIVEL (prototipo)" : "las que se ganan con misión",
            (quien & 1) ? "sí" : "NO", (quien & 2) ? "sí" : "NO", (quien & 4) ? "sí" : "NO",
            g_lic_lr_n, g_lic_lr_ms, g_lic_sn_n, g_lic_sn_ms, g_lic_sn_hasta);
}
