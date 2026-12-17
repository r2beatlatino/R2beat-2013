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
 *   1 · ¿QUIÉN LA TIENE? ★ 07-dic: viaja DENTRO de la licencia nativa, en los bits que el exe no usa (0x08 Luna Roja,
 *       0x10 Sol Nova; servidor/ajustes.py LICENCIAS_BITS). Antes era un paquete propio, FFEE, pedido por un hilo con
 *       una conexión nueva al login (el server lo sigue contestando sólo para las dll viejas).
 *       · los DEMÁS: el `rel6` del FF0C (u32, la licencia 0/1/3/7). El exe lo pasa a 0x484A40(rel4, exp, rel6), que sólo
 *         mira 1/2/4 y no lo guarda. Se enganchan las dos llamadas que saben de quién es: 0x5E8914 (el manejador del
 *         FF0C; el apodo lo lee 0x5E84AC a [esp+0x164] del llamador; ⛔ 0x134 era otra estructura, medido 07-dic) y 0x44DC47 (0x44DBE0, la
 *         actualización por apodo: EDI = el ocupante, apodo en +0x1FC8). Cada una anota apodo -> bits en la tabla.
 *         Y las dos del PERFIL (FF40): 0x5EF8D7 / 0x5F022D (apodo en [esp+0x118] del llamador).
 *       · UNO MISMO: el FFFC que mision_nueva.c YA pide (las misiones propias hechas: 0x0F05 / 0x0F06) ->
 *         g_mn_lic_propias. Vale para el apodo propio (+0x1A8) en todas partes y para las tarjetas.
 *         ⛔ NO en `+0x664` (@19 del MyRecord): 0x486E90 elige el canal con ese valor (y medido: queda en 0).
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
 *   Perillas: [licencias] activo=1 · misiones=1 · sol_nova_hasta=89 (de ahí arriba, el sol arcoíris)
 *             luna_roja_nivel=50 · sol_nova_nivel=80 (para jugar la misión) · por_nivel=0 (1 = el prototipo: ícono por
 *             rango de nivel a cualquiera, luna_roja_desde/hasta, sol_nova_desde)
 *             luna_roja_escala=110 · sol_nova_escala=140 · mover_x=-3 · mover_y=-3
 *             luna_roja_cuadros=9 · luna_roja_ms=140 · sol_nova_cuadros=9 · sol_nova_ms=200 · pak_guion=rnr_script_licencias.pak
 *             pd_mision=1 (la PD de TODAS las misiones: 1 Valofe · 0 original · -1 no se toca)
 *             propio_en= (★ 07-dic: llamadores de 0x413B20 que pintan el ícono PROPIO, en hex, los del log «ícono sin dueño»)
 */
#define LICV(x) (g_lic_base + ((DWORD)(x) - 0x400000))
#define LIC_TC __attribute__((thiscall))
#define LIC_LADO 64
#define LIC_POR_FILA 8
#define LIC_MAX 600
#define LIC_LR 1                         /* bits de la tabla */
#define LIC_SN 2
#define LIC_BIT_LR 0x08                  /* los de la licencia nativa (rel6 del FF0C / FF40) */
#define LIC_BIT_SN 0x10
#define LIC_MASK_LR 0x0F05
#define LIC_MASK_SN 0x0F06
#define LIC_TRAS_LR 0x0030  /* Luna Roja va tras «¡Revancha con King!» (y antes de «Novato Sol», 0x0100) */
#define LIC_TRAS_SN 0x0F04  /* Sol Nova va tras la tarjeta de fábrica «Licencia Sol» */

typedef void (LIC_TC *F_LIC_ICONO)(void *self, int x, int y, int nivel, int codigo, float z);   /* 0x413360 */
typedef void *(LIC_TC *F_LIC_CREAR)(void *self);                                              /* 0x64E560 */
typedef int   (LIC_TC *F_LIC_CARGAR)(void *self, const char *ruta, const char *prefijo);      /* 0x64E1E0 */
typedef void  (LIC_TC *F_LIC_RECORTE)(void *self, float x, float y, int u, int v, int w, int h, float p); /* 0x64EC40 */
typedef void  (LIC_TC *F_LIC_POSZ)(void *self, int n, int x, int y, float z);                 /* 0x64DA00 */
typedef void  (LIC_TC *F_LIC_TAMANO)(void *self, int n, int ancho, int alto);                 /* 0x64DB90 */
typedef void  (LIC_TC *F_LIC_FILTRO)(void *self, int n, BYTE lineal);                         /* 0x64DC00 */
typedef const char *(LIC_TC *F_LIC_NICK_SLOT)(void *self, int slot);                         /* 0x44F070 */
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
static int   g_lic_lr_nivel = 50, g_lic_sn_nivel = 50, g_lic_misiones = 1;   /* ★ 08-dic: Luna Roja, Novato Sol, Sol y Sol Nova desde el 50 */
static int   g_lic_todas = 1;   /* ★ 08-dic: las demás misiones abiertas desde que se crea la cuenta */
static int   g_lic_posiciones = 1, g_lic_ver_llam = 1, g_lic_sol_que = 1;  /* 1 misiones · 2 otros */          /* ★ 07-dic: Novato Sol y Sol (misión y cómo te ven los demás) */
static long  g_lic_dibujos = 0;
/* ★ 07-dic: los llamadores de 0x413B20 que dibujan el ícono PROPIO (el vestíbulo no dice de quién es): [licencias]
 *   propio_en=0x5ADD71,... (la dirección del CALL + 5, como sale en el log «ícono sin dueño»). */
static DWORD g_lic_propio_en[8];
static int   g_lic_npropio = 0;
static DWORD g_lic_sin_dueno[24];
static int   g_lic_estrella_ver = 20, g_lic_novluna_ver = 30, g_lic_luna_ver = 40;   /* ★ 07-dic: nivel desde el que se VE */
static int   g_lic_novsol_ver = 60, g_lic_sol_ver = 70;                              /*   cada ícono (con el número)     */
static int   g_lic_sin_tope = 0;                            /* 1 mientras se pinta el ícono del muñeco (sin esperar al nivel) */
static int   g_lic_perfil_icono = 1,g_lic_perfil_dx = -77, g_lic_perfil_dy = -24;
/* 08-dic, el usuario: en la lista de la carrera (0x501009) el número del nivel tapaba el ícono LR/SN: se sube. */
static int   g_lic_carrera_dx = 1, g_lic_carrera_dy = -1, g_lic_carrera_esc = 100;   /* «más pequeño y que cuadre» */
static DWORD g_lic_llam[32];                /* ★ 07-dic (temporal): quién dibuja cada ícono y dónde (para el perfil) */
static int   g_lic_nllam = 0;
static int   g_lic_nsin = 0;

static LIC_TIT g_lic_tab[LIC_MAX];      /* apodo -> bits: la llenan los FF0C (hilo del juego, el mismo que dibuja) */
static int     g_lic_ntab = 0, g_lic_vistos = 0;

static BYTE   *volatile g_lic_obj = NULL;   /* el objeto del jugador cuyo slot / panel se está dibujando */
static BYTE   *volatile g_lic_fila = NULL;  /* EDI de 0x5980F0 (lo escribe el stub) */
static BYTE   *g_lic_stub = NULL;
static char    g_lic_pak[MAX_PATH];
static int     g_lic_montado = 0;
static DWORD   g_lic_armar_orig = 0;        /* a quién llamaba 0x493F8C antes que nosotros (0x492990 o mn_armar) */
static int     g_lic_pd_mision = 1;         /* 1 = PD Valofe · 0 = la original · -1 = no se toca */

/* ★ 10-dic · SIN VirtualQuery POR ÍCONO (el mismo error que la cámara de la sala, 06-dic, pero 10× más chico).
 *   lic_icono corre con CADA ícono de licencia de CADA fila en CADA cuadro (la lista de la carrera, la tabla, la sala) y
 *   preguntaba fl_leible (= VirtualQuery, una llamada al núcleo) 2-5 veces por ícono. MEDIDO en la laptop vieja (carrera coop
 *   de 12, dll 08951cb5): 8,6-10,1 % del hilo principal en ZwQueryVirtualMemory contra 3,6 % sin las licencias (no bajaba
 *   cuadros ahí, pero le come el margen a una PC más floja). Ahora:
 *   · la PILA (los argumentos del que llamó) se mira con los límites del hilo (fl_en_pila): sin llamada al núcleo;
 *   · lo demás pasa por lic_leible: la región que ya dio legible se recuerda mientras GetTickCount no cambie (~16 ms, un
 *     cuadro), y SÓLO en el hilo que dibuja (lic_bits_de también la llama el hilo de las tarjetas: ése sigue con fl_leible).
 *   Lo que se dibuja no cambia: mismas preguntas, misma respuesta; a lo sumo un cuadro de atraso si una región se libera. */
static DWORD g_lic_hilo = 0;                        /* el hilo que dibuja (lo anota lic_icono la primera vez) */
typedef struct { const BYTE *base; SIZE_T tam; DWORD t; } LIC_REGION;
static LIC_REGION g_lic_reg[8];
static int g_lic_reg_sig = 0;

static int lic_leible(const void *p, SIZE_T n)
{
    if (!p) return 0;
    if (!g_lic_hilo || GetCurrentThreadId() != g_lic_hilo) return fl_leible(p, n);
    const BYTE *a = (const BYTE *)p;
    DWORD t = GetTickCount();
    for (int i = 0; i < 8; i++) {
        const LIC_REGION *r = &g_lic_reg[i];
        if (r->base && r->t == t && a >= r->base && a + n <= r->base + r->tam) return 1;
    }
    MEMORY_BASIC_INFORMATION mi;
    if (!VirtualQuery(p, &mi, sizeof mi) || mi.State != MEM_COMMIT) return 0;
    if (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return 0;
    if (a + n > (const BYTE *)mi.BaseAddress + mi.RegionSize) return 0;
    LIC_REGION *r = &g_lic_reg[g_lic_reg_sig];
    g_lic_reg_sig = (g_lic_reg_sig + 1) & 7;
    r->base = (const BYTE *)mi.BaseAddress; r->tam = mi.RegionSize; r->t = t;
    return 1;
}

/* los argumentos del que llamó, en la pila de ESTE hilo: siempre legibles si caen entre sus límites */
static int lic_en_pila(const void *p, SIZE_T n)
{
    return p && fl_en_pila(p) && fl_en_pila((const BYTE *)p + n - 1);
}

/* ── 1 · la tabla de quién tiene qué ──────────────────────────────────────────────────────────────────────────── */
static int lic_bits_de(const char *nick)
{
    if (!nick || !nick[0]) return 0;
    if (g_mn_lic_propias >= 0) {                               /* ★ 07-dic: uno mismo, por el FFFC */
        BYTE *u = *(BYTE **)LICV(0x9314E0);
        if (u && lic_leible(u + 0x1A8, 26) && !lstrcmpA((const char *)(u + 0x1A8), nick)) return g_mn_lic_propias;
    }
    for (int i = 0; i < g_lic_ntab; i++)
        if (!lstrcmpA(g_lic_tab[i].nick, nick)) return g_lic_tab[i].bits;
    return 0;
}

/* un apodo legible: 1..24 bytes imprimibles y el cero */
static int lic_apodo_ok(const char *s)
{
    if (!s || !lic_leible((void *)s, 26)) return 0;
    int n = 0;
    while (n < 25 && s[n]) {
        if ((BYTE)s[n] < 0x20) return 0;
        n++;
    }
    return n > 0 && n < 25;
}

/* ★ 07-dic: lo llaman los stubs de 0x5E8914 / 0x44DC47 antes de 0x484A40 (cdecl; el stub guarda ecx) */
static const char *const g_lic_donde[4] = { "FF0C 0x5E8914", "act. 0x44DC47", "perfil 0x5EF8D7", "perfil 0x5F022D" };
static int g_lic_sol_nivel = 50;
static int g_lic_luna_nivel = 1;                                /* ★ 07-dic: misión LICENCIA Luna (0 = no tocar: 40) */
/* ★ 07-dic: Novato Sol / Sol desde g_lic_sol_nivel también para cómo te ven los DEMÁS. 0x484A40(rel4, exp, rel6) pide nv 60 / 70
 * (la receta: 50) y parchear sus bytes en memoria tumbaba el lobby. En vez de eso, el stub le pasa un exp «de nivel 60 / 70»
 * a quien ya tiene Novato Sol (rel4 >= 0x100) y el nivel nuevo. Ese exp es una copia en la pila: sólo sirve para el código. */
static void lic_exp_para_sol(DWORD *pexp)
{
    if (!pexp || g_lic_sol_nivel <= 0 || g_lic_sol_nivel >= 60) return;
    const DWORD *tabla = (const DWORD *)LICV(0x8782A8);            /* 100 umbrales: nivel = cuántos <= exp */
    DWORD exp = pexp[0], rel4 = pexp[-1] & 0xFFFF, rel6 = pexp[1];
    if (rel4 < 0x100) return;
    int nivel = 0;
    while (nivel < 100 && exp >= tabla[nivel]) nivel++;
    if (nivel < g_lic_sol_nivel) return;
    int meta = (rel6 & 4) ? 70 : 60;
    if (nivel < meta) pexp[0] = tabla[meta - 1];
}

static void __cdecl lic_anotar(DWORD rel6, const char *nick, DWORD de_donde, DWORD *pexp)
{
    lic_exp_para_sol(pexp);
    if (!lic_apodo_ok(nick)) {
        static int malos = 0;
        if (malos++ < 4) apuntar("  [licencias] ⚠ %s: el apodo no se lee (rel6=%X): ¿offset?", g_lic_donde[de_donde & 3], rel6);
        return;
    }
    BYTE bits = (BYTE)(((rel6 & LIC_BIT_LR) ? LIC_LR : 0) | ((rel6 & LIC_BIT_SN) ? LIC_SN : 0));
    if (g_lic_vistos < 12) {
        g_lic_vistos++;
        apuntar("  [licencias] %s: «%s» rel6=%X -> %s%s", g_lic_donde[de_donde & 3], nick, rel6,
                (bits & LIC_LR) ? "Luna Roja " : "", (bits & LIC_SN) ? "Sol Nova" : (bits ? "" : "nada"));
    }
    for (int i = 0; i < g_lic_ntab; i++)
        if (!lstrcmpA(g_lic_tab[i].nick, nick)) { g_lic_tab[i].bits = bits; return; }
    if (!bits) return;                                         /* sólo se guardan los que tienen algo */
    if (g_lic_ntab >= LIC_MAX) g_lic_ntab = 0;                 /* llena: se recicla desde el principio */
    lstrcpynA(g_lic_tab[g_lic_ntab].nick, nick, sizeof(g_lic_tab[0].nick));
    g_lic_tab[g_lic_ntab].bits = bits;
    g_lic_ntab++;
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
    if (o) return lic_leible(o + 0x1FC8, 16) ? (const char *)(o + 0x1FC8) : NULL;
    BYTE *f = g_lic_fila;
    if (f) {
        g_lic_fila = NULL;                                          /* el stub lo pone justo antes de cada llamada */
        return lic_leible(f + 0x17C, 13) ? (const char *)(f + 0x17C) : NULL;
    }
    return NULL;
}

/* ★ 07-dic: el orden de los códigos de licencia del cliente (8 Novato · 1 Rookie · 2 Novato Estrella · 3 Estrella · 4 Novato
 * Luna · 5 Luna · 6 Novato Sol · 7 Sol); -1 = otro código, no se toca */
static int lic_rango(int cod)
{
    if (cod == 8) return 0;
    return (cod >= 1 && cod <= 7) ? cod : -1;
}

/* la licencia más alta que se VE con este nivel (sin licencia, el juego da 8 / 1 / 2 según el nivel: progresion.py) */
static int lic_codigo_de_nivel(int nivel)
{
    if (nivel >= g_lic_sol_ver) return 7;
    if (nivel >= g_lic_novsol_ver) return 6;
    if (nivel >= g_lic_luna_ver) return 5;
    if (nivel >= g_lic_novluna_ver) return 4;
    if (nivel >= g_lic_estrella_ver) return 3;
    if (nivel >= 11) return 2;
    return nivel >= 4 ? 1 : 8;
}

static void __fastcall lic_icono(BYTE *self, void *edx, int x, int y, int nivel, int codigo, float z)
{
    int cod = codigo & 0xFF, primero = -1, cuantos = 0, ms = 100, orig = 0, esc = 100;
    (void)edx;
    const int codigo_real = codigo;
    if (!g_lic_hilo) g_lic_hilo = GetCurrentThreadId();   /* ★ 10-dic: el hilo que dibuja (para lic_leible) */
    const int tope = !g_lic_sin_tope;                         /* 0 = el ícono del muñeco: la licencia ganada, sin esperar */
    /* ★ 07-dic (usuario): «tengo licencia Luna pero soy nv 25 y mi ícono de nivel es Estrella». El ícono CON número muestra
     * la licencia que tiene, pero nunca más alta que la que da su nivel (20 Estrella · 30 Novato Luna · 40 Luna · 50 Novato
     * Sol y Sol; Luna Roja 50 y Sol Nova 80 van más abajo). 0x413360 usa el código como cuadro.
     * ★ 08-dic (usuario, «en el server vivo me bajó a Luna y soy Novato Sol»): Novato Sol y Sol desde el 50, como ya los
     * daba el server (la receta): los que los sacaron en 50-69 no quedan rebajados. */
    /* ★ 09-dic (usuario): «el de lvl era según el nivel» · «cuando seamos lvl 40 el ícono tenía que ser Luna, pero mi
     * licencia sería Sol». El ícono CON número va SÓLO por el nivel (40 Luna · 50 Luna Roja · 60 Novato Sol · 70 Sol ·
     * 80 Sol Nova · 90 Sol animado); la licencia ganada se ve en el otro ícono (el del muñeco, sin número). */
    if (tope && nivel >= 1 && nivel <= 99 && lic_rango(cod) >= 0) cod = lic_codigo_de_nivel(nivel);
    codigo = (codigo & ~0xFF) | cod;
    DWORD quien = 0;                                         /* el que llamó a 0x413B20 (0 = otro camino, p. ej. nosotros) */
    {
        DWORD *p = (DWORD *)__builtin_frame_address(0) + 2;   /* ★ 07-dic: &x es una COPIA local: los args reales van tras [ebp][ret] */
        if (p[-1] == (DWORD)LICV(0x413B47) && lic_en_pila(p, 0x28)) quien = p[9] - ((DWORD)g_lic_base - 0x400000);
    }
    /* ★ 07-dic (usuario): en «Ver Perfil» la licencia también arriba a la derecha del muñeco, SIN el número de nivel. El
     * ícono del apodo lo pinta la fila 0x44B1E0 (vuelve a 0x44B3D4; medido en el juego); este segundo dibujo no pasa por
     * 0x413310 (el número). */
    /* ★ 07-dic (usuario): el del muñeco es «el de la licencia» (la que ya ganó, aunque no tenga el nivel); el del apodo, con
     * el número, es «el de nivel» y espera. */
    if (quien == 0x44B3D4 && g_lic_perfil_icono) {
        g_lic_sin_tope = 1;
        lic_icono(self, NULL, x + g_lic_perfil_dx, y + g_lic_perfil_dy, nivel, codigo_real, z);
        g_lic_sin_tope = 0;
    }
    if (g_lic_ver_llam && quien) {
        {
            int k = 0;
            DWORD clave = quien ^ ((DWORD)x << 20) ^ ((DWORD)y << 8);          /* llamador + lugar */
            while (k < g_lic_nllam && g_lic_llam[k] != clave) k++;
            if (k == g_lic_nllam && g_lic_nllam < 32) {
                g_lic_llam[g_lic_nllam++] = clave;
                apuntar("  [licencias] ícono pintado por 0x%X en (%d,%d) nv %d código %d", quien, x, y, nivel, codigo & 0xFF);
            }
        }
    }
    const char *nick = lic_dueno();
    /* ★ 08-dic (usuario, «en la carrera no se aprecia» / «ni se puede»): la lista de la carrera (FUN_00500FA0) no
     * pasa el dueño. Su fila va en ESI (guardado por 0x413B20 en p[6]); el slot es [fila+0x49] y el apodo lo da
     * 0x44F070(slot) sobre [0x931660], como hace 0x4EDF20 al escribir el nombre. */
    if (!nick && quien == 0x50100E) {
        DWORD *p = (DWORD *)__builtin_frame_address(0) + 2;
        BYTE *fila = (BYTE *)p[6], *sala = *(BYTE **)LICV(0x931660);
        if (sala && fila && lic_leible(fila + 0x49, 1)) {
            const char *n = ((F_LIC_NICK_SLOT)LICV(0x44F070))(sala, fila[0x49]);
            if (n && lic_leible(n, 13) && lic_apodo_ok(n)) nick = n;
        }
    }
    /* ★ 08-dic (usuario, «también en las tablas»): la tabla de resultados (0x5370FB) tampoco pasa el dueño. Su fila
     * va en ESI: slot en [fila], apodo std::string en +0x34 (capacidad en +0x48: >= 0x10 = puntero). */
    if (!nick && quien == 0x537100) {
        DWORD *p = (DWORD *)__builtin_frame_address(0) + 2;
        BYTE *fila = (BYTE *)p[6];
        if (fila && lic_leible(fila + 0x34, 0x18)) {
            const char *n = (*(DWORD *)(fila + 0x48) >= 0x10) ? *(const char **)(fila + 0x34) : (const char *)(fila + 0x34);
            if (lic_apodo_ok(n)) nick = n;
        }
    }
    if (!nick) {
        /* la pila de 0x413B20: [ret 0x413B47][x y nivel código z][edi esi ebp ebx][ret del llamador] */
        DWORD *p = (DWORD *)__builtin_frame_address(0) + 2;   /* ★ 07-dic: &x es una COPIA local: los args reales van tras [ebp][ret] */
        if (p[-1] == (DWORD)LICV(0x413B47) && lic_en_pila(p, 0x28)) {
            DWORD quien = p[9] - ((DWORD)g_lic_base - 0x400000);
            int k = 0;
            while (k < g_lic_nsin && g_lic_sin_dueno[k] != quien) k++;
            if (k == g_lic_nsin && g_lic_nsin < 24) {
                g_lic_sin_dueno[g_lic_nsin++] = quien;
                apuntar("  [licencias] ícono sin dueño: llamador 0x%X (nv %d, código %d)", quien, nivel, cod);
            }
            for (k = 0; k < g_lic_npropio; k++)
                if (g_lic_propio_en[k] == quien) {
                    BYTE *u = *(BYTE **)LICV(0x9314E0);
                    if (u && lic_leible(u + 0x1A8, 26)) nick = (const char *)(u + 0x1A8);
                    break;
                }
        }
    }
    if (g_lic_por_nivel) {
        if (cod == 5 && nivel >= g_lic_lr_desde && nivel <= g_lic_lr_hasta) orig = 1;
        else if (cod == 7 && nivel >= g_lic_sn_desde && nivel <= g_lic_sn_hasta) orig = 2;
    } else if (tope) {
        if (cod == 5 && nivel >= g_lic_lr_desde) orig = 1;                                        /* 50-59 */
        else if (cod == 7 && nivel >= g_lic_sn_desde && nivel <= g_lic_sn_hasta) orig = 2;      /* 80-89 */
    } else if (nick) {
        /* ★ 07-dic (usuario): la misión se hace desde el 40, pero el ícono «se gana y espera al nivel»: Luna Roja se ve
         * desde el 50 y Sol Nova desde el 80; antes queda el ícono de fábrica (Luna / Sol). */
        int b = lic_bits_de(nick);
        if ((b & LIC_SN) && (cod == 6 || cod == 7) && (!tope || nivel >= g_lic_sn_desde) && nivel <= g_lic_sn_hasta) orig = 2;
        else if ((b & LIC_LR) && (cod == 4 || cod == 5) && (!tope || nivel >= g_lic_lr_desde)) orig = 1;   /* hasta que saque Sol */
    }
    if (orig == 1) { primero = 0; cuantos = g_lic_lr_n; ms = g_lic_lr_ms; esc = g_lic_lr_esc; }
    else if (orig == 2) { primero = g_lic_lr_n; cuantos = g_lic_sn_n; ms = g_lic_sn_ms; esc = g_lic_sn_esc; }
    const int chico = (quien == 0x50100E || quien == 0x537100);   /* carrera y tabla de resultados */
    if (orig && chico) esc = g_lic_carrera_esc;   /* en la carrera, del tamaño del de fábrica */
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
            if (chico) { nx += g_lic_carrera_dx; ny += g_lic_carrera_dy; }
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
    int b = lic_bits_de((const char *)(jugador + 0x1A8));            /* ★ 07-dic: la propia sale del FFFC */
    BYTE *r = lic_registro(jugador, LIC_MASK_LR);
    if (r) {
        BYTE st = r[3] & ~3;
        if (b & LIC_LR) st |= 3;                                       /* ★ 07-dic: cumplida = se puede repetir (sin premio) */
        if (cod >= 5 && cod <= 7 && nivel >= g_lic_lr_nivel) st |= 2;   /* ★ 08-dic: Luna, Novato Sol o Sol; nivel 50+ */
        r[3] = st;
    }
    r = lic_registro(jugador, LIC_MASK_SN);
    if (r) {
        BYTE st = r[3] & ~3;
        if (b & LIC_SN) st |= 3;                                       /* ★ 07-dic: cumplida = se puede repetir */
        if (cod == 7 && nivel >= g_lic_sn_nivel) st |= 2;              /* Sol, nivel 50+ */
        r[3] = st;
    }
    /* ★ 08-dic (usuario): «desde el lvl 5 que empiezas hasta lvl 40 o licencia Luna se puedan hacer todas las misiones
     * menos Luna Roja, Novato Sol, Sol y Sol Nova (desde el 50)». Toda tarjeta que no sea una de esas 4 y no esté hecha
     * queda «se puede jugar» (bit 2) y sin nivel mínimo (+4 = 1), sin esperar el orden de la historia. */
    if (g_lic_todas) {
        BYTE *q = *(BYTE **)(jugador + 0x3C), *fin = *(BYTE **)(jugador + 0x40);
        int abiertas = 0;
        if (q && fin > q)
            for (; q + 0x7C <= fin; q += 0x7C) {
                WORD m = *(WORD *)q;
                if (m == 0x0100 || m == 0x0F04 || m == LIC_MASK_LR || m == LIC_MASK_SN) continue;
                if (q[4] > 1) q[4] = 1;
                if (!(q[3] & 1) && !(q[3] & 2)) { q[3] |= 2; abiertas++; }
            }
        static int avisos = 0;
        if (abiertas && avisos < 4) { avisos++; apuntar("  [licencias] misiones abiertas desde el nivel 1: %d tarjeta(s)", abiertas); }
    }
    /* ★ 09-dic (usuario, Miyuki nv 54 con Novato Sol cumplida: «sigue fallando», la tarjeta Sol gris). El exe no abre
     * Novato Sol / Sol por sí solo con la lista cambiada: se abren acá, desde g_lic_sol_nivel y con la licencia anterior
     * cumplida (Novato Sol tras LICENCIA Luna, Sol tras Novato Sol). */
    if (g_lic_sol_nivel > 0) {
        static const WORD cadena[2][2] = { { 0x0100, 0x0F02 }, { 0x0F04, 0x0100 } };
        for (int i = 0; i < 2; i++) {
            BYTE *q = lic_registro(jugador, cadena[i][0]), *ant = lic_registro(jugador, cadena[i][1]);
            if (!q) continue;
            BYTE antes = q[3];
            if (q[4] > (BYTE)g_lic_sol_nivel) q[4] = (BYTE)g_lic_sol_nivel;
            if (!(q[3] & 1) && nivel >= g_lic_sol_nivel && ant && (ant[3] & 1)) q[3] |= 2;
            static int vistas[2];
            if (vistas[i] < 3 && (vistas[i] == 0 || antes != q[3])) {
                vistas[i]++;
                apuntar("  [licencias] tarjeta %s: estado %X -> %X (nv %d, anterior %s)", i ? "LICENCIA Sol" : "Novato Sol",
                        antes, q[3], nivel, ant && (ant[3] & 1) ? "cumplida" : "sin cumplir");
            }
        }
    }
    /* ★ 07-dic (usuario): «cuando creo cuenta puedo hacer licencia lunar». La historia va en orden y una cuenta nueva sólo
     * tiene el Tutorial: LICENCIA Luna (0xF02) se marca «se puede jugar» si todavía no está hecha. */
    r = g_lic_luna_nivel > 0 ? lic_registro(jugador, 0x0F02) : NULL;
    if (r) {
        BYTE antes = r[3];
        if (!(r[3] & 1) && nivel >= g_lic_luna_nivel) r[3] |= 2;
        static int vistas = 0;
        if (vistas < 6 && (vistas == 0 || antes != r[3])) {
            vistas++;
            apuntar("  [licencias] tarjeta LICENCIA Luna: estado %X -> %X (nv %d, %s)", antes, r[3], nivel,
                    (r[3] & 1) ? "hecha" : (r[3] & 2) ? "se puede jugar" : "bloqueada");
        }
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
                         "Premio:\n50k de RCoin");
    n += lic_agregar_una(jugador, LIC_MASK_SN, 6, (DWORD)g_lic_sn_nivel, "Licencia Sol Nova",
                         "Objetivo: Obtener la\nLicencia Sol Nova",
                         "Premio:\n150k de RCoin");
    lic_estado_tarjetas(jugador);
    return n;
}

/* ★ 07-dic: pone la tarjeta `mascara` justo detrás de la tarjeta `tras` (mover bit a bit es seguro: el std::string de
 * MSVC release no apunta a sí mismo). Si falta alguna de las dos, no toca nada. */
static void lic_mover_tras(BYTE *jugador, WORD mascara, WORD tras)
{
    BYTE *a = lic_registro(jugador, mascara), *t = lic_registro(jugador, tras);
    if (!a || !t || a == t + 0x7C) return;
    BYTE tmp[0x7C];
    memcpy(tmp, a, 0x7C);
    if (a > t) {                                   /* sube: corre hacia abajo lo que hay entre t+1 y a-1 */
        memmove(t + 0x7C * 2, t + 0x7C, (size_t)(a - (t + 0x7C)));
        memcpy(t + 0x7C, tmp, 0x7C);
    } else {                                       /* baja: corre hacia arriba lo que hay entre a+1 y t */
        memmove(a, a + 0x7C, (size_t)(t + 0x7C - (a + 0x7C)));
        memcpy(t, tmp, 0x7C);
    }
}

/* ★ 07-dic: 0x4863C0 (el CÓDIGO de licencia, 33 llamadas) y 0x4864C0 (la máscara que va al server) NO buscan las
 * misiones por máscara: leen la POSICIÓN fija de fábrica (Estrella 10, Novato Luna 13, Luna 15, Novato Sol 17, Sol 18;
 * y 0x488D00 la 10 y la 15). Con Luna Roja metida entre «Revancha con King» y «Novato Sol», Novato Sol y Sol se corren
 * un lugar: un Luna con Luna Roja salía Novato Sol (6). Acá se les pone la posición REAL de cada una. */
typedef struct { DWORD va; WORD mascara; BYTE byte; BYTE fabrica; } LIC_IDX;   /* byte=1: push imm8 · 0: disp32 idx*0x7C+3 */
static const LIC_IDX g_lic_idx[] = {
    { 0x4863F2, 0x0F04, 0, 18 }, { 0x486426, 0x0100, 0, 17 }, { 0x48645A, 0x0F02, 0, 15 },
    { 0x486467, 0x0010, 1, 13 }, { 0x48647B, 0x0F01, 1, 10 },
    { 0x4864F7, 0x0100, 0, 17 }, { 0x48652C, 0x0F02, 0, 15 }, { 0x48655F, 0x0010, 0, 13 },
    { 0x488D4F, 0x0F01, 1, 10 }, { 0x488DDB, 0x0F02, 1, 15 },
};
static BYTE g_lic_idx_puesto[sizeof(g_lic_idx) / sizeof(g_lic_idx[0])];

static void lic_indices_al_dia(BYTE *jugador)
{
    BYTE *ini = *(BYTE **)(jugador + 0x3C);
    int cambios = 0, malos = 0;
    for (int i = 0; i < (int)(sizeof(g_lic_idx) / sizeof(g_lic_idx[0])); i++) {
        const LIC_IDX *e = &g_lic_idx[i];
        BYTE *r = lic_registro(jugador, e->mascara);
        if (!r || !ini) continue;
        int idx = (int)((r - ini) / 0x7C);
        BYTE *a = LICV(e->va);
        int antes = g_lic_idx_puesto[i] ? g_lic_idx_puesto[i] : e->fabrica;
        int ahora_va = e->byte ? (int)a[0] : (int)((*(DWORD *)a - 3) / 0x7C);
        if (ahora_va != antes || (!e->byte && (*(DWORD *)a - 3) % 0x7C)) { malos++; continue; }   /* no es lo esperado */
        if (idx == antes) { g_lic_idx_puesto[i] = (BYTE)idx; continue; }
        DWORD viejo;
        if (!VirtualProtect(a, 4, PAGE_EXECUTE_READWRITE, &viejo)) { malos++; continue; }
        if (e->byte) a[0] = (BYTE)idx; else *(DWORD *)a = (DWORD)idx * 0x7C + 3;
        VirtualProtect(a, 4, viejo, &viejo);
        g_lic_idx_puesto[i] = (BYTE)idx;
        cambios++;
    }
    if (cambios || malos)
        apuntar("  [licencias] posiciones de las licencias de fábrica al día: %d cambio(s)%s", cambios,
                malos ? " · ⛔ algún byte no era el esperado (no se tocó)" : "");
}

/* ★ 07-dic (usuario): «tiene que ser lvl 40 para que pueda hacer las demás licencias». Novato Sol y Sol: el nivel de la
 * misión lo hornea 0x492990 (push imm8, la receta del exe lo deja en 50) y el de cómo te ven los DEMÁS lo fija 0x484A40
 * (cmp ecx,imm8; la receta: 50). Se bajan acá, en memoria, antes de que se arme la lista. Si el byte no es ninguno de los
 * conocidos (de fábrica o de la receta), no se toca. */
static void lic_niveles_sol(void)
{
    static const struct { DWORD va; BYTE fabrica, receta; const char *que; } t[] = {
        { 0x4931BE, 0x3C, 0x32, "misión Novato Sol" }, { 0x49322F, 0x46, 0x32, "misión Sol" },
        { 0x484AB7, 0x3C, 0x32, "otros: Novato Sol" }, { 0x484ACD, 0x46, 0x32, "otros: Sol" },
    };
    BYTE n = (BYTE)(g_lic_sol_nivel < 1 ? 1 : g_lic_sol_nivel > 99 ? 99 : g_lic_sol_nivel);
    int ok = 0;
    if (g_lic_sol_nivel > 0) {
    for (int i = 0; i < 4; i++) {
        if (!(g_lic_sol_que & (i < 2 ? 1 : 2))) continue;
        BYTE *a = LICV(t[i].va);
        if (a[-1] != (i < 2 ? 0x6A : 0xF9) || (a[0] != t[i].fabrica && a[0] != t[i].receta && a[0] != n)) {
            apuntar("  [licencias] ⛔ %s: el byte de nivel no es el esperado (0x%02X): no se toca", t[i].que, a[0]);
            continue;
        }
        DWORD viejo;
        if (a[0] != n && VirtualProtect(a, 1, PAGE_EXECUTE_READWRITE, &viejo)) {
            a[0] = n;
            VirtualProtect(a, 1, viejo, &viejo);
        }
        ok++;
    }
    apuntar("  [licencias] Novato Sol / Sol desde el nivel %d (%d de 4 lugares)", n, ok);
    }

    /* ★ 07-dic (usuario): «cuando creo cuenta puedo hacer licencia lunar; de ahí, para las demás, 40+». La tarjeta de
     * LICENCIA Luna (0xF02) empuja su nivel en 0x4930D2 (PUSH 0x28) antes de 0x48CC10. */
    if (g_lic_luna_nivel > 0) {
        BYTE *a = LICV(0x4930D3), m = (BYTE)(g_lic_luna_nivel > 99 ? 99 : g_lic_luna_nivel);
        DWORD viejo;
        if (a[-1] != 0x6A || a[1] != 0x6A || a[2] != 0x04 || (a[0] != 0x28 && a[0] != m))
            apuntar("  [licencias] ⛔ misión Luna: el byte de nivel no es el esperado (0x%02X): no se toca", a[0]);
        else {
            if (a[0] != m && VirtualProtect(a, 1, PAGE_EXECUTE_READWRITE, &viejo)) {
                a[0] = m;
                VirtualProtect(a, 1, viejo, &viejo);
            }
            apuntar("  [licencias] LICENCIA Luna desde el nivel %d", a[0]);
        }
    }
}

static void lic_apuntar_orden(BYTE *jugador)
{
    BYTE *p = *(BYTE **)(jugador + 0x3C), *fin = *(BYTE **)(jugador + 0x40);
    char buf[512];
    int n = 0;
    buf[0] = 0;
    if (!p || !fin || fin < p) return;
    for (; p + 0x7C <= fin && n < (int)sizeof(buf) - 8; p += 0x7C)
        n += wsprintfA(buf + n, " %X", *(WORD *)p);
    apuntar("  [licencias] orden de la lista:%s", buf);
}

static void __fastcall lic_armar(void *jugador, void *edx)
{
    (void)edx;
    ((F_MN_ARMAR)g_lic_armar_orig)(jugador, NULL);                 /* las de fábrica (y la nº 20, si está) */
    lic_montar_guion();
    int n = lic_agregar((BYTE *)jugador);
    lic_mover_tras((BYTE *)jugador, LIC_MASK_LR, LIC_TRAS_LR);
    lic_mover_tras((BYTE *)jugador, LIC_MASK_SN, LIC_TRAS_SN);
    if (g_lic_posiciones) lic_indices_al_dia((BYTE *)jugador);
    lic_apuntar_orden((BYTE *)jugador);
    apuntar("  [licencias] lista de misiones: +%d (Luna Roja 0x%X, Sol Nova 0x%X) · propias (FFFC) = %d", n, LIC_MASK_LR,
            LIC_MASK_SN, g_mn_lic_propias);
}

/* ── las tarjetas: un hilo que sólo MIRA la memoria (sin red) y acomoda «hecha» / «se puede» cada 2 s ─────────── */
static DWORD WINAPI lic_hilo_tarjetas(LPVOID nada)
{
    (void)nada;
    for (;;) {
        Sleep(2000);
        BYTE *u = *(BYTE **)LICV(0x9314E0);
        if (!u || !fl_leible(u, 0x1D0)) continue;
        lic_estado_tarjetas(u);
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

/* ★ 08-dic (usuario): «en la licencia Sol Nova, que Lindsey corra 2 segundos después de llenar el booster» (luego: «1 segundo»). La IA del rival
 *   de una misión usa el booster cuando su contador [npc+0x142] llega a 1 (lo baja una vez por nota, 0x505555; vuelve a
 *   empezar desde el `Boost` del guion = [[0x931664]+0x50A]). La comprobación está en 0x50A2B9 (bit 2 de [npc+0x140] y
 *   [npc+0x142] == 1); ahí va un JMP a un stub que le pregunta a lic_npc_boost: en Sol Nova espera g_lic_boost_ms
 *   desde que lo tuvo listo; en las demás misiones contesta lo mismo que el juego. */
static int    g_lic_boost_ms = 1000;
static BYTE  *g_lic_boost_npc = NULL;
static DWORD  g_lic_boost_t0 = 0;

static WORD lic_mision_actual(void)                     /* la máscara de la misión en curso: word [[0x931624]+2] */
{
    BYTE *m = *(BYTE **)LICV(0x931624);
    return (m && fl_leible(m, 4)) ? *(WORD *)(m + 2) : 0;
}

static int __cdecl lic_npc_boost(BYTE *npc)
{
    if (!(npc[0x140] & 2) || npc[0x142] != 1) {            /* todavía no lo tiene listo */
        if (npc == g_lic_boost_npc) g_lic_boost_npc = NULL;
        return 0;
    }
    WORD mision = lic_mision_actual();
    if (g_lic_boost_ms <= 0 || mision != LIC_MASK_SN) return 1;
    DWORD ahora = GetTickCount();
    if (g_lic_boost_npc != npc) {                           /* recién se llenó: arranca la espera */
        static int vistas = 0;
        g_lic_boost_npc = npc;
        g_lic_boost_t0 = ahora;
        if (vistas++ < 3) apuntar("  [licencias] Sol Nova: el rival tiene el booster listo; lo usa en %d ms", g_lic_boost_ms);
        return 0;
    }
    if (ahora - g_lic_boost_t0 < (DWORD)g_lic_boost_ms) return 0;
    g_lic_boost_npc = NULL;
    return 1;
}

static void lic_boost_iniciar(void)
{
    static const BYTE fabrica[18] = { 0xF6, 0x86, 0x40, 0x01, 0x00, 0x00, 0x02, 0x74, 0x40,     /* test [esi+140],2 · jz */
                                      0x80, 0xBE, 0x42, 0x01, 0x00, 0x00, 0x01, 0x75, 0x37 };   /* cmp [esi+142],1 · jnz */
    BYTE *s = LICV(0x50A2B9);
    if (g_lic_boost_ms <= 0) return;
    if (memcmp(s, fabrica, sizeof(fabrica))) {
        apuntar("  [licencias] ⛔ 0x50A2B9 (el booster del rival) no es el de fábrica: Lindsey usa el booster al toque");
        return;
    }
    BYTE *c = (BYTE *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!c) return;
    BYTE *q = c;
    *q++ = 0x60;                                                                       /* pushad              */
    *q++ = 0x56;                                                                       /* push esi            */
    *q++ = 0xE8; *(int *)q = (int)((DWORD)lic_npc_boost - ((DWORD)q + 4)); q += 4;    /* call lic_npc_boost  */
    *q++ = 0x83; *q++ = 0xC4; *q++ = 0x04;                                             /* add esp,4           */
    *q++ = 0x85; *q++ = 0xC0;                                                          /* test eax,eax        */
    *q++ = 0x61;                                                                       /* popad (no toca ZF)  */
    *q++ = 0x0F; *q++ = 0x84; *(int *)q = (int)((DWORD)LICV(0x50A302) - ((DWORD)q + 4)); q += 4;   /* jz 0x50A302 */
    *q++ = 0xE9; *(int *)q = (int)((DWORD)LICV(0x50A2CB) - ((DWORD)q + 4)); q += 4;   /* jmp 0x50A2CB (usar) */
    FlushInstructionCache(GetCurrentProcess(), c, 32);
    BYTE p[18];
    FillMemory(p, sizeof(p), 0x90);
    p[0] = 0xE9; *(int *)(p + 1) = (int)((DWORD)c - ((DWORD)s + 5));
    DWORD viejo = 0;
    if (!VirtualProtect(s, sizeof(p), PAGE_EXECUTE_READWRITE, &viejo)) return;
    CopyMemory(s, p, sizeof(p));
    VirtualProtect(s, sizeof(p), viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, sizeof(p));
    apuntar("  [licencias] Sol Nova: el rival usa el booster %d ms después de tenerlo listo", g_lic_boost_ms);
}

static void lic_misiones_iniciar(const char *ini)
{
    BYTE *call = LICV(0x493F8C);
    if (call[0] != 0xE8 || memcmp(LICV(0x48CC10), "\x6A\xFF\x68", 3) || *(DWORD *)LICV(0x493233) != 0xF04) {
        apuntar("  [licencias] ⛔ la lista de misiones no es la esperada: sin misiones de licencia");
        return;
    }
    lic_niveles_sol();                                            /* Novato Sol / Sol (si sol_nivel > 0) y Luna */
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
    {
        char lista[200], *s = lista;
        GetPrivateProfileStringA("licencias", "propio_en", "", lista, sizeof(lista), ini);
        while (*s && g_lic_npropio < 8) {
            while (*s == ' ' || *s == ',') s++;
            if (!*s) break;
            char *fin;
            DWORD v = strtoul(s, &fin, 16);
            if (fin == s) break;
            if (v) g_lic_propio_en[g_lic_npropio++] = v;
            s = fin;
        }
    }
    g_lic_misiones = GetPrivateProfileIntA("licencias", "misiones", 1, ini);
    g_lic_pd_mision = GetPrivateProfileIntA("licencias", "pd_mision", 1, ini);
    g_lic_boost_ms = GetPrivateProfileIntA("licencias", "sol_nova_boost_ms", 1000, ini);   /* 0 = como el juego */
    g_lic_lr_nivel = GetPrivateProfileIntA("licencias", "luna_roja_nivel", 50, ini);
    g_lic_sn_nivel = GetPrivateProfileIntA("licencias", "sol_nova_nivel", 50, ini);
    g_lic_todas = GetPrivateProfileIntA("licencias", "todas_abiertas", 1, ini);
    g_lic_sol_nivel = GetPrivateProfileIntA("licencias", "sol_nivel", 50, ini);          /* 0 = no tocar */
    g_lic_luna_nivel = GetPrivateProfileIntA("licencias", "luna_nivel", 1, ini);         /* 0 = no tocar (40) */
    g_lic_estrella_ver = GetPrivateProfileIntA("licencias", "estrella_ver", 20, ini);
    g_lic_novluna_ver = GetPrivateProfileIntA("licencias", "novato_luna_ver", 30, ini);
    g_lic_luna_ver = GetPrivateProfileIntA("licencias", "luna_ver", 40, ini);
    g_lic_novsol_ver = GetPrivateProfileIntA("licencias", "novato_sol_ver", 60, ini);
    g_lic_sol_ver = GetPrivateProfileIntA("licencias", "sol_ver", 70, ini);
    g_lic_posiciones = GetPrivateProfileIntA("licencias", "posiciones", 1, ini);
    g_lic_perfil_icono = GetPrivateProfileIntA("licencias", "perfil_icono", 1, ini);
    g_lic_perfil_dx = (int)GetPrivateProfileIntA("licencias", "perfil_dx", -77, ini);
    g_lic_perfil_dy = (int)GetPrivateProfileIntA("licencias", "perfil_dy", -24, ini);
    g_lic_carrera_dx = (int)GetPrivateProfileIntA("licencias", "carrera_dx", 1, ini);
    g_lic_carrera_dy = (int)GetPrivateProfileIntA("licencias", "carrera_dy", -1, ini);
    g_lic_carrera_esc = GetPrivateProfileIntA("licencias", "carrera_escala", 100, ini);
    if (g_lic_carrera_esc < 50 || g_lic_carrera_esc > 300) g_lic_carrera_esc = 100;
    g_lic_sol_que = GetPrivateProfileIntA("licencias", "sol_que", 1, ini);   /* 2 = parchear 0x484A40: TUMBA EL LOBBY */
    g_lic_ver_llam = GetPrivateProfileIntA("licencias", "ver_llamadores", 1, ini);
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
        /* de quién es cada ícono: el slot, el panel y la fila de 6 (stub: mov [g_lic_fila],edi · slm_licencia(&x) ·
         * jmp 0x413B20). ★ 17-dic: slm_licencia (tarjeta_bruma.c) la corre si el fondo del asiento lo pide (d3d9_slots.ini) */
        static const BYTE e_slot[6] = { 0x8D, 0x81, 0xC4, 0x1F, 0x00, 0x00 };      /* 0x44B3E0 lea eax,[ecx+1FC4] */
        if (!memcmp(LICV(0x44B3E0), e_slot, 6) && lic_pisar_call(0x44B424, 0x44B1E0, lic_slot, "el slot")) quien |= 1;
        if (lic_pisar_call(0x44B766, 0x44B430, lic_panel, "el panel")) quien |= 2;
        g_lic_stub = (BYTE *)VirtualAlloc(NULL, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        if (g_lic_stub) {
            BYTE *q = g_lic_stub;
            *q++ = 0x89; *q++ = 0x3D; *(DWORD *)q = (DWORD)&g_lic_fila; q += 4;             /* mov [g_lic_fila],edi */
            *q++ = 0x51;                                                                    /* push ecx */
            *q++ = 0x8D; *q++ = 0x44; *q++ = 0x24; *q++ = 0x08;                             /* lea eax,[esp+8] = &x (y le sigue) */
            *q++ = 0x50;                                                                    /* push eax */
            *q++ = 0xE8; *(int *)q = (int)((DWORD)slm_licencia - ((DWORD)q + 4)); q += 4;   /* call slm_licencia */
            *q++ = 0x83; *q++ = 0xC4; *q++ = 0x04;                                          /* add esp,4 */
            *q++ = 0x59;                                                                    /* pop ecx */
            *q++ = 0xE9; *(int *)q = (int)((DWORD)LICV(0x413B20) - ((DWORD)q + 4)); q += 4;  /* jmp 0x413B20 */
            FlushInstructionCache(GetCurrentProcess(), g_lic_stub, 32);
            if (lic_pisar_call(0x598E82, 0x413B20, g_lic_stub, "la fila de 6")) quien |= 4;
        }
        /* ★ 07-dic: quién la tiene = los bits 0x08/0x10 del rel6, en las dos llamadas a 0x484A40 que saben de quién es.
         *   stub: push ecx · lea eax,[apodo] · push de_donde · push eax · push [rel6] · call lic_anotar · add esp,0xC ·
         *         pop ecx · jmp 0x484A40   (al entrar: [esp+4] rel4, [esp+8] exp, [esp+0xC] rel6) */
        static const DWORD llam[4] = { 0x5E8914, 0x44DC47, 0x5EF8D7, 0x5F022D };
        static const char *const que[4] = { "el FF0C", "la actualización por apodo", "el perfil (FF40)", "el perfil (FF40 bis)" };
        for (int k = 0; k < 4; k++) {
            BYTE *s = (BYTE *)VirtualAlloc(NULL, 48, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (!s) break;
            BYTE *q = s;
            *q++ = 0x51;                                                                    /* push ecx                 exp en [esp+0xC], rel6 en [esp+0x10] */
            *q++ = 0x8D; *q++ = 0x54; *q++ = 0x24; *q++ = 0x0C;                             /* lea edx,[esp+0xC] = &exp */
            *q++ = 0x52;                                                                    /* push edx (arg 4)         rel6 en [esp+0x14] */
            if (k == 1) { *q++ = 0x8D; *q++ = 0x87; *(DWORD *)q = 0x1FC8; q += 4; }              /* lea eax,[edi+0x1FC8] */
            else { *q++ = 0x8D; *q++ = 0x84; *q++ = 0x24; *(DWORD *)q = (k == 0 ? 0x164 : 0x118) + 0x18; q += 4; }
                                                                                            /* lea eax,[esp+X+0x18] = [esp+X] del llamador (X: FF0C 0x164, perfil 0x118) */
            *q++ = 0x6A; *q++ = (BYTE)k;                                                    /* push de_donde (arg 3)    rel6 en [esp+0x18] */
            *q++ = 0x50;                                                                    /* push eax = apodo (arg 2) rel6 en [esp+0x1C] */
            *q++ = 0xFF; *q++ = 0x74; *q++ = 0x24; *q++ = 0x1C;                             /* push [esp+0x1C] = rel6 (arg 1) */
            *q++ = 0xE8; *(int *)q = (int)((DWORD)lic_anotar - ((DWORD)q + 4)); q += 4;     /* call lic_anotar */
            *q++ = 0x83; *q++ = 0xC4; *q++ = 0x10;                                          /* add esp,0x10 */
            *q++ = 0x59;                                                                    /* pop ecx */
            *q++ = 0xE9; *(int *)q = (int)((DWORD)LICV(0x484A40) - ((DWORD)q + 4)); q += 4; /* jmp 0x484A40 */
            FlushInstructionCache(GetCurrentProcess(), s, 48);
            if (lic_pisar_call(llam[k], 0x484A40, s, que[k])) quien |= 8 << k;
        }
    }
    if (g_lic_misiones) lic_misiones_iniciar(ini);
    lic_pd_mision_iniciar();
    if (g_lic_misiones) lic_retrato_iniciar();
    if (g_lic_misiones) lic_boost_iniciar();
    if (g_lic_misiones && !g_lic_por_nivel) {
        HANDLE h = CreateThread(NULL, 0, lic_hilo_tarjetas, NULL, 0, NULL);
        if (h) CloseHandle(h);
    }
    apuntar("  [licencias] ok: %s · quién la tiene: FF0C %s, por apodo %s, perfil %s/%s · dueños: slot %s, panel %s, fila %s · Luna Roja %d cuadros/%d ms · Sol Nova %d cuadros/%d ms (hasta nv %d)",
            g_lic_por_nivel ? "POR NIVEL (prototipo)" : "las que se ganan con misión",
            (quien & 8) ? "sí" : "NO", (quien & 16) ? "sí" : "NO", (quien & 32) ? "sí" : "NO", (quien & 64) ? "sí" : "NO",
            (quien & 1) ? "sí" : "NO", (quien & 2) ? "sí" : "NO", (quien & 4) ? "sí" : "NO",
            g_lic_lr_n, g_lic_lr_ms, g_lic_sn_n, g_lic_sn_ms, g_lic_sn_hasta);
}
