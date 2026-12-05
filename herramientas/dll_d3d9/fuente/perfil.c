/* perfil.c — PERFILADOR DE LA CARRERA (04-dic-2026)
 *   La música se atrasa porque la carrera va a ~43 pasos/s: cGame::vtbl[3] (0x4FBF60, mundo + dibujo) tarda 20-23 ms.
 *   ¿En qué? Un hilo mira cada ~1 ms dónde está el hilo del juego (Suspend + GetThreadContext + Resume) y cada 10 s de
 *   carrera anota: el reparto por MÓDULO (exe, driver de video, d3d9 de sistema, nuestro dll, Miles…) y las 12 zonas
 *   de 256 bytes más visitadas del exe y de nuestro dll (para ubicar la función). Va hasta 6 informes por partida.
 *   Apagado de fábrica: [perfil] activo=1 lo prende (sólo para diagnosticar). Incluido después de fluidez.c (usa f_carrera). */
/* g_pf_hilo (el hilo del juego) lo declara y anota fluidez.c, en la compuerta */
static HMODULE g_pf_yo = NULL;

#define PF_MODS 24
#define PF_ZONAS 4096
typedef struct { HMODULE m; DWORD n; char nom[40]; } PF_MOD;
typedef struct { DWORD dir, n; } PF_ZONA;
static PF_MOD pf_mod[PF_MODS]; static int pf_nmod;
static PF_ZONA pf_z[PF_ZONAS]; static int pf_nz;
static DWORD pf_total, pf_otros;
/* ★ las ESPERAS (el hilo en ntdll): quién la pidió = la primera dirección de retorno en la pila que cae en el exe, en
 *   nuestro dll o en un dll de video/sonido. Se cuentan aparte, por zona de 256 bytes. */
static PF_ZONA pf_ez[1024]; static int pf_nez; static DWORD pf_esperas;
static HMODULE pf_ntdll, pf_exe;
static void pf_ezona(DWORD k)
{
    for (int i = 0; i < pf_nez; i++) if (pf_ez[i].dir == k) { pf_ez[i].n++; return; }
    if (pf_nez < 1024) { pf_ez[pf_nez].dir = k; pf_ez[pf_nez].n = 1; pf_nez++; }
}
static char pf_nom_mod[16][40]; static HMODULE pf_hmod[16]; static int pf_nhm;
static int pf_idx_mod(HMODULE m)
{
    for (int i = 0; i < pf_nhm; i++) if (pf_hmod[i] == m) return i;
    if (pf_nhm >= 16) return -1;
    char ruta[MAX_PATH]; GetModuleFileNameA(m, ruta, MAX_PATH);
    char *b = ruta, *q; for (q = ruta; *q; q++) if (*q == 92 || *q == 47) b = q + 1;
    lstrcpynA(pf_nom_mod[pf_nhm], b, 40); pf_hmod[pf_nhm] = m;
    return pf_nhm++;
}
static int pf_sistema(const char *n)
{
    static const char *s[] = { "ntdll", "KERNEL", "kernel", "win32u", "USER32", "user32", "GDI32", "gdi32", "msvcrt",
                               "ucrt", "combase", "RPCRT4", "sechost", "WINMM", "winmm", NULL };
    for (int i = 0; s[i]; i++) { const char *a = n, *b = s[i]; while (*b && *a == *b) a++, b++; if (!*b) return 1; }
    return 0;
}
static void pf_espera(DWORD esp)
{
    pf_esperas++;
    DWORD *pila = (DWORD *)(ULONG_PTR)esp;
    for (int i = 0; i < 2048; i++) {
        DWORD v;
        if (IsBadReadPtr(pila + i, 4)) break;
        v = pila[i];
        if (v < 0x401000) continue;
        HMODULE m = NULL;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                (LPCSTR)(ULONG_PTR)v, &m) || !m) continue;
        int k = pf_idx_mod(m);
        if (k < 0) continue;
        if (m == pf_exe) { pf_ezona(v & ~0xFFu); return; }
        if (m == g_pf_yo) { pf_ezona(0x80000000u | ((v - (DWORD)(ULONG_PTR)g_pf_yo) & ~0xFFu)); return; }
        if (!pf_sistema(pf_nom_mod[k])) { pf_ezona(0x40000000u | ((DWORD)k << 24) | ((v - (DWORD)(ULONG_PTR)m) & 0xFFFF00u)); return; }
    }
    pf_ezona(0x3FFFFFFFu);
}

static void pf_zona(DWORD dir)
{
    DWORD k = dir & ~0xFFu;
    for (int i = 0; i < pf_nz; i++) if (pf_z[i].dir == k) { pf_z[i].n++; return; }
    if (pf_nz < PF_ZONAS) { pf_z[pf_nz].dir = k; pf_z[pf_nz].n = 1; pf_nz++; }
}

static void pf_anotar(DWORD eip, DWORD esp)
{
    HMODULE m = NULL;
    pf_total++;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCSTR)(ULONG_PTR)eip, &m) || !m) { pf_otros++; return; }
    int i;
    for (i = 0; i < pf_nmod; i++) if (pf_mod[i].m == m) break;
    if (i == pf_nmod) {
        if (pf_nmod >= PF_MODS) { pf_otros++; return; }
        pf_mod[i].m = m; pf_mod[i].n = 0;
        char ruta[MAX_PATH]; GetModuleFileNameA(m, ruta, MAX_PATH);
        char *b = ruta, *q; for (q = ruta; *q; q++) if (*q == 92 || *q == 47) b = q + 1;
        lstrcpynA(pf_mod[i].nom, b, 40);
        pf_nmod++;
    }
    pf_mod[i].n++;
    if (m == pf_ntdll) pf_espera(esp);
    if (m == GetModuleHandleA(NULL)) pf_zona(eip);
    else if (m == g_pf_yo) pf_zona(0x80000000u | (eip - (DWORD)(ULONG_PTR)g_pf_yo));   /* rva del dll, marcada */
}

static void pf_informe(void)
{
    if (!pf_total) return;
    char l[600]; int n = 0;
    n += wsprintfA(l + n, "  [perfil] %lu muestras:", pf_total);
    for (int k = 0; k < pf_nmod && n < 520; k++) {           /* de mayor a menor */
        int mejor = -1;
        for (int i = 0; i < pf_nmod; i++) if (pf_mod[i].n && (mejor < 0 || pf_mod[i].n > pf_mod[mejor].n)) mejor = i;
        if (mejor < 0) break;
        n += wsprintfA(l + n, " %s %lu%%", pf_mod[mejor].nom, pf_mod[mejor].n * 100 / pf_total);
        pf_mod[mejor].n = 0;
    }
    if (pf_otros) wsprintfA(l + n, " · sin módulo %lu%%", pf_otros * 100 / pf_total);
    apuntar("%s", l);
    n = wsprintfA(l, "  [perfil] zonas:");
    for (int k = 0; k < 14 && n < 560; k++) {
        int mejor = -1;
        for (int i = 0; i < pf_nz; i++) if (pf_z[i].n && (mejor < 0 || pf_z[i].n > pf_z[mejor].n)) mejor = i;
        if (mejor < 0) break;
        DWORD d = pf_z[mejor].dir;
        if (d & 0x80000000u) n += wsprintfA(l + n, " dll+%05X %lu%%", d & 0x7FFFFFFF, pf_z[mejor].n * 100 / pf_total);
        else n += wsprintfA(l + n, " %06X %lu%%", d, pf_z[mejor].n * 100 / pf_total);
        pf_z[mejor].n = 0;
    }
    apuntar("%s", l);
    if (pf_esperas) {
        n = wsprintfA(l, "  [perfil] quién espera (%lu en ntdll):", pf_esperas);
        for (int k = 0; k < 12 && n < 540; k++) {
            int mejor = -1;
            for (int i = 0; i < pf_nez; i++) if (pf_ez[i].n && (mejor < 0 || pf_ez[i].n > pf_ez[mejor].n)) mejor = i;
            if (mejor < 0) break;
            DWORD d = pf_ez[mejor].dir, pc = pf_ez[mejor].n * 100 / pf_esperas;
            if (d == 0x3FFFFFFFu) n += wsprintfA(l + n, " ¿? %lu%%", pc);
            else if (d & 0x80000000u) n += wsprintfA(l + n, " dll+%05X %lu%%", d & 0x7FFFFFFF, pc);
            else if (d & 0x40000000u) n += wsprintfA(l + n, " %s+%05X %lu%%", pf_nom_mod[(d >> 24) & 0x3F], d & 0xFFFFFF, pc);
            else n += wsprintfA(l + n, " %06X %lu%%", d, pc);
            pf_ez[mejor].n = 0;
        }
        apuntar("%s", l);
    }
    pf_esperas = 0; pf_nez = 0;
    pf_total = pf_otros = 0; pf_nz = 0;
    for (int i = 0; i < pf_nmod; i++) pf_mod[i].n = 0;
}

static DWORD WINAPI pf_bucle(LPVOID nada)
{
    (void)nada;
    HANDLE h = NULL; DWORD hid = 0, t0 = 0; int informes = 0;
    {   /* winmm a mano: la receta de compilar.py no enlaza -lwinmm */
        typedef UINT (WINAPI *PF_TBP)(UINT);
        HMODULE w = LoadLibraryA("winmm.dll");
        PF_TBP tbp = w ? (PF_TBP)(void *)GetProcAddress(w, "timeBeginPeriod") : NULL;
        if (tbp) tbp(1);
    }
    for (;;) {
        Sleep(1);
        if (!f_carrera || !g_pf_hilo) { if (pf_total) pf_total = pf_otros = 0, pf_nz = 0; t0 = 0; continue; }
        if (g_pf_hilo != hid) {
            if (h) CloseHandle(h);
            hid = g_pf_hilo;
            h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, hid);
        }
        if (!h) continue;
        if (!t0) t0 = GetTickCount();
        if (SuspendThread(h) == (DWORD)-1) continue;
        CONTEXT c; c.ContextFlags = CONTEXT_CONTROL;
        if (GetThreadContext(h, &c)) pf_anotar(c.Eip, c.Esp);
        ResumeThread(h);
        if (GetTickCount() - t0 >= 10000) {
            t0 = GetTickCount();
            if (informes < 6) { pf_informe(); informes++; }
            else pf_total = pf_otros = 0, pf_nz = 0;
        }
    }
    return 0;
}

static void perfil_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta); lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("perfil", "activo", 0, ini)) return;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCSTR)perfil_iniciar, &g_pf_yo);
    pf_ntdll = GetModuleHandleA("ntdll.dll"); pf_exe = GetModuleHandleA(NULL);
    HANDLE t = CreateThread(NULL, 0, pf_bucle, NULL, 0, NULL);
    if (t) CloseHandle(t);
    apuntar("  [perfil] perfilador de la carrera listo (cada 10 s de carrera, hasta 6 informes)");
}
