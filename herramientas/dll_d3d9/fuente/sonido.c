/* sonido.c — (98) MÁS LUGAR PARA LOS SONIDOS: los canales de Miles de 2000 a 6000 (22-oct-2026)
 *
 * ★ POR QUÉ (la caja negra 0x5738E7, `documentacion/CAJAS_NEGRAS_2026-10-22.md` §2.2-§2.3): el COOPERATIVO carga de una
 *   el BGM y TODOS los `<EFFECT>` de sus 3 canciones como samples de Miles. El juego abre Miles con 2000 canales
 *   (= samples que se pueden reservar): de sobra para las canciones de fábrica (mediana 6 sonidos), pero las importadas
 *   traen uno por nota («Luz de Luna» 685 = 756) y con eso el BGM de la canción siguiente queda con handle 0 y la sala
 *   entera se cae en 0x5738D0. Reproducido en local con la sala de prod (6 de 6 caídos) y medido con una sonda.
 *
 *   El juego, al armar el sonido (0x6431B0, cuando arranca, DESPUÉS de este DllMain):
 *       0x6431C4  68 D0 07 00 00   push 0x7D0          ← 2000 canales
 *       0x6431C9  6A 01            push 1              (DIG_MIXER_CHANNELS)
 *       0x6431CB  FF 15 EC 34 87 00 call AIL_set_preference
 *       ...       AIL_open_digital_driver(44100, 16, 2, 0)
 *   ⇒ se cambia el inmediato por [sonido] canales (6000 por defecto). Como d3d9.dll es un import FIJO del exe, esto
 *     corre antes de que el juego abra el sonido: no hay que cerrar ni reabrir el driver.
 *   ★ El otro server (SpaceWander, `rnr_plugin/Extra.dll`, `[Sonido] Canales`) usa el mismo número, 6000, pero
 *     reabriendo el driver ya abierto. El 2019 sin optimizar también abre con 2000 (0xF0F608).
 *   Peor caso con 6000: tres canciones de 756 + sus BGM + lo del lobby ≈ 5000. El tope del server (97,
 *   `CHASE_EFECTOS_TOPE`) sigue de red para los clientes con la dll vieja.
 *
 *   [sonido] canales=6000 en d3d9_proxy.ini (2000..14000; 0 = como de fábrica). */

static void sonido_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    int n = (int)GetPrivateProfileIntA("sonido", "canales", 6000, ini);
    if (n == 0) {
        apuntar("  [sonido] canales=0: Miles con los 2000 canales de fábrica");
        return;
    }
    if (n < 2000) n = 2000;
    if (n > 14000) n = 14000;
    static const BYTE esperado[5] = { 0x68, 0xD0, 0x07, 0x00, 0x00 };
    BYTE nuevo[5] = { 0x68, (BYTE)n, (BYTE)(n >> 8), 0x00, 0x00 };
    if (escribir_bytes(0x6431C4, esperado, nuevo, 5, "sonido: canales de Miles"))
        apuntar("  [sonido] ★ Miles con %d canales (de fábrica 2000): el cooperativo no se queda sin lugar", n);
}

/* ═══ SONDA DE LA MÚSICA (04-dic-2026) ══════════════════════════════════════════
 *   «al chocar con un cono la música retrocede ~1 s y la canción se descuadra» (casi todas las canciones).
 *   Se anota CADA vez que el juego mueve la música (AIL_set_stream/sample_ms_position) o le cambia la
 *   velocidad (…_playback_rate): de qué ms a qué ms y desde dónde lo llama (las direcciones de código que hay
 *   en la pila). Se engancha en el IAT del exe (0x873510 / 0x873518 / 0x873550 / 0x873554): no toca código.
 *   [sonido] apagada de fábrica: [sonido] sonda=1 la prende. */
typedef void (__stdcall *sn_fn2)(void *, int);
typedef void (__stdcall *sn_fnpos)(void *, int *, int *);
static sn_fn2 sn_set_stream_pos, sn_set_stream_rate, sn_set_sample_pos, sn_set_sample_rate;
static int sn_cuenta = 0;
static void *sn_ult_h[8]; static int sn_ult_rate[8];

static void sn_pila(char *sal, int tam, DWORD *desde)
{
    int k = 0, n = 0;
    sal[0] = 0;
    for (int i = 0; i < 24 && k < 4; i++) {
        DWORD v = desde[i];
        if (v >= 0x401000 && v < 0x870000) {
            n += wsprintfA(sal + n, " 0x%06X", v); k++;
            if (n > tam - 12) break;
        }
    }
}

static void sn_pos(const char *que, void *h, int ms, DWORD *pila)
{
    /* ⚠ 04-dic: NO se le pregunta nada a Miles (preguntar la posición de cada sonido al cargar tiró el juego) */
    static DWORD t0;
    if (ms == 0 || sn_cuenta >= 400) return;          /* los «volver a 0» de la carga no interesan */
    if (!t0) t0 = GetTickCount();
    char p[64]; sn_pila(p, sizeof p, pila);
    sn_cuenta++;
    apuntar("  [musica] %s %p: a %d ms (t=%u ms) · pila:%s", que, h, ms, (unsigned)(GetTickCount() - t0), p);
}
static void __stdcall sn_mi_stream_pos(void *h, int ms) { sn_pos("STREAM", h, ms, (DWORD *)&ms + 1); sn_set_stream_pos(h, ms); }
static void __stdcall sn_mi_sample_pos(void *h, int ms) { sn_pos("SAMPLE", h, ms, (DWORD *)&ms + 1); sn_set_sample_pos(h, ms); }
static void sn_rate(const char *que, void *h, int r, DWORD *pila)
{
    int i, libre = -1;
    for (i = 0; i < 8; i++) { if (sn_ult_h[i] == h) break; if (!sn_ult_h[i] && libre < 0) libre = i; }
    if (i == 8) { i = libre >= 0 ? libre : (int)(((DWORD)h >> 4) & 7); sn_ult_h[i] = h; sn_ult_rate[i] = -1; }
    if (sn_ult_rate[i] == r) return;
    sn_ult_rate[i] = r;
    if (sn_cuenta < 400) {
        char p[64]; sn_pila(p, sizeof p, pila);
        sn_cuenta++;
        apuntar("  [musica] %s %p: velocidad %d Hz · pila:%s", que, h, r, p);
    }
}
static void __stdcall sn_mi_stream_rate(void *h, int r) { sn_rate("STREAM", h, r, (DWORD *)&r + 1); sn_set_stream_rate(h, r); }
static void __stdcall sn_mi_sample_rate(void *h, int r)  { sn_rate("SAMPLE", h, r, (DWORD *)&r + 1); sn_set_sample_rate(h, r); }

static int sn_iat(DWORD va, void *mio, void **orig, HMODULE mss)
{
    void **slot = (void **)((BYTE *)GetModuleHandleA(NULL) + (va - 0x400000));
    MEMORY_BASIC_INFORMATION mb;
    if (!*slot || !VirtualQuery(*slot, &mb, sizeof mb) || (HMODULE)mb.AllocationBase != mss) return 0;
    DWORD viejo;
    if (!VirtualProtect(slot, 4, PAGE_READWRITE, &viejo)) return 0;
    *orig = *slot; *slot = mio;
    VirtualProtect(slot, 4, viejo, &viejo);
    return 1;
}

static void sonido_sonda_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta); lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("sonido", "sonda", 0, ini)) return;
    HMODULE mss = GetModuleHandleA("mss32.dll");
    if (!mss) { apuntar("  [musica] ⛔ sonda: mss32.dll no está cargada"); return; }
    int ok = sn_iat(0x873510, (void *)sn_mi_stream_pos,  (void **)&sn_set_stream_pos, mss)
           + sn_iat(0x873518, (void *)sn_mi_stream_rate, (void **)&sn_set_stream_rate, mss)
           + sn_iat(0x873550, (void *)sn_mi_sample_pos,  (void **)&sn_set_sample_pos, mss)
           + sn_iat(0x873554, (void *)sn_mi_sample_rate, (void **)&sn_set_sample_rate, mss);
    apuntar("  [musica] sonda de la música: %d de 4 enganches%s", ok, ok == 4 ? "" : " ⚠");
}
