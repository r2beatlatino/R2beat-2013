/* mision_nueva.c — PROTOTIPO: una misión nº 20 en la lista de misiones (04-dic-2026)
 *
 *   El exe arma sus 19 misiones A MANO en 0x492990 (llamada una vez desde 0x493F8C, dentro del constructor del
 *   jugador 0x493BB0, que guarda el jugador en [0x9314E0]). Cada una: registro de 0x7C con 0x48CC10
 *   (máscara, tipo, nivel, 4 textos, orden), lo copia a la lista [jugador+0x3C] con 0x491B60 (sobre jugador+0x30)
 *   y destruye el temporal con 0x414DE0. La pantalla (cAddMissionRoom, 0x4ACF60/0x4AC190) recorre esa lista sin
 *   tope (páginas de 12) y carga rnr_mission/<máscara>.bmp y <máscara>_done.bmp; el guion es
 *   rnr_script/mission/<máscara>.txt (0x5465C0). Doc: R2BEAT_RESEARCH/MISSIONS.md.
 *   1 · Se envuelve la llamada de 0x493F8C: corre la de fábrica y se agrega la nueva con las MISMAS funciones.
 *       Los textos van directo al constructor (no hace falta tocar mission.csv).
 *   2 · disponible=1 enciende el bit 2 del estado (+3) = «se puede jugar» (lo que pone el exe al desbloquearla).
 *   3 · El guion: si la carpeta de la ruta («rnr_script», hasta la PRIMERA «/») está en el mapa 0xA074A4, el
 *       abridor 0x67A360 busca SÓLO en los paks de ese mapa y, si no está, falla sin mirar la lista general.
 *       Al mapa entra sólo lo montado con 0x67AE70(ruta, 1) cuyo nombre contenga «rnr_script» (así el exe monta
 *       rnr_script.pak en 0x407185). Por eso el guion va en rnr_script_mision_nueva.pak y lo montamos igual.
 *   4 · Hecha o no: el server NO la guarda por nibble (la 0x40 caería en el grupo de 0x10/0x20/0x30). Un hilo
 *       espera la sesión del jugador ([0x9314E0] +0x7C usn, +0x1C8 vcode), pregunta `FFFC [usn][vcode]` por el
 *       canal del selector (sp_pedir) y, si el server la tiene hecha, enciende el bit «hecha» del estado (+3, valor 1).
 *   Perillas: [mision_nueva] activo=1 · mascara=64 · tipo=3 · nivel=0 · orden=0 · disponible=1
 *             titulo= · objetivo= · premio= · cartel=   (texto ANSI; «\n» = salto de línea)
 */
#define MNV(x) (g_mn_base + ((DWORD)(x) - 0x400000))

typedef void *(__fastcall *F_MN_CREAR)(void *self, void *edx, DWORD mascara, DWORD tipo, DWORD nivel,
                                       const char *a, const char *b, const char *c, const char *d, DWORD orden);
typedef void (__fastcall *F_MN_AGREGAR)(void *lista, void *edx, void *registro);
typedef void (__fastcall *F_MN_BORRAR)(void *registro, void *edx);
typedef void (__fastcall *F_MN_ARMAR)(void *jugador, void *edx);
typedef int (__cdecl *F_MN_MONTAR)(const char *ruta, int registrar);

static BYTE *g_mn_base = NULL;
static DWORD g_mn_mascara = 64, g_mn_tipo = 3, g_mn_nivel = 0, g_mn_orden = 0, g_mn_disponible = 1;
static char g_mn_pak[MAX_PATH];
static int g_mn_montado = 0;
static char g_mn_titulo[256], g_mn_objetivo[512], g_mn_premio[256], g_mn_cartel[256];

static void mn_globo_navidad(int si);
static void mn_texto(const char *ini, const char *clave, const char *defecto, char *dst, int n)
{
    char tmp[512];
    GetPrivateProfileStringA("mision_nueva", clave, defecto, tmp, sizeof(tmp), ini);
    int j = 0;
    for (int i = 0; tmp[i] && j < n - 1; i++) {
        if (tmp[i] == '\\' && tmp[i + 1] == 'n') { dst[j++] = '\n'; i++; }
        else dst[j++] = tmp[i];
    }
    dst[j] = 0;
}

static int mn_esta(BYTE *jugador)
{
    BYTE *p = *(BYTE **)(jugador + 0x3C), *fin = *(BYTE **)(jugador + 0x40);
    if (!p || !fin || fin < p) return 0;
    for (; p + 0x7C <= fin; p += 0x7C)
        if (*(WORD *)p == (WORD)g_mn_mascara) return 1;
    return 0;
}

static int mn_agregar(BYTE *jugador)
{
    if (!jugador || mn_esta(jugador)) return 0;
    BYTE tmp[0x7C];
    ZeroMemory(tmp, sizeof(tmp));
    ((F_MN_CREAR)MNV(0x48CC10))(tmp, NULL, g_mn_mascara, g_mn_tipo, g_mn_nivel,
                                g_mn_titulo, g_mn_objetivo, g_mn_premio, g_mn_cartel, g_mn_orden);
    ((F_MN_AGREGAR)MNV(0x491B60))(jugador + 0x30, NULL, tmp);
    ((F_MN_BORRAR)MNV(0x414DE0))(tmp, NULL);                           /* como el exe tras cada misión */
    BYTE *fin = *(BYTE **)(jugador + 0x40);
    if (g_mn_disponible && fin && *(WORD *)(fin - 0x7C) == (WORD)g_mn_mascara) fin[-0x7C + 3] |= 2;
    return 1;
}

/* monta el pak del guion en el mapa de rnr_script (una sola vez, después de que el exe montó rnr_script.pak) */
static void mn_montar_guion(void)
{
    static const BYTE e_montar[7] = { 0x80, 0x3D, 0x95, 0x72, 0xA0, 0x00, 0x00 };  /* cmp byte [0xA07295],0 */
    if (g_mn_montado || !g_mn_pak[0]) return;
    g_mn_montado = 1;
    if (memcmp(MNV(0x67AE70), e_montar, 7)) {
        apuntar("  [mision_nueva] ⛔ el montador de paks (0x67AE70) no es el de fábrica: el guion no se monta");
        return;
    }
    if (*(DWORD *)MNV(0xA074C0) == 0) {
        apuntar("  [mision_nueva] ⚠ el mapa de rnr_script está vacío (¿no se montó rnr_script.pak?): no monto el guion");
        return;
    }
    if (GetFileAttributesA(g_mn_pak) == INVALID_FILE_ATTRIBUTES) {
        apuntar("  [mision_nueva] ⚠ no está %s: la misión no tendrá guion", g_mn_pak);
        return;
    }
    int r = ((F_MN_MONTAR)MNV(0x67AE70))(g_mn_pak, 1);
    apuntar("  [mision_nueva] guion: %s montado en el mapa de rnr_script -> %s", g_mn_pak, r ? "ok" : "⛔ FALLÓ");
}

static void __fastcall mn_armar(void *jugador, void *edx)
{
    mn_montar_guion();
    (void)edx;
    ((F_MN_ARMAR)MNV(0x492990))(jugador, NULL);                       /* las 19 de fábrica */
    int n = mn_agregar((BYTE *)jugador);
    BYTE *j = (BYTE *)jugador;
    apuntar("  [mision_nueva] lista de misiones: +%d (máscara 0x%X) -> %d en total", n, g_mn_mascara,
            (int)((*(BYTE **)(j + 0x40) - *(BYTE **)(j + 0x3C)) / 0x7C));
}

/* ── 4 · ¿ya la hizo? (FFFC por el canal del selector; ver servidor/misiones.py responder_propias) ── */
static int mn_hecha_en_lista(BYTE *jugador)
{
    BYTE *p = *(BYTE **)(jugador + 0x3C), *fin = *(BYTE **)(jugador + 0x40);
    if (!p || !fin || fin < p || !fl_leible(p, (SIZE_T)(fin - p))) return 0;
    for (; p + 0x7C <= fin; p += 0x7C)
        if (*(WORD *)p == (WORD)g_mn_mascara) {
            if (p[3] & 1) return 2;                                      /* ya estaba */
            p[3] |= 1;
            return 1;
        }
    return 0;
}

/* 6 · La pantalla REAL de «Misión Cumplida» (cPopup_MissionResult, miembro +0x32C8 del gestor de UI [0x9314B4]):
 *     el fin de una misión (0x4EC5B5) hace  0x42AE30(ui, texto, ítem)  y después  0x4233A0(ui, "", 0x31, 0,0,0,0)
 *     (0x3C si hay ítem a elegir). Acá se llama igual cuando el server avisa (FFFD) que la misión coop terminó.
 *     ⚠ es UI: tiene que correr en el hilo del juego -> el hilo nuestro manda un mensaje a la ventana. */
#define MN_WM_CUMPLIDA (WM_APP + 0x3D20)
typedef void (__fastcall *F_MN_RES_TEXTO)(void *ui, void *edx, const char *texto, int item);
typedef void (__fastcall *F_MN_POPUP)(void *ui, void *edx, const char *texto, int tipo, void *cb, int a, int b, int c);
static char g_mn_fin_texto[200];
static DWORD g_mn_fin_rc = 0, g_mn_fin_item = 0;
static volatile BYTE g_mn_nuestro = 0;                 /* 04-dic: el popup abierto es el de NUESTRA mision */

/* "Una vez mas" (boton +0x24 de cPopup_MissionResult) reintenta una mision NORMAL (0x429A17..): con la nuestra el juego
 * se quedaba en la pantalla del final (04-dic). Con nuestro popup: no se dibuja (el render de 0x42A64C) y, si igual
 * llega el click, hace lo de "Salir" (0x429D0F). Con el popup de una mision normal, todo como de fabrica. */
static void mn_boton_unavez(void)
{
    static const BYTE e_click[6] = { 0x8B, 0x0D, 0xE4, 0x14, 0x93, 0x00 };
    static const BYTE e_dib[5]   = { 0xE8, 0xCF, 0xB2, 0x25, 0x00 };
    if (memcmp(MNV(0x429A17), e_click, 6) || memcmp(MNV(0x42A64C), e_dib, 5)) {
        apuntar("  [mision_nueva] el popup no es el de fabrica: el boton Una vez mas queda como esta");
        return;
    }
    BYTE *cv = (BYTE *)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!cv) return;
    DWORD fl = (DWORD)&g_mn_nuestro, k = 0;
    BYTE *a = cv;                                         /* cueva del click */
    a[k++] = 0x80; a[k++] = 0x3D; *(DWORD *)(a + k) = fl; k += 4; a[k++] = 0x00;      /* cmp byte [fl],0 */
    a[k++] = 0x74; a[k++] = 0x0C;                                                       /* je orig        */
    a[k++] = 0xC6; a[k++] = 0x05; *(DWORD *)(a + k) = fl; k += 4; a[k++] = 0x00;      /* mov byte [fl],0 */
    a[k++] = 0xE9; *(DWORD *)(a + k) = (DWORD)MNV(0x429D0F) - (DWORD)(a + k + 4); k += 4;   /* jmp Salir */
    memcpy(a + k, e_click, 6); k += 6;                                                  /* orig           */
    a[k++] = 0xE9; *(DWORD *)(a + k) = (DWORD)MNV(0x429A1D) - (DWORD)(a + k + 4); k += 4;
    BYTE *b = cv + 32; k = 0;                             /* cueva del dibujo */
    b[k++] = 0x80; b[k++] = 0x3D; *(DWORD *)(b + k) = fl; k += 4; b[k++] = 0x00;
    b[k++] = 0x75; b[k++] = 0x05;                                                       /* jne no dibujar */
    b[k++] = 0xE9; *(DWORD *)(b + k) = (DWORD)MNV(0x685920) - (DWORD)(b + k + 4); k += 4;
    b[k++] = 0xC2; b[k++] = 0x0C; b[k++] = 0x00;                                        /* ret 0xC        */
    DWORD viejo;
    if (!VirtualProtect(MNV(0x429A17), 6, PAGE_EXECUTE_READWRITE, &viejo)) return;
    BYTE *p = MNV(0x429A17);
    p[0] = 0xE9; *(DWORD *)(p + 1) = (DWORD)a - (DWORD)(p + 5); p[5] = 0x90;
    VirtualProtect(p, 6, viejo, &viejo);
    if (!VirtualProtect(MNV(0x42A64C), 5, PAGE_EXECUTE_READWRITE, &viejo)) return;
    p = MNV(0x42A64C);
    *(DWORD *)(p + 1) = (DWORD)b - (DWORD)(p + 5);
    VirtualProtect(p, 5, viejo, &viejo);
    apuntar("  [mision_nueva] ok: en nuestro popup no esta Una vez mas (si llega el click, es Salir)");
}      /* 04-dic: el premio que va en el circulo */
typedef void (__fastcall *F_MN_RCOIN)(void *ui, void *edx, int rcoin);

static void mn_mostrar_cumplida(void)
{
    static const BYTE e_texto[8] = { 0x8B, 0x54, 0x24, 0x04, 0x56, 0x8B, 0xC2, 0x57 };
    static const BYTE e_popup[8] = { 0x83, 0xEC, 0x08, 0x53, 0x56, 0x8B, 0xF1, 0x80 };
    void *ui = *(void **)MNV(0x9314B4);
    if (!ui || memcmp(MNV(0x42AE30), e_texto, 8) || memcmp(MNV(0x4233A0), e_popup, 8)) {
        apuntar("  [mision_nueva] la pantalla de Mision Cumplida no es la de fabrica (o no hay UI): no se abre");
        return;
    }
    /* el circulo: el item raro (0x42ACC0 dibuja rnr_item/<id>.tga y su nombre) o, sin item, la imagen de RCoin con
     * "<n> Rcoin" (0x42AE80, la que usa el fin de mision de fabrica en 0x5D9A40). Con 0 y nada mas quedaba la
     * imagen vieja de otra pantalla (el "9 %" del 04-dic). */
    static const BYTE e_rcoin[6] = { 0x81, 0xEC, 0x04, 0x02, 0x00, 0x00 };
    ((F_MN_RES_TEXTO)MNV(0x42AE30))(ui, NULL, g_mn_fin_texto, (int)g_mn_fin_item);
    if (!g_mn_fin_item && g_mn_fin_rc && !memcmp(MNV(0x42AE80), e_rcoin, 6))
        ((F_MN_RCOIN)MNV(0x42AE80))(ui, NULL, (int)g_mn_fin_rc);
    /* el saldo que se ve (como 0x5D9A45: [usuario+0x2D8] guardado con xor 0x1FEF); el de verdad ya lo sumo el server */
    BYTE *u = *(BYTE **)MNV(0x9314E0);
    if (g_mn_fin_rc && u && fl_leible(u + 0x2D8, 4)) {
        DWORD v = *(DWORD *)(u + 0x2D8) ^ 0x1FEF;
        *(DWORD *)(u + 0x2D8) = (v + g_mn_fin_rc) ^ 0x1FEF;
    }
    g_mn_nuestro = 1;
    ((F_MN_POPUP)MNV(0x4233A0))(ui, NULL, "", 0x31, NULL, 0, 0, 0);
    apuntar("  [mision_nueva] ok: pantalla de Mision Cumplida abierta (RCoin %u, item %u)", g_mn_fin_rc, g_mn_fin_item);
}

static int mn_quiere_ventana(void) { return 1; }

/* ★ 04-dic: EL CANDADO. Tras cobrar, el server dice (FFFC, al final) cuántos segundos faltan para volver a jugarla.
 *   Mientras tanto se APAGA el bit «se puede jugar» (estado +3, valor 2) = la tarjeta con el candado de fábrica, sin
 *   click; y el texto del premio (+0x40) lleva la cuenta regresiva. Al llegar a 0, vuelve todo. En el hilo del juego
 *   (el texto es un std::string del exe: se reasigna con su propia función 0x401F40). */
#define MN_WM_CANDADO (WM_APP + 0x3D21)
typedef void (__fastcall *F_MN_ASIGNAR)(void *str, void *edx, const char *texto, int largo);
static volatile DWORD g_mn_hasta = 0;            /* GetTickCount() en que se renueva (0 = libre) */
static char g_mn_premio_libre[256];
static volatile int g_mn_era_hecha = 0;      /* el server la tiene hecha (el sello vuelve al renovarse) */
/* ★ 07-dic: las licencias Luna Roja (0x0F05 -> 1) / Sol Nova (0x0F06 -> 2) PROPIAS, del mismo FFFC (las misiones
 *   hechas): las usa licencias.c para el ícono y las tarjetas de uno mismo. -1 = el server todavía no contestó. */
static volatile int g_mn_lic_propias = -1;

static void mn_aplicar_candado(void)
{
    static const BYTE e_asignar[4] = { 0x55, 0x8B, 0x6C, 0x24 };   /* push ebp; mov ebp,[esp+..] */
    BYTE *u = *(BYTE **)MNV(0x9314E0);
    if (!u || !fl_leible(u, 0x44)) return;
    BYTE *p = *(BYTE **)(u + 0x3C), *fin = *(BYTE **)(u + 0x40);
    if (!p || !fin || fin < p || !fl_leible(p, (SIZE_T)(fin - p))) return;
    for (; p + 0x7C <= fin; p += 0x7C) {
        if (*(WORD *)p != (WORD)g_mn_mascara) continue;
        DWORD hasta = g_mn_hasta, ahora = GetTickCount();
        char txt[300];
        if (hasta && (int)(hasta - ahora) > 0) {
            DWORD s = (hasta - ahora) / 1000, h = s / 3600, m = (s % 3600) / 60;
            p[3] &= ~3;                    /* sin «se puede jugar» ni el sello de «cumplida»: se ve bloqueada */
            wsprintfA(txt, "Disponible en:\n%lu h %02lu min", h, m);
        } else {
            if (g_mn_disponible) p[3] |= 2;
            if (g_mn_era_hecha) p[3] |= 1;
            lstrcpynA(txt, g_mn_premio_libre, sizeof(txt));
        }
        if (!memcmp(MNV(0x401F40), e_asignar, 4))
            ((F_MN_ASIGNAR)MNV(0x401F40))(p + 0x40, NULL, txt, lstrlenA(txt));
        return;
    }
}

/* ★ el CANDADO DIBUJADO: la lista de misiones (0x4AD2xx) arma la ruta de cada tarjeta con sprintf
 *   "%srnr_mission/%d.bmp" (0x4AD386) y "..._done.bmp" (0x4AD371). Mientras corre la espera, la nuestra pide
 *   rnr_mission/<mascara>_candado.bmp (la tarjeta oscurecida con el candado, en rnr_ui_lt_mision_nueva.pak). */
typedef int (__cdecl *F_MN_SPRINTF)(char *buf, const char *fmt, ...);
static int __cdecl mn_ruta_tarjeta(char *buf, const char *fmt, const char *pre, int n)
{
    DWORD hasta = g_mn_hasta;
    if ((DWORD)n == g_mn_mascara && hasta && (int)(hasta - GetTickCount()) > 0)
        return wsprintfA(buf, "%srnr_mission/%d_candado.bmp", pre, n);
    return ((F_MN_SPRINTF)MNV(0x74F4BA))(buf, fmt, pre, n);
}

static void mn_candado_dibujado(void)
{
    static const DWORD sitios[2] = { 0x4AD371, 0x4AD386 };
    for (int i = 0; i < 2; i++) {
        BYTE *p = MNV(sitios[i]);
        if (p[0] != 0xE8 || (DWORD)(p + 5 + *(int *)(p + 1)) != (DWORD)MNV(0x74F4BA)) {
            apuntar("  [mision_nueva] la ruta de las tarjetas (0x%X) no es la de fabrica: sin candado dibujado", sitios[i]);
            return;
        }
    }
    for (int i = 0; i < 2; i++) {
        BYTE *p = MNV(sitios[i]);
        DWORD viejo;
        if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &viejo)) return;
        *(int *)(p + 1) = (int)((DWORD)mn_ruta_tarjeta - (DWORD)(p + 5));
        VirtualProtect(p, 5, viejo, &viejo);
    }
    apuntar("  [mision_nueva] ok: la tarjeta lleva el candado dibujado mientras corre la espera");
}

/* ═══ ★ 05-dic · LA SALA DE LA MISIÓN NO SE VE ════════════════════════════════════════════════════════════════════
 *   Pedido: «al hacer click a la misión, directo a la carrera». El modo del gorila es de SALA, así que el server la
 *   arma igual y aprieta START en cuanto el cliente entra (su FF13). Lo que queda es ~1,5 s de la sala en pantalla:
 *   mientras la escena activa sea cRoom ([0x9314C0]) y la sala se llame como la de la misión ([mision_nueva] sala=),
 *   la cueva por escena de fluidez.c (0x4989E8) salta el cuadro ENTERO (como un menú sin paso): queda la última
 *   imagen del lobby hasta la pantalla de carga. La lógica y la red siguen (sólo no se dibuja).
 *   El nombre de la sala actual está en el global 0x9E5544 (cp1252).
 *   Red: como mucho `tapar_max_ms` (12 s) por visita a la sala, por si la carrera no arranca. */
static int mn_pisar(DWORD va, const void *nuevo, int n);
static char g_mn_sala[64];
#define MN_SALA_NOMBRE 0x9E5544
static int g_mn_sala_n = 0, g_mn_sala_off = 0;
static DWORD g_mn_tapa_desde = 0;
static BYTE *g_mn_tapa_sala = NULL;
static DWORD g_mn_tapa_max = 12000;
static int g_mn_tapa_visto = 0;
static int g_mn_tras_carrera = 0;   /* 1 = vi la carrera · 2 = estoy en la sala de la vuelta */
static int g_mn_intro_nav;

static int mn_tapar_ahora(void)
{
    if (!g_mn_sala_n || !g_mn_base) return 0;
    BYTE **pe = (BYTE **)MNV(0x9314CC), *sala = *(BYTE **)MNV(0x9314C0);
    BYTE *act = *pe ? *(BYTE **)(*pe + 0xAFFC) : NULL;
    /* ★ 05-dic (test server: «se traba ahí»): sólo ANTES de la carrera. Al volver de ella el cliente pasa por la sala
     *   (FF13) y, tapada, quedaba congelado el último cuadro de la carrera. Vista la carrera -> esa vuelta a la sala no
     *   se tapa; al salir de esa sala (al lobby o a otra carga) se olvida. */
    if (act && act == *(BYTE **)MNV(0x9314C8)) { g_mn_tras_carrera = 1; g_mn_tapa_sala = NULL; return 0; }
    if (!act || !sala || act != sala) {
        if (g_mn_tras_carrera == 2) g_mn_tras_carrera = 0;
        g_mn_tapa_sala = NULL; g_mn_tapa_visto = 0; return 0;
    }
    if (g_mn_tras_carrera) { g_mn_tras_carrera = 2; return 0; }
    if (!g_mn_tapa_visto) {                       /* diagnóstico: una vez por visita a la sala, qué nombre hay */
        g_mn_tapa_visto = 1;
        static int n_diag = 0;
        if (n_diag++ < 6) {
            char t[40]; memcpy(t, MNV(MN_SALA_NOMBRE), 39); t[39] = 0;
            for (int i = 0; t[i]; i++) if ((BYTE)t[i] < 32) t[i] = '.';
            apuntar("  [mision_nueva] sala en pantalla: nombre en 0x9E5544 = [%s] · nav=%d", t, g_mn_intro_nav);
        }
    }
    /* el NOMBRE de la sala en que está: global del exe en 0x9E5544 (cp1252, medido el 05-dic: no está en cRoom);
     *   o el server ya avisó (FFFD byte 10) que es la sala de la misión */
    if (memcmp(MNV(MN_SALA_NOMBRE), g_mn_sala, g_mn_sala_n) && !g_mn_intro_nav) { g_mn_tapa_sala = NULL; return 0; }
    if (g_mn_tapa_sala != sala) {
        g_mn_tapa_sala = sala; g_mn_tapa_desde = GetTickCount();
        if (g_mn_sala_off++ < 3) apuntar("  [mision_nueva] la sala de la misi\xF3n en pantalla: no se dibuja (queda el lobby hasta la carga)");
    }
    return GetTickCount() - g_mn_tapa_desde < g_mn_tapa_max;
}

/* sin fluidez (monitor de 60 Hz) no hay cueva: se pone una sola, en el hilo del juego (MN_WM_TAPAR) */
#define MN_WM_TAPAR (WM_APP + 0x3D22)
static void mn_cueva_propia(void)
{
    static int una = 0;
    if (una || g_flu_cueva || !g_mn_sala_n) return;
    una = 1;
    static const BYTE esp[6] = { 0x8B, 0x8D, 0xFC, 0xAF, 0x00, 0x00 };   /* mov ecx,[ebp+0xAFFC] */
    if (memcmp(MNV(0x4989E8), esp, 6)) { apuntar("  [mision_nueva] \xBF" "0x4989E8 tocado? la sala de la misi\xF3n se ver\xE1"); return; }
    BYTE *c = (BYTE *)VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!c) return;
    int i = flu_cueva_tapar(c, 32);
    memcpy(c + i, esp, 6); i += 6;                                                         /* +21 lo de fábrica */
    c[i++] = 0xE9; *(int *)(c + i) = (int)((DWORD)MNV(0x4989EE) - ((DWORD)c + i + 4)); i += 4;  /* +27 jmp 0x4989EE */
    c[i++] = 0xE9; *(int *)(c + i) = (int)((DWORD)MNV(0x498B3E) - ((DWORD)c + i + 4)); i += 4;  /* +32 jmp 0x498B3E */
    BYTE nue[6] = { 0xE9, 0, 0, 0, 0, 0x90 };
    *(int *)(nue + 1) = (int)((DWORD)c - ((DWORD)MNV(0x4989E8) + 5));
    if (mn_pisar(0x4989E8, nue, 6)) apuntar("  [mision_nueva] ok: cueva propia en 0x4989E8 (sin fluidez): la sala de la misi\xF3n no se ve");
}

/* ★ 06-dic (usuario): «al final podemos presionar ENTER para salir de la misión: el mouse no sale cuando esta misión
 *   termina para darle click». Con NUESTRO popup abierto (g_mn_nuestro, en la carrera), Enter hace lo mismo que el
 *   botón «Salir» de cPopup_MissionResult (0x429D0F..0x429D4B): sólo usa objetos globales, sin el this del popup:
 *     [0x9314E4]->0x40B800(1) (el sonido) · [0x9314B4]->0x417470() (cierra el popup) · [0x9314E0]->0x4885D0()
 *     · ([0x9314C4]+0xC588)->0x49ECE0(1) · [0x9314CC]->0x413730() (vuelve a la sala). */
static BYTE mn_escena(void);
typedef void (__fastcall *F_MN_C1)(void *self, void *edx, int a);
typedef void (__fastcall *F_MN_C0)(void *self, void *edx);
static int mn_salir_con_enter(void)
{
    static const BYTE e_salir[8] = { 0x8B, 0x0D, 0xE4, 0x14, 0x93, 0x00, 0x6A, 0x01 };   /* mov ecx,[0x9314E4]; push 1 */
    if (memcmp(MNV(0x429D0F), e_salir, 8)) {
        apuntar("  [mision_nueva] ⚠ Enter: el «Salir» del popup no es el de fábrica, no lo imito");
        return 0;
    }
    void *son = *(void **)MNV(0x9314E4), *ui = *(void **)MNV(0x9314B4), *jug = *(void **)MNV(0x9314E0);
    BYTE *lob = *(BYTE **)MNV(0x9314C4);
    void *esc = *(void **)MNV(0x9314CC);
    if (!ui || !jug || !lob || !esc) return 0;
    g_mn_nuestro = 0;
    if (son) ((F_MN_C1)MNV(0x40B800))(son, NULL, 1);
    ((F_MN_C0)MNV(0x417470))(ui, NULL);
    ((F_MN_C0)MNV(0x4885D0))(jug, NULL);
    ((F_MN_C1)MNV(0x49ECE0))(lob + 0xC588, NULL, 1);
    ((F_MN_C0)MNV(0x413730))(esc, NULL);
    apuntar("  [mision_nueva] Enter en «Misión Cumplida»: salgo como con el botón Salir");
    return 1;
}

static int mn_mensaje(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)h; (void)wp; (void)lp;
    if (msg == WM_KEYDOWN && wp == VK_RETURN && !(lp & (1 << 30)) && g_mn_nuestro && mn_escena() == 2)
        return mn_salir_con_enter();
    if (msg == MN_WM_TAPAR) { mn_cueva_propia(); return 1; }
    if (msg == MN_WM_CANDADO) { mn_aplicar_candado(); return 1; }
    if (msg != MN_WM_CUMPLIDA) return 0;
    mn_mostrar_cumplida();
    return 1;
}

/* ★ 04-dic: qué escena está ACTIVA ([[0x9314CC]+0xAFFC]): 2 = carrera (cGame [0x9314C8]), 1 = sala (cRoom [0x9314C0]),
 *   0 = otra (lobby, carga). El server la usa para saber que el «Salir» de «Misión Cumplida» ya lo sacó de la sala:
 *   ese botón lo lleva al lobby SIN mandar el FF12 (medido 04-dic 22:27, el server lo seguía teniendo sentado). */
static BYTE mn_escena(void)
{
    BYTE **pe = (BYTE **)MNV(0x9314CC);
    if (!fl_leible(pe, 4) || !*pe || !fl_leible(*pe + 0xAFFC, 4)) return 0xFF;
    void *act = *(void **)(*pe + 0xAFFC);
    if (!act) return 0xFF;
    if (act == *(void **)MNV(0x9314C8)) return 2;
    if (act == *(void **)MNV(0x9314C0)) return 1;
    return 0;
}

/* ★ 06-dic: ¿el server dice que estoy en la SALA DE LA MISIÓN? (byte 10 del FFFD). Sólo ahí se pregunta cada segundo. */
static volatile int g_mn_en_mision = 0;

/* pregunta FFFD [usn][vcode][escena] -> [st][pendiente][rcoin][exp]; si hay uno pendiente, pide la pantalla */
static void mn_preguntar_fin(DWORD usn, unsigned long long vc)
{
    BYTE c[13], r[64];
    *(DWORD *)c = usn;
    *(unsigned long long *)(c + 4) = vc;
    c[12] = mn_escena();
    int n = sp_pedir(0xFD, c, 13, r, sizeof(r));
    if (n >= 11 && r[0] == 0) mn_globo_navidad(r[10] != 0);
    /* ★ 06-dic: sin el byte 10 (un server viejo) se sigue como antes (cada segundo); sin respuesta, no se insiste */
    g_mn_en_mision = (n >= 11 && r[0] == 0) ? r[10] != 0 : (n >= 10 && r[0] == 0);
    if (n < 10 || r[0] != 0 || !r[1]) return;
    DWORD rc = *(DWORD *)(r + 2), ex = *(DWORD *)(r + 6);
    DWORD item = n >= 15 ? *(DWORD *)(r + 11) : 0;
    g_mn_fin_rc = rc; g_mn_fin_item = item;
    if (item && rc) wsprintfA(g_mn_fin_texto, "%s\n+%u RCoin", g_mn_titulo, rc);
    else if (ex) wsprintfA(g_mn_fin_texto, "%s\n+%u EXP", g_mn_titulo, ex);
    else wsprintfA(g_mn_fin_texto, "%s", g_mn_titulo);
    apuntar("  [mision_nueva] el server avisa: mision coop cumplida (+%u RCoin, +%u exp)", rc, ex);
    if (g_ventana) PostMessageA(g_ventana, MN_WM_CUMPLIDA, 0, 0);
    else apuntar("  [mision_nueva] sin ventana enganchada: no puedo abrir la pantalla");
}

static DWORD WINAPI mn_hilo(LPVOID nada)
{
    (void)nada;
    DWORD pedido_usn = 0;
    unsigned long long pedido_vc = 0;
    int hecha = 0, espera = 0;
    DWORD proximo = 0, ult_min = 0xFFFFFFFF;
    for (;;) {
        /* ★ 05-dic: se mira la escena cada 50 ms: al ENTRAR a una sala se le pregunta al server enseguida si es la de
         *   la misión (FFFD byte 10), para taparla desde el primer momento (mn_tapar_ahora). Lo demás, 1 vez por s. */
        {
            static BYTE ant = 0xFF;
            int entro = 0;
            for (int t = 0; t < 20 && !entro; t++) {
                Sleep(50);
                BYTE e = mn_escena();
                entro = e == 1 && ant != 1;
                ant = e;
            }
            BYTE *u0 = entro ? *(BYTE **)MNV(0x9314E0) : NULL;
            if (u0 && fl_leible(u0, 0x1D0) && *(DWORD *)(u0 + 0x7C) && sp_send && g_sp_ip[0]) {
                for (int k = 0; k < 8 && !g_mn_intro_nav && mn_escena() == 1; k++) {
                    mn_preguntar_fin(*(DWORD *)(u0 + 0x7C), *(unsigned long long *)(u0 + 0x1C8));
                    if (!g_mn_intro_nav) Sleep(60);
                }
                continue;
            }
        }
        if (g_mn_nuestro && mn_escena() != 2) g_mn_nuestro = 0;      /* el popup es de la carrera: fuera de ella, no */
        if (espera > 0) { espera--; continue; }
        BYTE *u = *(BYTE **)MNV(0x9314E0);
        if (!u || !fl_leible(u, 0x1D0)) continue;
        DWORD usn = *(DWORD *)(u + 0x7C);
        unsigned long long vc = *(unsigned long long *)(u + 0x1C8);
        if (!usn || !vc) continue;
        {   static int tapar = 0;                      /* ★ 05-dic: ya en el lobby -> fluidez ya decidió si hay cueva */
            if (!tapar && g_ventana && !g_flu_cueva && g_mn_sala_n) { tapar = 1; PostMessageA(g_ventana, MN_WM_TAPAR, 0, 0); }
        }
        {   /* ★ 06-dic: al SALIR de la sala de la misión se vuelve a preguntar el FFFC enseguida (la misión recién ganada) */
            static int ant_en = 0;
            if (ant_en && !g_mn_en_mision) proximo = GetTickCount();
            ant_en = g_mn_en_mision;
        }
        if (usn != pedido_usn || vc != pedido_vc || (int)(GetTickCount() - proximo) >= 0) {
            if (!sp_send && !sp_red_cargar()) { apuntar("  [mision_nueva] ⛔ sin red: no sé si está hecha"); return 0; }
            if (!g_sp_ip[0]) sp_linea_de_comandos();
            if (!g_sp_ip[0]) { apuntar("  [mision_nueva] ⛔ no sé cuál es el server: no sé si está hecha"); return 0; }
            BYTE c[12], r[600];
            *(DWORD *)c = usn;
            *(unsigned long long *)(c + 4) = vc;
            int n = sp_pedir(0xFC, c, 12, r, sizeof(r));
            if (n < 2 || r[0] != 0) {
                apuntar("  [mision_nueva] ⚠ FFFC sin respuesta buena (%d, st %d): reintento en 10 s", n, n >= 1 ? r[0] : -1);
                espera = 10;
                continue;
            }
            hecha = 0;
            int lic = 0;
            for (int i = 0; i < r[1] && 2 + 2 * i + 2 <= n; i++) {
                WORD m = *(WORD *)(r + 2 + 2 * i);
                if (m == (WORD)g_mn_mascara) hecha = 1;
                if (m == 0x0F05) lic |= 1;
                if (m == 0x0F06) lic |= 2;
            }
            if (lic != g_mn_lic_propias)
                apuntar("  [mision_nueva] FFFC: licencias propias %s%s", (lic & 1) ? "Luna Roja " : "",
                        (lic & 2) ? "Sol Nova" : (lic ? "" : "ninguna"));
            g_mn_lic_propias = lic;
            int nuevo = usn != pedido_usn || vc != pedido_vc;
            pedido_usn = usn;
            pedido_vc = vc;
            proximo = GetTickCount() + 60000;          /* ★ 06-dic: era cada 20 s (una conexión al login por jugador) */
            int fo = 2 + 2 * r[1];
            DWORD falta = (n >= fo + 4) ? *(DWORD *)(r + fo) : 0;
            DWORD antes = g_mn_hasta;
            g_mn_hasta = falta ? (GetTickCount() + falta * 1000) | 1 : 0;
            if (nuevo || (!antes) != (!g_mn_hasta))
                apuntar("  [mision_nueva] el server dice: misión 0x%X %s (usn %u)%s", g_mn_mascara, hecha ? "HECHA" : "sin hacer", usn,
                        falta ? " · CANDADO hasta que se renueve" : "");
        }
        /* ★ 06-dic: el FFFD era CADA SEGUNDO para TODOS = una conexión nueva al puerto del login por segundo por jugador
         *   (100 jugadores ≈ 100/s; el 20-nov el login se cayó por archivos abiertos). Sólo hace falta seguido en la sala
         *   de la misión y su carrera (el «¡Misión cumplida!» vence a los 60 s; el «Salir» al lobby se ve con dos
         *   escenas 0 seguidas): ahí cada segundo, como antes. En cualquier otro lado, cada 30 s. Al ENTRAR a una sala
         *   se pregunta enseguida (arriba), así que se sabe al instante si es la de la misión. */
        {
            static DWORD t_fin = 0;
            if (g_mn_en_mision || !t_fin || (int)(GetTickCount() - t_fin) >= 30000) {
                mn_preguntar_fin(usn, vc);
                t_fin = GetTickCount() | 1;
            }
        }
        {   /* el candado y su cuenta: una vez por minuto (o al cambiar de estado) en el hilo del juego */
            DWORD hasta = g_mn_hasta, ahora = GetTickCount();
            DWORD min = (hasta && (int)(hasta - ahora) > 0) ? (hasta - ahora) / 60000 + 1 : 0;
            if (min != ult_min && g_ventana) { ult_min = min; PostMessageA(g_ventana, MN_WM_CANDADO, 0, 0); }
        }
        g_mn_era_hecha = hecha;
        if (hecha && !g_mn_hasta && mn_hecha_en_lista(u) == 1)
            apuntar("  [mision_nueva] ★ marcada como hecha en la lista (estado +3, valor 1)");
    }
}

static void mn_hilo_arrancar(void)
{
    static int una = 0;
    if (una) return;
    una = 1;
    HANDLE h = CreateThread(NULL, 0, mn_hilo, NULL, 0, NULL);
    if (h) CloseHandle(h);
}

static int mn_pisar(DWORD va, const void *nuevo, int n)
{
    DWORD viejo = 0;
    if (!VirtualProtect(MNV(va), n, PAGE_EXECUTE_READWRITE, &viejo)) return 0;
    CopyMemory(MNV(va), nuevo, n);
    VirtualProtect(MNV(va), n, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), MNV(va), n);
    return 1;
}

/* 5 · El globo de Silver al empezar el modo gorila NO es texto: es la imagen rnr_group_racing/ui/groupracing_intro.tga
 *     (rnr_ui_LT014.pak; «Un gorila escapó del zoológico…» con las palabras en color). La carga 0x553939
 *     (push 0x87F794 = "rnr_group_racing/ui/groupracing_intro.spr", cada vez que arranca una carrera del gorila).
 *     ⇒ el push apunta a un texto NUESTRO: el de fábrica, o groupracing_intro_navidad.spr (rnr_ui_lt_mision_nueva.pak)
 *     mientras el server diga (FFFD, byte 10) que el jugador está en la sala de la misión. Las demás carreras, igual. */
#define MN_INTRO_PUSH  0x553939
#define MN_INTRO_VA    0x87F794
static const char k_mn_intro_orig[] = "rnr_group_racing/ui/groupracing_intro.spr";
static const char k_mn_intro_nav[]  = "rnr_group_racing/ui/groupracing_intro_navidad.spr";
static char g_mn_intro[64];
static int g_mn_intro_ok = 0, g_mn_intro_nav = 0;
static void mn_globo_silver(void)
{
    BYTE e[5] = { 0x68, 0, 0, 0, 0 };
    *(DWORD *)(e + 1) = (DWORD)MNV(MN_INTRO_VA);
    if (memcmp(MNV(MN_INTRO_PUSH), e, 5) || memcmp(MNV(MN_INTRO_VA), k_mn_intro_orig, sizeof(k_mn_intro_orig))) {
        apuntar("  [mision_nueva] el globo de Silver (0x553939) no es el de f\xE1" "brica: no se cambia");
        return;
    }
    lstrcpyA(g_mn_intro, k_mn_intro_orig);
    *(DWORD *)(e + 1) = (DWORD)g_mn_intro;
    if (mn_pisar(MN_INTRO_PUSH, e, 5)) {
        g_mn_intro_ok = 1;
        apuntar("  [mision_nueva] ok: el globo de Silver sale de nuestro texto (el de Navidad s\xF3lo en la misi\xF3n)");
    }
}
/* 5b · ★ 05-dic: SILVER DE SANTA, sólo en la misión. El modelo 3D de Silver (el que presenta la carrera del gorila)
 *     se carga en 0x56D114 (push 0x880D04 = "rnr_char/SP/boy_silver/boy_silver.md9"). En la sala de la misión el push
 *     apunta a rnr_char/SP/boy_silver_navidad/boy_silver.md9 (rnr_char_mision_nueva.pak): el mismo modelo con el traje
 *     rojo y los ribetes blancos (las texturas se buscan junto al md9). Si falta el pak, el juego no encuentra el
 *     modelo: por eso sólo se cambia si el archivo de la pak está al lado del exe. */
#define MN_SILVER_PUSH 0x56D114
#define MN_SILVER_VA   0x880D04
static const char k_mn_silver_orig[] = "rnr_char/SP/boy_silver/boy_silver.md9";
static const char k_mn_silver_nav[]  = "rnr_char/SP/boy_silver_navidad/boy_silver.md9";
static char g_mn_silver[64];
static int g_mn_silver_ok = 0;
static void mn_silver_santa(void)
{
    char pak[MAX_PATH];
    lstrcpyA(pak, g_carpeta);
    lstrcatA(pak, "rnr_char_mision_nueva.pak");
    if (GetFileAttributesA(pak) == INVALID_FILE_ATTRIBUTES) {
        apuntar("  [mision_nueva] no est\xE1 rnr_char_mision_nueva.pak: Silver queda como de f\xE1" "brica");
        return;
    }
    BYTE e[5] = { 0x68, 0, 0, 0, 0 };
    *(DWORD *)(e + 1) = (DWORD)MNV(MN_SILVER_VA);
    if (memcmp(MNV(MN_SILVER_PUSH), e, 5) || memcmp(MNV(MN_SILVER_VA), k_mn_silver_orig, sizeof(k_mn_silver_orig))) {
        apuntar("  [mision_nueva] el modelo de Silver (0x56D114) no es el de f\xE1" "brica: no se cambia");
        return;
    }
    lstrcpyA(g_mn_silver, k_mn_silver_orig);
    *(DWORD *)(e + 1) = (DWORD)g_mn_silver;
    if (mn_pisar(MN_SILVER_PUSH, e, 5)) {
        g_mn_silver_ok = 1;
        apuntar("  [mision_nueva] ok: Silver sale de nuestro texto (de Santa s\xF3lo en la misi\xF3n)");
    }
}
static void mn_globo_navidad(int si)
{
    if (!g_mn_intro_ok || si == g_mn_intro_nav) return;
    g_mn_intro_nav = si;
    lstrcpyA(g_mn_intro, si ? k_mn_intro_nav : k_mn_intro_orig);
    if (g_mn_silver_ok) lstrcpyA(g_mn_silver, si ? k_mn_silver_nav : k_mn_silver_orig);
    apuntar("  [mision_nueva] globo de Silver: %s", si ? "el de Navidad (sala de la misi\xF3n)" : "el de f\xE1" "brica");
}

static void mision_nueva_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("mision_nueva", "activo", 1, ini)) {
        apuntar("  [mision_nueva] apagado ([mision_nueva] activo=0)");
        return;
    }
    g_mn_base = (BYTE *)GetModuleHandleA(NULL);
    mn_globo_silver();
    mn_silver_santa();
    mn_boton_unavez();
    mn_candado_dibujado();
    g_mn_mascara    = GetPrivateProfileIntA("mision_nueva", "mascara", 64, ini) & 0xFFFF;
    g_mn_tipo       = GetPrivateProfileIntA("mision_nueva", "tipo", 3, ini) & 0xFF;
    g_mn_nivel      = GetPrivateProfileIntA("mision_nueva", "nivel", 0, ini) & 0xFF;
    g_mn_orden      = GetPrivateProfileIntA("mision_nueva", "orden", 0, ini) & 0xFF;
    g_mn_disponible = GetPrivateProfileIntA("mision_nueva", "disponible", 1, ini);
    /* cp1252: \xED = í, \xF3 = ó, \xA1 = ¡ */
    mn_texto(ini, "titulo", "\xA1Reto de Navidad!", g_mn_titulo, sizeof(g_mn_titulo));
    mn_texto(ini, "objetivo", "Objetivo: \xA1" "Atrapa al mono que\nse rob\xF3 los regalos de Navidad!",
             g_mn_objetivo, sizeof(g_mn_objetivo));
    mn_texto(ini, "premio", "Premio:\n4000 RCoin", g_mn_premio, sizeof(g_mn_premio));
    lstrcpynA(g_mn_premio_libre, g_mn_premio, sizeof(g_mn_premio_libre));
    mn_texto(ini, "cartel", "", g_mn_cartel, sizeof(g_mn_cartel));
    mn_texto(ini, "sala", "Misi\xF3n: \xA1" "Atrapa al gorila!", g_mn_sala, sizeof(g_mn_sala));   /* = MISION_COOP["sala"] */
    g_mn_sala_n = lstrlenA(g_mn_sala);
    g_mn_tapa_max = GetPrivateProfileIntA("mision_nueva", "tapar_max_ms", 12000, ini);

    BYTE *call = MNV(0x493F8C);
    static const BYTE e_mov[2] = { 0x8B, 0xCE };                            /* mov ecx,esi */
    static const BYTE e_fn[3] = { 0x6A, 0xFF, 0x68 };                       /* push -1 · push … */
    static const BYTE e_agregar[5] = { 0x83, 0xEC, 0x08, 0x53, 0x55 };      /* sub esp,8 · push ebx · push ebp */
    if (memcmp(MNV(0x493F8A), e_mov, 2) || call[0] != 0xE8
        || (DWORD)(call + 5 + *(int *)(call + 1)) != (DWORD)MNV(0x492990) || memcmp(MNV(0x492990), e_fn, 3)
        || memcmp(MNV(0x48CC10), e_fn, 3) || memcmp(MNV(0x491B60), e_agregar, 5)
        || *(DWORD *)MNV(0x493233) != 0xF04) {
        apuntar("  [mision_nueva] ⛔ la lista de misiones (0x492990) no es la de fábrica: no se agrega nada");
        return;
    }
    {
        char nombre[MAX_PATH];
        GetPrivateProfileStringA("mision_nueva", "pak_guion", "rnr_script_mision_nueva.pak", nombre, sizeof(nombre), ini);
        if (nombre[0]) { lstrcpyA(g_mn_pak, g_carpeta); lstrcatA(g_mn_pak, nombre); }
    }
    BYTE *jug = *(BYTE **)MNV(0x9314E0);                                 /* la dll llegó tarde */
    if (jug && *(BYTE **)(jug + 0x3C) && *(BYTE **)(jug + 0x40) > *(BYTE **)(jug + 0x3C)) {
        mn_montar_guion();
        int n = mn_agregar(jug);
        apuntar("  [mision_nueva] ok: la lista ya estaba armada, +%d", n);
        mn_hilo_arrancar();
        return;
    }
    BYTE s[5] = { 0xE8, 0, 0, 0, 0 };
    *(int *)(s + 1) = (int)((DWORD)mn_armar - ((DWORD)MNV(0x493F8C) + 5));
    if (mn_pisar(0x493F8C, s, 5)) {
        apuntar("  [mision_nueva] ok: la misión 0x%X entra a la lista cuando el exe la arme", g_mn_mascara);
        mn_hilo_arrancar();
    }
}
