/* antitrampa.c — el cliente mira si alguien le tocó el exe y se lo dice al server (18-nov-2026).
 *
 * Qué mira (todo de sólo leer; nunca cierra el juego ni toca nada):
 *   1 · LO PREVIO: al cargarse, cada página de sólo lectura del exe (código, constantes, la tabla de importaciones)
 *       contra el R2Beat.exe del disco. Una diferencia = alguien lo cambió ANTES que nosotros (otra dll de arranque).
 *   2 · EL CÓDIGO: cada 5 s, cada página contra su copia. Lo nuestro se re-copia en antitrampa_envoltura.h; lo que
 *       cambie sin pasar por ahí (un trainer externo con WriteProcessMemory, una dll inyectada) se ve dos pasadas
 *       seguidas y se informa con la dirección y los bytes (p. ej. el `E9` de un gancho).
 *   3 · MÓDULOS conocidos de trampas cargados en el proceso (ToolBit, R2Mods, Cheat Engine…).
 *   4 · MEMORIA EJECUTABLE privada que no reservamos nosotros (las cuevas de un trainer). Puede dar falsos positivos
 *       (superposiciones, controladores): el server sólo lo REGISTRA por defecto.
 *   5 · un DEPURADOR enganchado.
 * Y el md5 del R2Beat.exe del disco, para que el server lo compare con el de la receta.
 *
 * El informe va por el mismo camino que la caja negra: el reporte de errores del juego (0x404440 → FF59), una línea
 * «R2AT …» por hallazgo, desde el hilo del juego, ya en el lobby. ⚠ Es un informe, no una prueba: un cliente
 * recompilado puede mentir. Lo que no se puede falsear lo comprueba el server solo (servidor/antitrampa.py).
 * [antitrampa] activo=0 en d3d9_proxy.ini lo apaga (y el server lo ve: no llega el «hola»).
 * Se INCLUYE desde d3d9_proxy.c (antes de cajanegra.c, que llama a at_enviar_pendiente).
 */
#include <tlhelp32.h>

#define AT_RENGLONES 16
#define AT_LARGO     180

static CRITICAL_SECTION g_at_cs;
static char g_at_cola[AT_RENGLONES][AT_LARGO];
static int g_at_cola_ini, g_at_cola_fin;
static BYTE *g_at_sospecha;                  /* 1 = distinta en la pasada anterior        */
static BYTE *g_at_informada;                 /* 1 = ya se le dijo al server               */
static int g_at_previo = -1, g_at_previo_va;
static char g_at_md5[33];
static DWORD g_at_ultimo_envio;
static char g_at_modulos_vistos[512];

static const char *const AT_MODULOS[] = {
    "toolbit", "r2mods", "d3dref9", "r2tr.", "n2hock", "speedhack", "cheatengine", "vehdebug", "dbk32", "dbk64",
};

static char *at_busca(char *s, const char *sub)
{
    int m = lstrlenA(sub);
    for (; *s; s++) { int i = 0; while (i < m && s[i] == sub[i]) i++; if (i == m) return s; }
    return NULL;
}

/* cuántos bytes iguales hay al principio (AT_PAGINA = la página entera) */
static SIZE_T at_iguales(const BYTE *a, const BYTE *b)
{
    const DWORD *x = (const DWORD *)a, *y = (const DWORD *)b;
    SIZE_T i = 0;
    while (i < AT_PAGINA / 4 && x[i] == y[i]) i++;
    i *= 4;
    while (i < AT_PAGINA && a[i] == b[i]) i++;
    return i;
}

/* ★ 26-nov (auditoría): cada renglón lleva su número de SECUENCIA (`s=`, el server descarta los repetidos) y la cola
 *   cuenta lo que pierde cuando está llena (va en el latido). El vigía: `g_at_vueltas` lo sube el hilo del antitrampa;
 *   si se queda quieto, el hilo del JUEGO lo avisa (at_enviar_pendiente). */
static volatile LONG g_at_seq = 0, g_at_perdidas = 0, g_at_vueltas = 0;
static BYTE *g_at_solo_envio = NULL;                             /* apagado por el ini: sólo para avisar eso */

static void at_encolar(const char *formato, ...)
{
    /* ⚠ wvsprintfA escribe hasta 1024: el búfer es ESE (con `linea[AT_LARGO]` un nombre largo de módulo/proceso
     *   desbordaba la pila — la auditoría del 26-nov). Lo que pase de AT_LARGO se recorta al encolar. */
    char linea[1100];
    va_list args;
    va_start(args, formato);
    int n = wvsprintfA(linea, formato, args);
    va_end(args);
    if (n <= 0) return;
    linea[AT_LARGO - 16] = 0;                                    /* lugar para « s=<n>» */
    wsprintfA(linea + lstrlenA(linea), " s=%ld", InterlockedIncrement(&g_at_seq));
    apuntar("  [antitrampa] %s", linea);
    EnterCriticalSection(&g_at_cs);
    int sig = (g_at_cola_fin + 1) % AT_RENGLONES;
    if (sig != g_at_cola_ini) {                                  /* llena: se pierde la más nueva, no la «hola» */
        lstrcpynA(g_at_cola[g_at_cola_fin], linea, AT_LARGO);
        g_at_cola_fin = sig;
    } else {
        InterlockedIncrement(&g_at_perdidas);
    }
    LeaveCriticalSection(&g_at_cs);
}

/* ¿`nombre` ya está en la lista «a|b|c|»? (nombre ENTERO: «a.dll» no es «toolbit_a.dll», como antes con at_busca) */
static int at_en_lista(const char *lista, const char *nombre)
{
    int n = lstrlenA(nombre);
    for (const char *p = lista; *p;) {
        const char *f = p;
        while (*f && *f != '|') f++;
        if (f - p == n && CompareStringA(LOCALE_INVARIANT, 0, p, n, nombre, n) == CSTR_EQUAL) return 1;
        p = *f ? f + 1 : f;
    }
    return 0;
}

/* (hilo del juego, desde cn_enviar_pendiente) de a un renglón por segundo, ya en el lobby */
static void at_enviar_pendiente(void)
{
    BYTE *base = g_at_ini ? g_at_ini : g_at_solo_envio;
    if (!base) return;
    if (g_at_ini) {                                              /* el vigía: ¿el hilo del antitrampa sigue vivo? */
        static LONG visto = -1;
        static DWORD desde = 0;
        static int avisado = 0;
        LONG v = g_at_vueltas;
        if (v != visto) { visto = v; desde = GetTickCount(); avisado = 0; }
        else if (v > 0 && !avisado && GetTickCount() - desde > 60000) { avisado = 1; at_encolar("R2AT vigia=parado"); }
    }
    if (g_at_cola_ini == g_at_cola_fin) return;
    if (GetTickCount() - g_at_ultimo_envio < 1000) return;
    BYTE *red = *(BYTE **)(base + (0x009314D0 - 0x400000));
    BYTE *cuenta = *(BYTE **)(base + (0x009314E0 - 0x400000));
    if (!red || !cuenta || (*(DWORD *)(red + 0x21B54) & 2) != 2 || !*(DWORD *)(cuenta + 0x7C)) return;
    char linea[AT_LARGO + 24];
    EnterCriticalSection(&g_at_cs);
    lstrcpyA(linea, g_at_cola[g_at_cola_ini]);
    g_at_cola_ini = (g_at_cola_ini + 1) % AT_RENGLONES;
    LeaveCriticalSection(&g_at_cs);
    g_at_ultimo_envio = GetTickCount();
    wsprintfA(linea + lstrlenA(linea), " t=%lu", (unsigned long)g_at_ultimo_envio);   /* el reloj de la PC, al mandar */
    ((void (__cdecl *)(const char *))(base + (0x00404440 - 0x400000)))(linea);
}

static IMAGE_NT_HEADERS32 *at_cabecera(BYTE *img)
{
    IMAGE_DOS_HEADER *dos = (IMAGE_DOS_HEADER *)img;
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return NULL;
    IMAGE_NT_HEADERS32 *nt = (IMAGE_NT_HEADERS32 *)(img + dos->e_lfanew);
    return nt->Signature == IMAGE_NT_SIGNATURE ? nt : NULL;
}

static BYTE *at_leer_archivo(const char *ruta, DWORD *tam)
{
    HANDLE h = CreateFileA(ruta, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *tam = GetFileSize(h, NULL);
    BYTE *b = (*tam && *tam != INVALID_FILE_SIZE) ? (BYTE *)HeapAlloc(GetProcessHeap(), 0, *tam) : NULL;
    DWORD leidos = 0;
    if (b && (!ReadFile(h, b, *tam, &leidos, NULL) || leidos != *tam)) { HeapFree(GetProcessHeap(), 0, b); b = NULL; }
    CloseHandle(h);
    return b;
}

/* 1 · las páginas vigiladas contra el exe del disco, armado como lo arma el cargador. -1 si no se pudo comparar. */
static int at_comparar_con_disco(BYTE *archivo, DWORD tam, int *primera_va)
{
    IMAGE_NT_HEADERS32 *nt = at_cabecera(archivo), *nt_mem = at_cabecera(g_at_ini);
    if (!nt || !nt_mem || nt->OptionalHeader.SizeOfImage != nt_mem->OptionalHeader.SizeOfImage) return -1;
    if ((DWORD)g_at_ini != nt->OptionalHeader.ImageBase) return -1;          /* reubicado: no se compara */
    IMAGE_DATA_DIRECTORY iat = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT];
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    int distintas = 0;
    BYTE pagina[AT_PAGINA];
    for (DWORD p = 0; p < g_at_paginas; p++) {
        if (!g_at_vigila[p]) continue;
        DWORD rva = p * AT_PAGINA;
        if (iat.Size && rva + AT_PAGINA > iat.VirtualAddress && rva < iat.VirtualAddress + iat.Size) continue;
        ZeroMemory(pagina, AT_PAGINA);
        for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
            /* el cargador copia hasta el final de la página de la sección, con el relleno del archivo incluido */
            DWORD alin = (s[i].Misc.VirtualSize + AT_PAGINA - 1) & ~(DWORD)(AT_PAGINA - 1);
            DWORD crudo = s[i].SizeOfRawData < alin ? s[i].SizeOfRawData : alin;
            if (rva < s[i].VirtualAddress || rva >= s[i].VirtualAddress + crudo) continue;
            DWORD desde = rva - s[i].VirtualAddress, n = crudo - desde;
            if (n > AT_PAGINA) n = AT_PAGINA;
            if (s[i].PointerToRawData + desde + n <= tam) CopyMemory(pagina, archivo + s[i].PointerToRawData + desde, n);
        }
        SIZE_T igual = at_iguales(pagina, g_at_ini + rva);
        if (igual != AT_PAGINA && !distintas++) *primera_va = (int)(0x400000 + rva + igual);
    }
    return distintas;
}

/* el md5 de varios pedazos seguidos (como si fueran uno), en `out` (32 hex). ★ 03-dic: aparte de g_at_md5, para el
 *   reto de memoria, que corre en su propio hilo. */
static void at_md5_partes(const BYTE *const *datos, const DWORD *tam, int k, char *out)
{
    typedef BOOL (WINAPI *ACQ)(ULONG_PTR *, LPCSTR, LPCSTR, DWORD, DWORD);
    typedef BOOL (WINAPI *CRE)(ULONG_PTR, UINT, ULONG_PTR, DWORD, ULONG_PTR *);
    typedef BOOL (WINAPI *DAT)(ULONG_PTR, const BYTE *, DWORD, DWORD);
    typedef BOOL (WINAPI *PAR)(ULONG_PTR, DWORD, BYTE *, DWORD *, DWORD);
    typedef BOOL (WINAPI *DES)(ULONG_PTR);
    typedef BOOL (WINAPI *REL)(ULONG_PTR, DWORD);
    lstrcpyA(out, "?");
    HMODULE a = LoadLibraryA("advapi32.dll");
    if (!a) return;
    ACQ acq = (ACQ)GetProcAddress(a, "CryptAcquireContextA");
    CRE cre = (CRE)GetProcAddress(a, "CryptCreateHash");
    DAT dat = (DAT)GetProcAddress(a, "CryptHashData");
    PAR par = (PAR)GetProcAddress(a, "CryptGetHashParam");
    DES des = (DES)GetProcAddress(a, "CryptDestroyHash");
    REL rel = (REL)GetProcAddress(a, "CryptReleaseContext");
    ULONG_PTR prov = 0, hash = 0;
    if (acq && cre && dat && par && des && rel && acq(&prov, NULL, NULL, 1 /*PROV_RSA_FULL*/, 0xF0000000 /*VERIFYCONTEXT*/)) {
        BYTE r[16];
        DWORD n = sizeof(r);
        if (cre(prov, 0x8003 /*CALG_MD5*/, 0, 0, &hash)) {
            int bien = 1;
            for (int i = 0; i < k && bien; i++) bien = dat(hash, datos[i], tam[i], 0) != 0;
            if (bien && par(hash, 2 /*HP_HASHVAL*/, r, &n, 0) && n == 16)
                for (int i = 0; i < 16; i++) wsprintfA(out + 2 * i, "%02x", r[i]);
            des(hash);
        }
        rel(prov, 0);
    }
}
static void at_md5(const BYTE *datos, DWORD tam)
{
    at_md5_partes(&datos, &tam, 1, g_at_md5);
}

/* 2 · el código: dos pasadas seguidas distinta y sin estar en nuestras manos = alguien la tocó */
static void at_revisar_codigo(void)
{
    int nuevas = 0, primera = 0;
    char bytes[3 * 8 + 1];
    bytes[0] = 0;
    BYTE *fin_region = NULL;
    int legible = 0;
    for (DWORD p = 0; p < g_at_paginas; p++) {
        if (!g_at_vigila[p]) continue;
        BYTE *mem = g_at_ini + (SIZE_T)p * AT_PAGINA;
        if (mem >= fin_region) {
            MEMORY_BASIC_INFORMATION mbi;
            if (!VirtualQuery(mem, &mbi, sizeof(mbi))) return;
            fin_region = (BYTE *)mbi.BaseAddress + mbi.RegionSize;
            legible = mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
        }
        if (!legible || g_at_abiertas[p] > 0) continue;
        BYTE *esp = g_at_copia + (SIZE_T)p * AT_PAGINA;
        SIZE_T igual = at_iguales(esp, mem);
        if (igual == AT_PAGINA) { g_at_sospecha[p] = 0; g_at_informada[p] = 0; continue; }
        if (!g_at_sospecha[p]) { g_at_sospecha[p] = 1; continue; }
        if (g_at_informada[p] || g_at_abiertas[p] > 0) continue;
        g_at_informada[p] = 1;
        /* ★ 28-nov: un renglón POR PÁGINA (antes sólo la primera de cada vuelta): el server nombra cada función que
         *   se tocó (antitrampa_firmas.py). Hasta 8 por vuelta; las demás se informan en las vueltas siguientes. */
        if (nuevas >= 8) { g_at_informada[p] = 0; g_at_sospecha[p] = 0; continue; }
        nuevas++;
        primera = (int)(0x400000 + p * AT_PAGINA + igual);
        int k = 0;
        for (int i = 0; i < 8 && igual + i < AT_PAGINA; i++)
            k += wsprintfA(bytes + k, i ? "_%02X" : "%02X", mem[igual + i]);
        at_encolar("R2AT codigo=0x%08X paginas=1 bytes=%s", primera, bytes);
    }
}

/* 2b · ganchos conocidos, mirados aparte: «codigo=» sólo dice la PRIMERA página tocada de cada pasada y otro parche
 *      (far, teclado…) puede taparlo. El juego automático de Ñ2Hock/ToolBit es un salto en R2Beat.exe+0x1080B5. */
static DWORD g_at_cerrar_t0;                                    /* cuándo se vio el automático (0 = nunca) */
static int g_at_cerrar = 0;      /* ★ 24-nov · MODO SILENCIOSO: la dll sólo informa, la sanción la decide el server (en tanda,
                                  *   ANTITRAMPA_SILENCIOSO). `[antitrampa] cerrar=1` vuelve al cierre con cartel de antes */
static struct { DWORD rva; const char *nombre; BYTE visto; } g_at_ganchos[] = {
    { 0x1080B5, "automatico", 0 },        /* Ñ2Hock «Juego automático» (con Azar / Precisión) */
    { 0x1AEDD4, "sala", 0 },              /* ★ 19-nov, medido: «Auto Listo / Inicio», «Anfitrión: al azar» y «Misma
                                           *   canción» comparten este salto (8B 0D D4 14 93 00 -> E9 …) */
    { 0x105340, "relevo", 0 },            /* «Auto Relevo»: ahí va NUESTRO gancho del relevo (relevo12.c, la copia ya lo
                                           *   tiene); Ñ2Hock no lo pisa, pero si otro programa lo hace, salta */
    /* ★ 24-nov · las rutas de R2AutoRouteLab2013 (INFORME_LABORATORIO.md §4-5). Ninguna la toca nuestra dll. */
    { 0x10A170, "tick_meta", 0 },         /* el tick de la meta: «Automático Normal» y «Simular llegada» */
    { 0x109130, "auto_normal", 0 },       /* el auxiliar del «Automático Normal» */
    { 0x1003D0, "pd0", 0 },               /* la consulta de estado del ítem: «Automático PD0 silencioso» */
    { 0x1060B5, "larga_a", 0 },           /* 0F 85 DC 00 00 00 -> NOP: largas A solas */
    { 0x1064F6, "larga_b", 0 },           /* 0F 85 E2 00 00 00 -> NOP: largas B solas */
    { 0x10CAB6, "item_auto", 0 },         /* el activador del ítem 1000659 (evento 0xDC, estado 0x19) */
    { 0x101458, "resultado", 0 },         /* el armado del FF28: precisión / combo personalizados */
    { 0x1C887B, "resultado_solo", 0 },    /* el resultado de Juego Solo */
    { 0x101451, "resultado_b", 0 },       /* ★ 28-nov: R2AutoRouteLab «Release-next» engancha el MISMO armado 7 bytes
                                           *   antes (0F B6 8F 4C 03 00 00 -> salto a su cueva); 0x101458 no cambia */
};

static void at_revisar_ganchos(void)
{
    for (int i = 0; i < (int)(sizeof(g_at_ganchos) / sizeof(g_at_ganchos[0])); i++) {
        DWORD rva = g_at_ganchos[i].rva, p = rva / AT_PAGINA;
        if (p >= g_at_paginas || !g_at_vigila[p] || g_at_abiertas[p] > 0 || rva % AT_PAGINA > AT_PAGINA - 8) continue;
        BYTE *mem = g_at_ini + rva, *esp = g_at_copia + rva;
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery(mem, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT
            || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) continue;
        int distinto = 0;
        for (int k = 0; k < 5; k++) distinto |= mem[k] != esp[k];
        if (!distinto) { g_at_ganchos[i].visto = 0; continue; }
        if (g_at_ganchos[i].visto) continue;
        g_at_ganchos[i].visto = 1;
        char bytes[3 * 8 + 1];
        int n = 0;
        for (int k = 0; k < 8; k++) n += wsprintfA(bytes + n, k ? "_%02X" : "%02X", mem[k]);
        at_encolar("R2AT gancho=%s va=0x%08X bytes=%s", g_at_ganchos[i].nombre, (DWORD)(0x400000 + rva), bytes);
        if (!g_at_cerrar_t0) g_at_cerrar_t0 = GetTickCount();      /* ★ 19-nov: y el juego se cierra (at_cerrar_juego) */
    }
}

/* ★ 19-nov (prueba en práctica): el server corta la conexión, pero el cliente 2013 en Entrenamiento no se entera y
 *   sigue jugando con el automático. Como RBit: el aviso sale, un cartel y el juego se cierra. Espera a que la cola se
 *   vacíe (que el server reciba el «gancho=») hasta 10 s; `[antitrampa] cerrar=0` lo apaga. */
static DWORD WINAPI at_cierre_seguro(LPVOID nada)
{
    (void)nada;
    Sleep(20000);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}

static DWORD WINAPI at_hilo_cierre(LPVOID nada)
{
    (void)nada;
    for (int i = 0; i < 100 && g_at_cola_ini != g_at_cola_fin; i++) Sleep(100);
    Sleep(1500);
    apuntar("  [antitrampa] ★ juego automático: cierro el juego");
    HWND juego = FindWindowA(NULL, "R2Beat");
    if (juego) ShowWindow(juego, SW_MINIMIZE);
    MessageBoxW(NULL, L"Se detectó el juego automático.\n\nFuiste expulsado por el antitrampa y el juego se va a cerrar.",
                L"Ñ2-AntiCheat", MB_OK | MB_ICONERROR | MB_TOPMOST | MB_SETFOREGROUND | MB_SYSTEMMODAL);
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}

static void at_cerrar_juego(void)
{
    static int lanzado;
    if (!g_at_cerrar || !g_at_cerrar_t0 || lanzado) return;
    lanzado = 1;
    HANDLE h = CreateThread(NULL, 0, at_hilo_cierre, NULL, 0, NULL);
    if (h) CloseHandle(h);
    /* si el cartel no se cierra, igual se va a los 20 s */
    h = CreateThread(NULL, 0, at_cierre_seguro, NULL, 0, NULL);
    if (h) CloseHandle(h);
}

/* 3 · módulos conocidos, cada uno una sola vez */
/* ¿el archivo está en la carpeta de Windows (System32, SysWOW64…)? Windows carga su propio d3dref9.dll (medido en
 * una RTX 3090 en d3d9 nativo, 18-nov); la trampa con ese nombre va JUNTO AL JUEGO, y ésa se sigue informando. */
static int g_at_windows_avisado;
static int at_de_windows(const char *ruta)
{
    char win[MAX_PATH + 1], r[MAX_PATH];
    UINT n = GetWindowsDirectoryA(win, MAX_PATH);
    if (!n || n >= MAX_PATH - 1 || !ruta) return 0;
    if (win[n - 1] != 0x5C) { win[n++] = 0x5C; win[n] = 0; }
    lstrcpynA(r, ruta, MAX_PATH);
    CharLowerA(r);
    CharLowerA(win);
    return lstrlenA(r) > (int)n && CompareStringA(LOCALE_INVARIANT, 0, r, n, win, n) == CSTR_EQUAL;
}

static void at_revisar_modulos(void)
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    MODULEENTRY32 m;
    m.dwSize = sizeof(m);
    for (BOOL ok = Module32First(snap, &m); ok; ok = Module32Next(snap, &m)) {
        char nombre[MAX_MODULE_NAME32 + 1];
        lstrcpynA(nombre, m.szModule, sizeof(nombre));
        CharLowerA(nombre);
        /* ★ 19-nov: el motor de práctica de Ñ2Hock («Entreno»: velocidad, tramo A/B) se carga como
         *   ToolBitPracticeEngine_<hash>.dll — tiene «toolbit» en el nombre pero NO es el ToolBit de trampas.
         *   Con Ñ2Hock abierto por el juego para todos, contarlo expulsaba a quien practicara. */
        if (at_busca(nombre, "toolbitpracticeengine")) continue;
        for (int i = 0; i < (int)(sizeof(AT_MODULOS) / sizeof(AT_MODULOS[0])); i++) {
            if (!at_busca(nombre, AT_MODULOS[i])) continue;
            if (at_en_lista(g_at_modulos_vistos, nombre)) break;
            if (at_de_windows(m.szExePath)) {        /* ★ el d3dref9.dll de System32/SysWOW64 lo carga Windows mismo */
                if (!g_at_windows_avisado++) apuntar("  [antitrampa] %s es de Windows (%s): no cuenta", nombre, m.szExePath);
                break;                               /* ⚠ NO va a «vistos»: una copia junto al juego se informa igual */
            }
            if (lstrlenA(g_at_modulos_vistos) + lstrlenA(nombre) + 2 < (int)sizeof(g_at_modulos_vistos)) {
                lstrcatA(g_at_modulos_vistos, nombre);
                lstrcatA(g_at_modulos_vistos, "|");
            }
            for (char *c = nombre; *c; c++) if (*c == ' ' || *c == '=') *c = '_';
            at_encolar("R2AT modulo=%s", nombre);
            break;
        }
    }
    CloseHandle(snap);
}

/* 4 · memoria ejecutable privada que no es nuestra */
static int g_at_ajenas_informadas;
static void at_revisar_memoria(void)
{
    if (g_at_ncuevas > AT_CUEVAS_MAX) return;                    /* la lista se llenó: no se puede saber */
    int ajenas = 0;
    DWORD primera = 0;
    BYTE *dir = (BYTE *)0x10000;
    MEMORY_BASIC_INFORMATION mbi;
    while ((DWORD)dir < 0x7FFE0000 && VirtualQuery(dir, &mbi, sizeof(mbi))) {
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE
            && (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) {
            int nuestra = 0;
            for (LONG i = 0; i < g_at_ncuevas && !nuestra; i++)
                nuestra = g_at_cueva_base[i] == mbi.AllocationBase;
            if (!nuestra && !ajenas++) primera = (DWORD)mbi.BaseAddress;
        }
        BYTE *sig = (BYTE *)mbi.BaseAddress + mbi.RegionSize;
        if (sig <= dir) break;
        dir = sig;
    }
    if (ajenas > g_at_ajenas_informadas) {
        g_at_ajenas_informadas = ajenas;
        at_encolar("R2AT memoria=0x%08X regiones=%d", primera, ajenas);
    }
}

/* 6 · TECLAS INYECTADAS: un gancho de teclado de Windows ve la marca LLKHF_INJECTED en lo que manda un programa
 *     (SendInput / keybd_event: el «juego automático» por teclas). Sólo cuentan con el juego delante. */
static volatile LONG g_at_teclas, g_at_inyectadas;
static LONG g_at_inyectadas_informadas;
static DWORD g_at_teclas_aviso;
static int g_at_teclas_siempre;              /* la prueba sin juego: cuenta aunque no esté delante */

static int at_juego_delante(void)
{
    DWORD pid = 0;
    HWND f = GetForegroundWindow();
    if (f) GetWindowThreadProcessId(f, &pid);
    return pid == GetCurrentProcessId();
}

/* ★ 28-nov · EL RITMO: cuánto se tiene apretada cada tecla (de que baja a que sube). Una persona varía (decenas de ms
 *   de una a otra); un macro o un programa la suelta siempre igual. Se manda en el latido: pulsos, la media y el
 *   desvío (ms), y se empieza de cero. */
static DWORD g_at_baja[256];
static LONG g_at_pulsos;
static LONGLONG g_at_p_suma, g_at_p_cuad;
static LRESULT CALLBACK at_teclado_ll(int codigo, WPARAM w, LPARAM l)
{
    if (codigo == HC_ACTION && (g_at_teclas_siempre || at_juego_delante())) {
        KBDLLHOOKSTRUCT *k = (KBDLLHOOKSTRUCT *)l;
        BYTE vk = (BYTE)k->vkCode;
        if (w == WM_KEYDOWN || w == WM_SYSKEYDOWN) {
            if (!g_at_baja[vk]) {                                  /* la primera bajada (la repetición no cuenta) */
                InterlockedIncrement(&g_at_teclas);
                if (k->flags & LLKHF_INJECTED) InterlockedIncrement(&g_at_inyectadas);
                g_at_baja[vk] = k->time | 1;
            }
        } else if ((w == WM_KEYUP || w == WM_SYSKEYUP) && g_at_baja[vk]) {
            DWORD d = k->time - g_at_baja[vk];
            g_at_baja[vk] = 0;
            if (d > 0 && d < 1000 && g_at_ini) {
                EnterCriticalSection(&g_at_cs);
                g_at_pulsos++; g_at_p_suma += d; g_at_p_cuad += (LONGLONG)d * d;
                LeaveCriticalSection(&g_at_cs);
            }
        }
    }
    return CallNextHookEx(NULL, codigo, w, l);
}

static DWORD WINAPI at_hilo_teclado(LPVOID nada)
{
    (void)nada;
    if (!SetWindowsHookExW(WH_KEYBOARD_LL, at_teclado_ll, GetModuleHandleA(NULL), 0)) return 0;
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}

static void at_revisar_teclas(void)
{
    LONG iny = g_at_inyectadas;
    if (iny - g_at_inyectadas_informadas < 10 || GetTickCount() - g_at_teclas_aviso < 60000) return;
    g_at_inyectadas_informadas = iny;
    g_at_teclas_aviso = GetTickCount();
    at_encolar("R2AT teclas=%ld inyectadas=%ld", g_at_teclas, iny);
}

/* 7 · HILOS AJENOS: un hilo del juego que arranca en memoria que no es de ningún módulo ni de nuestras cuevas = código
 *     inyectado (CreateRemoteThread a una cueva, el clásico de los trainers). Cada dirección se informa una vez. */
static DWORD g_at_hilos_vistos[32];
static int g_at_nhilos_vistos;

static int at_es_nuestra(void *base)
{
    for (LONG i = 0; i < g_at_ncuevas && i < AT_CUEVAS_MAX; i++)
        if (g_at_cueva_base[i] == base) return 1;
    return 0;
}

static void at_revisar_hilos(void)
{
    typedef LONG (WINAPI *NTQIT)(HANDLE, int, PVOID, ULONG, PULONG);
    static NTQIT consultar;
    if (!consultar) consultar = (NTQIT)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationThread");
    if (!consultar) return;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    DWORD yo = GetCurrentProcessId();
    THREADENTRY32 t;
    t.dwSize = sizeof(t);
    for (BOOL ok = Thread32First(snap, &t); ok; ok = Thread32Next(snap, &t)) {
        if (t.th32OwnerProcessID != yo) continue;
        HANDLE h = OpenThread(THREAD_QUERY_INFORMATION, FALSE, t.th32ThreadID);
        if (!h) continue;
        DWORD inicio = 0;
        LONG r = consultar(h, 9 /*ThreadQuerySetWin32StartAddress*/, &inicio, sizeof(inicio), NULL);
        CloseHandle(h);
        MEMORY_BASIC_INFORMATION mbi;
        if (r != 0 || !inicio || !VirtualQuery((void *)inicio, &mbi, sizeof(mbi))) continue;
        if (mbi.Type == MEM_IMAGE || at_es_nuestra(mbi.AllocationBase)) continue;
        int visto = 0;
        for (int i = 0; i < g_at_nhilos_vistos; i++) visto |= g_at_hilos_vistos[i] == inicio;
        if (visto || g_at_nhilos_vistos >= 32) continue;
        g_at_hilos_vistos[g_at_nhilos_vistos++] = inicio;
        at_encolar("R2AT hilo=0x%08X", inicio);
    }
    CloseHandle(snap);
}

/* 8 · PROCESOS de trampas abiertos al mismo tiempo que el juego (cada uno una vez) */
static const char *const AT_PROCESOS[] = {
    "cheatengine", "toolbit", "r2tr.exe", "gearnt", "speedgear", "speederxp", "artmoney", "wpepro", "x32dbg", "ollydbg",
    "candy",            /* ★ 24-nov: Candy0503.exe («一颗糖», INFORME_DEFENSA_CANDY0503.md); renombrado lo caza la firma (8b) */
    "r2autoroutelab",   /* ★ 24-nov: el laboratorio R2AutoRouteLab2013 (INFORME_LABORATORIO.md) */
};
static char g_at_procesos_vistos[512];

static void at_revisar_procesos(void)
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32 p;
    p.dwSize = sizeof(p);
    for (BOOL ok = Process32First(snap, &p); ok; ok = Process32Next(snap, &p)) {
        char nombre[MAX_PATH];
        lstrcpynA(nombre, p.szExeFile, sizeof(nombre));
        CharLowerA(nombre);
        for (int i = 0; i < (int)(sizeof(AT_PROCESOS) / sizeof(AT_PROCESOS[0])); i++) {
            if (!at_busca(nombre, AT_PROCESOS[i])) continue;
            if (at_en_lista(g_at_procesos_vistos, nombre)) break;
            if (lstrlenA(g_at_procesos_vistos) + lstrlenA(nombre) + 2 < (int)sizeof(g_at_procesos_vistos)) {
                lstrcatA(g_at_procesos_vistos, nombre);
                lstrcatA(g_at_procesos_vistos, "|");
            }
            for (char *c = nombre; *c; c++) if (*c == ' ' || *c == '=') *c = '_';
            at_encolar("R2AT proceso=%s", nombre);
            break;
        }
    }
    CloseHandle(snap);
}


/* 8b · ★ 24-nov · LOS PROGRAMAS EXTERNOS (INFORME_DEFENSA_CANDY0503.md: «Candy / 一颗糖», «运行版无需注入游戏»).
 *   Candy (y R2AutoRouteLab2013) NO se inyectan: abren el juego con OpenProcess y escriben su memoria desde afuera
 *   (WriteProcessMemory / VirtualProtectEx). Dos miradas que no dependen de que el programa se llame igual:
 *     · LA FIRMA: el exe de cada proceso nuevo — su VersionInfo (ProductName «Candy», FileDescription «Candy - …») o,
 *       si el tamaño coincide, su md5 contra AT_MD5_PROHIBIDOS. Se informa «proceso=<nombre> firma=<cuál>».
 *     · LAS MANIJAS: quién tiene abierto ESTE proceso con permiso de escribir su memoria o de crearle hilos
 *       (NtQuerySystemInformation: la tabla de handles del sistema). Se informa «manija=<exe> acceso=0x…» una vez por
 *       programa. ⚠ El sistema (csrss, lsass…) siempre la tiene, y el que lanzó el juego puede conservarla: por eso el
 *       server sólo la REGISTRA (regla `manija_escritura`) hasta medir qué aparece en los jugadores limpios. */
static const char *g_at_md5_prohibidos[4] = { "09f983f84a55e77a4b4c5c0fe5bcf79f" /* Candy0503.exe */ };
static const DWORD AT_TAM_PROHIBIDOS[] = { 1077248 };                    /* para no calcular md5 de cada exe */
static DWORD g_at_pids_firma[512]; static int g_at_npids_firma;
static int g_at_firma_cualquier_tam = 0;                                   /* la prueba: md5 de todo tamaño */

static int at_firma_version(const wchar_t *ruta, char *cual, int n)
{
    typedef DWORD (WINAPI *TAM)(LPCWSTR, LPDWORD);
    typedef BOOL (WINAPI *INFO)(LPCWSTR, DWORD, DWORD, LPVOID);
    typedef BOOL (WINAPI *VALOR)(LPCVOID, LPCWSTR, LPVOID *, PUINT);
    static TAM tam_f; static INFO info_f; static VALOR valor_f; static int cargado;
    if (!cargado) {
        HMODULE v = LoadLibraryA("version.dll");
        tam_f = v ? (TAM)(void *)GetProcAddress(v, "GetFileVersionInfoSizeW") : NULL;
        info_f = v ? (INFO)(void *)GetProcAddress(v, "GetFileVersionInfoW") : NULL;
        valor_f = v ? (VALOR)(void *)GetProcAddress(v, "VerQueryValueW") : NULL;
        cargado = 1;
    }
    if (!tam_f || !info_f || !valor_f) return 0;
    DWORD nada = 0, t = tam_f(ruta, &nada);
    if (!t || t > 1u << 20) return 0;
    BYTE *b = (BYTE *)HeapAlloc(GetProcessHeap(), 0, t);
    if (!b) return 0;
    int hallado = 0;
    if (info_f(ruta, 0, t, b)) {
        struct { WORD idioma, pagina; } *tr = NULL;
        UINT ltr = 0;
        if (valor_f(b, L"\\VarFileInfo\\Translation", (LPVOID *)&tr, &ltr) && ltr >= 4) {
            for (UINT k = 0; k < ltr / 4 && !hallado; k++) {
                static const wchar_t *CAMPO[2] = { L"ProductName", L"FileDescription" };
                for (int c = 0; c < 2 && !hallado; c++) {
                    wchar_t q[80], *v = NULL;
                    UINT lv = 0;
                    wsprintfW(q, L"\\StringFileInfo\\%04x%04x\\%s", tr[k].idioma, tr[k].pagina, CAMPO[c]);
                    if (!valor_f(b, q, (LPVOID *)&v, &lv) || !v || !lv) continue;
                    /* «Candy» o «Candy - …» (el FileDescription de la muestra 0503) */
                    if (v[0] == L'C' && v[1] == L'a' && v[2] == L'n' && v[3] == L'd' && v[4] == L'y' && (v[5] == 0 || v[5] == L' ')) {
                        lstrcpynA(cual, c == 0 ? "producto_candy" : "descripcion_candy", n);
                        hallado = 1;
                    }
                }
            }
        }
    }
    HeapFree(GetProcessHeap(), 0, b);
    return hallado;
}

static int at_firma_md5(const wchar_t *ruta, char *cual, int n)
{
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(ruta, GetFileExInfoStandard, &d) || d.nFileSizeHigh) return 0;
    int tam_ok = g_at_firma_cualquier_tam;
    for (int i = 0; i < (int)(sizeof(AT_TAM_PROHIBIDOS) / sizeof(AT_TAM_PROHIBIDOS[0])); i++)
        tam_ok |= d.nFileSizeLow == AT_TAM_PROHIBIDOS[i];
    if (!tam_ok || d.nFileSizeLow > 64u << 20) return 0;
    char ruta_a[MAX_PATH * 2];
    if (!WideCharToMultiByte(CP_ACP, 0, ruta, -1, ruta_a, sizeof(ruta_a), NULL, NULL)) return 0;
    DWORD tam = 0;
    BYTE *b = at_leer_archivo(ruta_a, &tam);
    if (!b) return 0;
    char guardado[33];
    lstrcpyA(guardado, g_at_md5);                       /* at_md5 escribe en g_at_md5 (el del juego): se devuelve */
    at_md5(b, tam);
    HeapFree(GetProcessHeap(), 0, b);
    int hallado = 0;
    for (int i = 0; i < 4 && g_at_md5_prohibidos[i]; i++)
        if (!lstrcmpiA(g_at_md5, g_at_md5_prohibidos[i])) { wsprintfA(cual, "md5_%.8s", g_at_md5); hallado = 1; }
    lstrcpyA(g_at_md5, guardado);
    return hallado;
}

static void at_revisar_firmas(void)
{
    typedef BOOL (WINAPI *QFPIN)(HANDLE, DWORD, LPWSTR, PDWORD);
    static QFPIN qf;
    if (!qf) qf = (QFPIN)(void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "QueryFullProcessImageNameW");
    if (!qf) return;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32 p;
    p.dwSize = sizeof(p);
    for (BOOL ok = Process32First(snap, &p); ok; ok = Process32Next(snap, &p)) {
        if (p.th32ProcessID <= 4 || p.th32ProcessID == GetCurrentProcessId()) continue;
        int visto = 0;
        for (int i = 0; i < g_at_npids_firma; i++) visto |= g_at_pids_firma[i] == p.th32ProcessID;
        if (visto) continue;
        if (g_at_npids_firma < (int)(sizeof(g_at_pids_firma) / sizeof(g_at_pids_firma[0])))
            g_at_pids_firma[g_at_npids_firma++] = p.th32ProcessID;
        else g_at_npids_firma = 0;                                            /* se llenó: se empieza de nuevo */
        HANDLE h = OpenProcess(0x1000 /* PROCESS_QUERY_LIMITED_INFORMATION */, FALSE, p.th32ProcessID);
        if (!h) continue;
        wchar_t ruta[MAX_PATH];
        DWORD n = MAX_PATH;
        BOOL hay = qf(h, 0, ruta, &n);
        CloseHandle(h);
        if (!hay) continue;
        char cual[32];
        if (!at_firma_version(ruta, cual, sizeof(cual)) && !at_firma_md5(ruta, cual, sizeof(cual))) continue;
        char nombre[MAX_PATH];
        lstrcpynA(nombre, p.szExeFile, sizeof(nombre));
        CharLowerA(nombre);
        for (char *c = nombre; *c; c++) if (*c == ' ' || *c == '=') *c = '_';
        at_encolar("R2AT proceso=%s firma=%s", nombre, cual);
    }
    CloseHandle(snap);
}

/* las manijas: la tabla de handles del sistema (SystemExtendedHandleInformation = 64; en WOW64 la de 16 no alcanza) */
typedef struct { PVOID objeto; ULONG_PTR pid; ULONG_PTR manija; ULONG acceso; USHORT traza, tipo; ULONG atributos, reservado; } AT_MANIJA;
typedef struct { ULONG_PTR cuantas, reservado; AT_MANIJA m[1]; } AT_MANIJAS;
#define AT_ESCRIBE (0x0020 /* VM_WRITE */ | 0x0002 /* CREATE_THREAD */)
static const char *const AT_MANIJAS_SISTEMA[] = { "csrss.exe", "lsass.exe", "svchost.exe", "services.exe", "wininit.exe",
                                                  "smss.exe", "system", "msmpeng.exe", "audiodg.exe", "wmiprvse.exe",
                                                  "conhost.exe" /* la consola de un programa de consola */ };
static char g_at_manijas_vistas[512];

/* devuelve cuántos programas nuevos se informaron. `objetivo` = el pid vigilado (el juego; la prueba usa otro) */
static int at_revisar_manijas_de(DWORD objetivo)
{
    typedef LONG (WINAPI *NTQSI)(ULONG, PVOID, ULONG, PULONG);
    static NTQSI nt;
    if (!nt) nt = (NTQSI)(void *)GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQuerySystemInformation");
    if (!nt) return 0;
    HANDLE yo = OpenProcess(0x1000, FALSE, objetivo);         /* una manija NUESTRA al objetivo: da su objeto */
    if (!yo) return 0;
    ULONG tam = 1u << 20, dev = 0;
    AT_MANIJAS *t = NULL;
    LONG r;
    for (int i = 0; i < 6; i++) {
        t = (AT_MANIJAS *)VirtualAlloc(NULL, tam, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!t) break;
        r = nt(64, t, tam, &dev);
        if (r == 0) break;
        VirtualFree(t, 0, MEM_RELEASE); t = NULL;
        if (r != (LONG)0xC0000004 /* INFO_LENGTH_MISMATCH */) break;
        tam = dev > tam ? dev + (1u << 16) : tam * 2;
    }
    int nuevos = 0;
    if (t) {
        PVOID obj = NULL;
        ULONG_PTR mio = GetCurrentProcessId();
        for (ULONG_PTR i = 0; i < t->cuantas; i++)
            if (t->m[i].pid == mio && t->m[i].manija == (ULONG_PTR)yo) { obj = t->m[i].objeto; break; }
        if (obj) {
            HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            for (ULONG_PTR i = 0; i < t->cuantas; i++) {
                AT_MANIJA *m = &t->m[i];
                if (m->objeto != obj || !(m->acceso & AT_ESCRIBE) || m->pid == objetivo || m->pid <= 4) continue;
                if (m->pid == mio && objetivo == mio) continue;
                char nombre[MAX_PATH] = "?";
                if (snap != INVALID_HANDLE_VALUE) {
                    PROCESSENTRY32 p; p.dwSize = sizeof(p);
                    for (BOOL ok = Process32First(snap, &p); ok; ok = Process32Next(snap, &p))
                        if (p.th32ProcessID == (DWORD)m->pid) { lstrcpynA(nombre, p.szExeFile, sizeof(nombre)); break; }
                }
                CharLowerA(nombre);
                int sistema = 0;
                for (int k = 0; k < (int)(sizeof(AT_MANIJAS_SISTEMA) / sizeof(AT_MANIJAS_SISTEMA[0])); k++)
                    sistema |= !lstrcmpA(nombre, AT_MANIJAS_SISTEMA[k]);
                if (sistema || at_en_lista(g_at_manijas_vistas, nombre)) continue;
                if (lstrlenA(g_at_manijas_vistas) + lstrlenA(nombre) + 2 < (int)sizeof(g_at_manijas_vistas)) {
                    lstrcatA(g_at_manijas_vistas, nombre); lstrcatA(g_at_manijas_vistas, "|");
                }
                for (char *c = nombre; *c; c++) if (*c == ' ' || *c == '=') *c = '_';
                at_encolar("R2AT manija=%s acceso=0x%X", nombre, (unsigned)m->acceso);
                nuevos++;
            }
            if (snap != INVALID_HANDLE_VALUE) CloseHandle(snap);
        }
        VirtualFree(t, 0, MEM_RELEASE);
    }
    CloseHandle(yo);
    return nuevos;
}

/* 9 · LA PANTALLA «Sistema de Prevención de Hackeo»: mientras arranca el juego, la imagen, «Verificando el juego… N %» y la barra, sin
 *     robarle el foco. Se va cuando aparece la ventana del juego (no antes de `pantalla_min` ms; como mucho
 *     `pantalla_max`). La imagen es un BMP junto a la dll ([antitrampa] imagen=…); sin él se dibuja una propia. */
static int g_at_pantalla_min = 3000, g_at_pantalla_max = 8000;
static char g_at_imagen_ruta[MAX_PATH];
static HBITMAP g_at_imagen;
static DWORD g_at_pantalla_t0;
static HWND g_at_pantalla;
static int g_at_pct, g_at_listo, g_at_pantalla_centro;
static int g_at_navidad = 1;              /* ★ 03-dic: nieve y bastón de caramelo; [antitrampa] pantalla_navidad=0 la quita */

static BOOL CALLBACK at_buscar_juego(HWND h, LPARAM hay)
{
    DWORD pid = 0;
    RECT r;
    GetWindowThreadProcessId(h, &pid);
    if (pid == GetCurrentProcessId() && h != g_at_pantalla && IsWindowVisible(h) && GetWindowRect(h, &r)
        && r.right - r.left >= 320 && r.bottom - r.top >= 240) {
        *(int *)hay = 1;
        return FALSE;
    }
    return TRUE;
}

static void at_texto(HDC dc, const WCHAR *t, RECT r, UINT forma)
{
    for (int i = 2; i >= 1; i--) {                                         /* sombra violeta: se lee sobre la imagen */
        RECT s = r;
        OffsetRect(&s, i, i);
        SetTextColor(dc, g_at_navidad ? RGB(70, 6, 16) : RGB(30, 20, 60));   /* en Navidad, rojo oscuro */
        DrawTextW(dc, t, -1, &s, forma);
    }
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextW(dc, t, -1, &r, forma);
}

/* El lienzo es un DIB de 32 bits (lo arma WM_PAINT): así se mezclan colores a mano, sin AlphaBlend (msimg32). */
static DWORD *g_at_pix;
static int g_at_pix_an;

static void at_mezclar(int x, int y, COLORREF c, int a)                    /* a: 0..255 */
{
    DWORD *p = &g_at_pix[y * g_at_pix_an + x];
    int r = (*p >> 16) & 255, g = (*p >> 8) & 255, b = *p & 255;
    r += (GetRValue(c) - r) * a / 255;
    g += (GetGValue(c) - g) * a / 255;
    b += (GetBValue(c) - b) * a / 255;
    *p = (DWORD)(r << 16 | g << 8 | b);
}

static int at_capsula(int x, int y, int x0, int y0, int x1, int y1)        /* cuánto del píxel cae adentro: 0..16 */
{
    int n = 0, r = (y1 - y0) * 4, cy = (y0 + y1) * 4, izq = x0 * 8 + r, der = x1 * 8 - r;   /* en octavos de píxel */
    for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
            int px = x * 8 + 2 * sx + 1, py = y * 8 + 2 * sy + 1;
            int cx = px < izq ? izq : px > der ? der : px;
            n += (px - cx) * (px - cx) + (py - cy) * (py - cy) <= r * r;
        }
    return n;
}

/* ★ 03-dic · LA PANTALLA NAVIDEÑA: copos que caen sobre la imagen y la barra como un bastón de caramelo. */
static void at_copo(int cx, int cy, int r, int a, int an, int al)          /* un punto blanco difuso */
{
    int rr = r * r + r;
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++) {
            if (x < 0 || y < 0 || x >= an || y >= al) continue;
            int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d <= rr) at_mezclar(x, y, RGB(255, 255, 255), a * (rr + 1 - d) / (rr + 1));
        }
}

static void at_nevar(int an, int al, DWORD t)                              /* t: ms desde que se abrió */
{
    for (DWORD i = 0; i < 70; i++) {
        DWORD h = (i + 1) * 2654435761u, h2 = (h ^ (h >> 13)) * 2246822519u;
        int r = 1 + (int)(h2 % 3);                                          /* los grandes, más cerca: más rápido */
        DWORD vel = 18 + (DWORD)r * 14 + h % 11;                            /* px por segundo */
        int y = (int)(((h2 >> 8) + t * vel / 1000) % (DWORD)(al + 10)) - 5;
        int ola = (int)((t / 16 + h % 200) % 200);                          /* vaivén de lado: 0..100..0 */
        ola = ola < 100 ? ola : 200 - ola;
        int x = (int)((h >> 4) % (DWORD)an) + (ola - 50) * r / 12;
        at_copo(x, y, r, 110 + r * 40, an, al);
    }
}

static COLORREF at_baston(int x, int y, int y0, int y1, DWORD t)           /* rayas rojas y blancas que avanzan */
{
    int raya = ((x - y - (int)(t / 40) + 100000) / 5) & 1;
    int r = raya ? 215 : 250, g = raya ? 25 : 246, b = raya ? 40 : 240;
    if ((y - y0) * 3 < (y1 - y0)) { r += (255 - r) / 3; g += (255 - g) / 3; b += (255 - b) / 3; }   /* brillo arriba */
    return RGB(r, g, b);
}

static COLORREF at_degradado(int x, int x0, int x1)                        /* rosa → celeste → amarillo (el logo) */
{
    int t = (x - x0) * 512 / (x1 - x0 > 0 ? x1 - x0 : 1);
    COLORREF a = t < 256 ? RGB(255, 90, 170) : RGB(60, 190, 255), b = t < 256 ? RGB(60, 190, 255) : RGB(255, 210, 40);
    t &= 255;
    return RGB(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t / 255, GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t / 255,
               GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t / 255);
}

static void at_pintar(HWND w, HDC dc)
{
    RECT c;
    GetClientRect(w, &c);
    int an = c.right, al = c.bottom;
    if (g_at_imagen) {
        BITMAP b;
        GetObjectA(g_at_imagen, sizeof(b), &b);
        HDC m = CreateCompatibleDC(dc);
        HGDIOBJ viejo = SelectObject(m, g_at_imagen);
        SetStretchBltMode(dc, HALFTONE);
        StretchBlt(dc, 0, 0, an, al, m, 0, 0, b.bmWidth, b.bmHeight, SRCCOPY);
        SelectObject(m, viejo);
        DeleteDC(m);
    } else {
        for (int y = 0; y < al; y += 2) {                                   /* degradado violeta → azul noche */
            RECT f = { 0, y, an, y + 2 };
            HBRUSH b = CreateSolidBrush(RGB(70 - 50 * y / al, 30 - 14 * y / al, 110 - 60 * y / al));
            FillRect(dc, &f, b);
            DeleteObject(b);
        }
        HFONT t = CreateFontW(-46, 0, 0, 0, FW_HEAVY, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
        HGDIOBJ v = SelectObject(dc, t);
        SetBkMode(dc, TRANSPARENT);
        RECT r = { 0, al / 4, an, al / 4 + 60 };
        at_texto(dc, L"R2Beat 2013", r, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, v);
        DeleteObject(t);
    }
    if (g_at_pix) {
        GdiFlush();
        DWORD t = GetTickCount() - g_at_pantalla_t0;
        COLORREF fondo = g_at_navidad ? RGB(6, 14, 38) : RGB(25, 15, 60);   /* en Navidad, azul de noche */
        for (int y = al - 64; y < al; y++)                                  /* abajo se oscurece de a poco */
            for (int x = 0; x < an; x++) at_mezclar(x, y, fondo, 230 * (y - (al - 64)) / 64);
        if (g_at_navidad) at_nevar(an, al, t);
        int x0 = 14, x1 = an - 14, y0 = al - 20, y1 = al - 10;              /* la barra redondeada */
        int lleno = x0 + (x1 - x0) * g_at_pct / 100;
        if (lleno < x0 + (y1 - y0)) lleno = x0 + (y1 - y0);
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                int pista = at_capsula(x, y, x0, y0, x1, y1);
                if (!pista) continue;
                at_mezclar(x, y, g_at_navidad ? RGB(4, 30, 16) : RGB(10, 6, 30), 170 * pista / 16);   /* la pista: oscura */
                int barra = g_at_pct > 0 && x < lleno ? at_capsula(x, y, x0, y0, lleno, y1) : 0;
                if (barra) at_mezclar(x, y, g_at_navidad ? at_baston(x, y, y0, y1, t) : at_degradado(x, x0, x1),
                                      255 * barra / 16);
            }
        if (g_at_navidad && g_at_pct > 0) at_copo(lleno - (y1 - y0) / 2, (y0 + y1) / 2, 3, 200, an, al);  /* la punta brilla */
    }
    WCHAR cuanto[16];
    wsprintfW(cuanto, L"%d %%", g_at_pct);
    HFONT f = CreateFontW(-15, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    HGDIOBJ v = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    RECT r = { 14, al - 44, an - 14, al - 23 };
    at_texto(dc, L"Verificando el juego\u2026", r, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    at_texto(dc, cuanto, r, DT_RIGHT | DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, v);
    DeleteObject(f);
}

static LRESULT CALLBACK at_pantalla_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT c;
        GetClientRect(w, &c);
        HDC mem = CreateCompatibleDC(dc);                                   /* sin parpadeo */
        BITMAPINFO bi = { 0 };
        bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
        bi.bmiHeader.biWidth = c.right;
        bi.bmiHeader.biHeight = -c.bottom;                                  /* de arriba hacia abajo */
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        void *pix = NULL;
        HBITMAP lienzo = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &pix, NULL, 0);
        HGDIOBJ viejo = SelectObject(mem, lienzo);
        g_at_pix = (DWORD *)pix;
        g_at_pix_an = c.right;
        at_pintar(w, mem);
        g_at_pix = NULL;
        BitBlt(dc, 0, 0, c.right, c.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, viejo);
        DeleteObject(lienzo);
        DeleteDC(mem);
        EndPaint(w, &ps);
        return 0;
    }
    if (m == WM_TIMER) {
        DWORD pasado = GetTickCount() - g_at_pantalla_t0;
        if (!g_at_listo) {                       /* sube rápido y se frena antes del 95 % (no sabemos cuánto falta) */
            int hay = 0;
            if (pasado >= (DWORD)g_at_pantalla_min) EnumWindows(at_buscar_juego, (LPARAM)&hay);
            g_at_listo = hay || pasado >= (DWORD)g_at_pantalla_max;
            if (!g_at_listo) g_at_pct = (int)(95 * pasado / (pasado + (DWORD)g_at_pantalla_min / 2));
        } else if (g_at_pct < 100) {
            g_at_pct = g_at_pct + 6 > 100 ? 100 : g_at_pct + 6;           /* ya está el juego: llega al 100 % */
        } else if (++g_at_listo > 10) {                                    /* y se queda en 100 % un ratito */
            DestroyWindow(w);
            return 0;
        }
        InvalidateRect(w, NULL, FALSE);
        return 0;
    }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, wp, lp);
}

static DWORD WINAPI at_hilo_pantalla(LPVOID nada)
{
    (void)nada;
    g_at_pantalla_t0 = GetTickCount();
    if (g_at_imagen_ruta[0])
        g_at_imagen = (HBITMAP)LoadImageA(NULL, g_at_imagen_ruta, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE | LR_CREATEDIBSECTION);
    int an = 480, al = 270;
    if (g_at_imagen) {
        BITMAP b;
        GetObjectA(g_at_imagen, sizeof(b), &b);
        an = b.bmWidth > 900 ? 900 : b.bmWidth;
        al = b.bmWidth > 900 ? b.bmHeight * 900 / b.bmWidth : b.bmHeight;
    }
    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = at_pantalla_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_APPSTARTING);
    wc.lpszClassName = L"R2AT_Pantalla";
    RegisterClassW(&wc);
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);                  /* el escritorio sin la barra de tareas */
    int x = area.right - an - 12, y = area.bottom - al - 12;                /* de fábrica: abajo a la derecha */
    if (g_at_pantalla_centro) {
        x = area.left + (area.right - area.left - an) / 2;
        y = area.top + (area.bottom - area.top - al) / 2;
    }
    g_at_pantalla = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, wc.lpszClassName,
                                    L"Sistema de Prevención de Hackeo", WS_POPUP, x, y, an, al, NULL, NULL,
                                    wc.hInstance, NULL);
    if (!g_at_pantalla) return 0;
    ShowWindow(g_at_pantalla, SW_SHOWNOACTIVATE);
    SetTimer(g_at_pantalla, 1, 30, NULL);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    if (g_at_imagen) DeleteObject(g_at_imagen);
    apuntar("  [antitrampa] pantalla de prevención cerrada a los %lu ms", GetTickCount() - g_at_pantalla_t0);
    return 0;
}

/* ★ 03-dic · EL RETO DE MEMORIA (anonimo03 eligió «Reto de memoria»). El reto del latido resume el ARCHIVO de la dll
 *   y el número lo elige ella misma: una dll parcheada EN MEMORIA (por ejemplo, con el antitrampa apagado a mano) lo
 *   seguía pasando. Ahora, al terminar cada carrera, el SERVER manda un número suyo, distinto para cada jugador
 *   (cartel12.c: el bloque «RM» de la cola C2), y la dll contesta el md5 de ese número + su código TAL COMO ESTÁ EN
 *   MEMORIA (las secciones ejecutables). El server hace la misma cuenta con su copia de la dll, reubicada a la base que
 *   se informa: sólo coincide si nadie tocó el código. Además va cuántos bytes difieren del archivo de la dll en el
 *   disco y el primero (RVA): si no coincide, eso dice DÓNDE la tocaron (una superposición, un parche).
 *   Corre en un hilo suyo (no frena el juego) y uno por vez. */
static volatile LONG g_at_reto2_vivo = 0, g_at_reto2_ocupado = 0;
static DWORD at_reto2_largo(const IMAGE_SECTION_HEADER *s)
{
    return s->Misc.VirtualSize < s->SizeOfRawData ? s->Misc.VirtualSize : s->SizeOfRawData;
}
/* bytes del código en memoria distintos de los del archivo (reubicado a esta base); -1 = no se pudo comparar */
static int at_reto2_diferencias(BYTE *img, IMAGE_NT_HEADERS32 *nt, BYTE *archivo, DWORD tam, DWORD *primera)
{
    IMAGE_NT_HEADERS32 *nf = at_cabecera(archivo);
    if (!nf || nf->FileHeader.NumberOfSections != nt->FileHeader.NumberOfSections) return -1;
    DWORD delta = (DWORD)(ULONG_PTR)img - nf->OptionalHeader.ImageBase;
    IMAGE_DATA_DIRECTORY rd = nf->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nf);
    int dif = 0;
    for (int i = 0; i < nf->FileHeader.NumberOfSections; i++) {
        if (!(s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        DWORD va = s[i].VirtualAddress, t = at_reto2_largo(&s[i]);
        if (s[i].PointerToRawData + t > tam) return -1;
        BYTE *c = (BYTE *)HeapAlloc(GetProcessHeap(), 0, t ? t : 1);
        if (!c) return -1;
        CopyMemory(c, archivo + s[i].PointerToRawData, t);
        /* las reubicaciones, leídas de la tabla de la MEMORIA (la del archivo es la misma, mapeada) */
        for (DWORD o = 0; delta && rd.Size && o + 8 <= rd.Size;) {
            IMAGE_BASE_RELOCATION *b = (IMAGE_BASE_RELOCATION *)(img + rd.VirtualAddress + o);
            if (b->SizeOfBlock < 8 || o + b->SizeOfBlock > rd.Size) break;
            const WORD *e = (const WORD *)(b + 1);
            for (DWORD j = 0; j < (b->SizeOfBlock - 8) / 2; j++) {
                if ((e[j] >> 12) != IMAGE_REL_BASED_HIGHLOW) continue;
                DWORD r = b->VirtualAddress + (e[j] & 0xFFF);
                if (r >= va && r + 4 <= va + t) *(DWORD *)(c + (r - va)) += delta;
            }
            o += b->SizeOfBlock;
        }
        for (DWORD j = 0; j < t; j++)
            if (c[j] != img[va + j] && !dif++) *primera = va + j;
        HeapFree(GetProcessHeap(), 0, c);
    }
    return dif;
}
static DWORD WINAPI at_reto2_hilo(LPVOID x)
{
    DWORD nonce = (DWORD)(ULONG_PTR)x, primera = 0;
    HMODULE yo = NULL;
    IMAGE_NT_HEADERS32 *nt = NULL;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(void *)at_reto2_hilo, &yo))
        nt = at_cabecera((BYTE *)yo);
    if (nt) {
        BYTE *img = (BYTE *)yo, nb[4];
        IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
        const BYTE *p[12];
        DWORD n[12];
        int k = 0;
        CopyMemory(nb, &nonce, 4);
        p[k] = nb; n[k++] = 4;
        for (int i = 0; i < nt->FileHeader.NumberOfSections && k < 12; i++)
            if (s[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) { p[k] = img + s[i].VirtualAddress; n[k++] = at_reto2_largo(&s[i]); }
        char h[33], ruta[MAX_PATH];
        at_md5_partes(p, n, k, h);
        int dif = -1;
        DWORD tam = 0;
        BYTE *archivo = GetModuleFileNameA(yo, ruta, MAX_PATH) ? at_leer_archivo(ruta, &tam) : NULL;
        if (archivo) {
            dif = at_reto2_diferencias(img, nt, archivo, tam, &primera);
            HeapFree(GetProcessHeap(), 0, archivo);
        }
        at_encolar("R2AT reto2=%08lX base=%08lX h=%s dif=%d primera=%08lX", (unsigned long)nonce,
                   (unsigned long)(ULONG_PTR)img, h, dif, (unsigned long)primera);
    }
    InterlockedExchange(&g_at_reto2_ocupado, 0);
    return 0;
}
/* desde cartel12.c (el hilo de la red del juego): sólo lo anota y lanza el hilo */
static void at_reto2_pedir(DWORD nonce)
{
    if (!nonce || !g_at_reto2_vivo || InterlockedCompareExchange(&g_at_reto2_ocupado, 1, 0)) return;
    HANDLE h = CreateThread(NULL, 0, at_reto2_hilo, (LPVOID)(ULONG_PTR)nonce, 0, NULL);
    if (h) CloseHandle(h);
    else InterlockedExchange(&g_at_reto2_ocupado, 0);
}

#define AT_LATIDO_S 60
static DWORD WINAPI at_hilo(LPVOID nada)
{
    (void)nada;
    char exe[MAX_PATH], dll[40] = "?";
    DWORD tam = 0;
    /* ★ 26-nov: el md5 de NUESTRA dll (los 12 primeros): qué build tiene el jugador. Va antes que el del exe porque
     *   at_md5 escribe en g_at_md5. */
    HMODULE yo = NULL;
    /* ★ 28-nov · EL RETO: el archivo de la dll queda en memoria; en cada latido va el md5 (8) de 256 bytes de él, en una
     *   posición que sale de `n` (al azar, va en el «hola») y del número de latido. El server tiene nuestras dll y hace
     *   la misma cuenta: una dll recompilada no la acierta (salvo que lleve la original entera adentro). */
    BYTE *propio = NULL;
    DWORD propio_n = 0, nonce = (GetTickCount() * 2654435761u) ^ (GetCurrentProcessId() << 16) ^ (DWORD)(ULONG_PTR)&tam;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(void *)at_hilo, &yo) && GetModuleFileNameA(yo, exe, MAX_PATH)) {
        propio = at_leer_archivo(exe, &tam);
        if (propio) {
            at_md5(propio, tam);
            lstrcpynA(dll, g_at_md5, 13);
            propio_n = tam;
        }
    }
    BYTE *archivo = GetModuleFileNameA(NULL, exe, MAX_PATH) ? at_leer_archivo(exe, &tam) : NULL;
    if (archivo) {
        at_md5(archivo, tam);
        HeapFree(GetProcessHeap(), 0, archivo);
    }
    if (g_at_previo > 0)
        at_encolar("R2AT v=1 exe=%s previo=%d previo_va=0x%08X dll=%s lat=%d n=%08lX", g_at_md5, g_at_previo,
                   g_at_previo_va, dll, AT_LATIDO_S, (unsigned long)nonce);
    else
        at_encolar("R2AT v=1 exe=%s previo=%d dll=%s lat=%d n=%08lX", g_at_md5, g_at_previo, dll, AT_LATIDO_S,
                   (unsigned long)nonce);
    int depurador = 0;
    DWORD latidos = 0;
    for (DWORD vuelta = 0;; vuelta++) {
        Sleep(5000);
        InterlockedIncrement(&g_at_vueltas);
        if (vuelta % (AT_LATIDO_S / 5) == 0) {                   /* ★ 26-nov: el LATIDO (el server nota si se calla) */
            int abiertas = 0;
            for (DWORD p = 0; p < g_at_paginas; p++) abiertas += g_at_abiertas[p] > 0;
            ++latidos;
            char reto[16] = "-", ritmo[64] = "";
            if (propio && propio_n > 512) {                      /* ★ 28-nov: el reto */
                DWORD off = (nonce * 2654435761u + latidos * 40503u) % (propio_n - 256);
                at_md5(propio + off, 256);
                lstrcpynA(reto, g_at_md5, 9);
            }
            EnterCriticalSection(&g_at_cs);                      /* ★ 28-nov: el ritmo del último minuto */
            LONG np = g_at_pulsos; LONGLONG su = g_at_p_suma, cu = g_at_p_cuad;
            g_at_pulsos = 0; g_at_p_suma = g_at_p_cuad = 0;
            LeaveCriticalSection(&g_at_cs);
            if (np >= 20) {
                LONGLONG med = su / np, var = cu / np - med * med;
                int sd = 0;
                while ((LONGLONG)(sd + 1) * (sd + 1) <= var && sd < 1000) sd++;
                wsprintfA(ritmo, " pulsos=%ld med=%d sd=%d", (long)np, (int)med, sd);
            }
            at_encolar("R2AT latido=%lu perdidas=%ld abiertas=%d h=%s%s", (unsigned long)latidos, (long)g_at_perdidas,
                       abiertas, reto, ritmo);
        }
        at_revisar_codigo();
        at_revisar_ganchos();
        at_cerrar_juego();
        at_revisar_teclas();
        if (vuelta % 2 == 0) at_revisar_hilos();
        if (vuelta % 3 == 0) at_revisar_modulos();
        if (vuelta % 6 == 0) { at_revisar_memoria(); at_revisar_procesos(); at_revisar_firmas(); }
        if (vuelta % 6 == 3) at_revisar_manijas_de(GetCurrentProcessId());   /* ★ 24-nov: quién escribe nuestra memoria */
        if (!depurador && IsDebuggerPresent()) { depurador = 1; at_encolar("R2AT depurador=1"); }
    }
    return 0;
}

/* (DllMain, lo más temprano posible: ANTES de que cualquier módulo parchee) */
static void antitrampa_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("antitrampa", "activo", 1, ini)) {
        apuntar("  [antitrampa] apagado ([antitrampa] activo=0): sólo se le avisa al server");
        /* ★ 26-nov: en vez de callar, un renglón: el server lo ve (`antitrampa_apagado`). Sin la copia ni los hilos. */
        InitializeCriticalSection(&g_at_cs);
        g_at_solo_envio = (BYTE *)GetModuleHandleA(NULL);
        at_encolar("R2AT apagado=1");
        return;
    }
    g_at_cerrar = GetPrivateProfileIntA("antitrampa", "cerrar", 0, ini);   /* ★ 24-nov: de fábrica, NO cierra */
    if (GetPrivateProfileIntA("antitrampa", "pantalla", 1, ini)) {
        char nombre[MAX_PATH];
        GetPrivateProfileStringA("antitrampa", "imagen", "antitrampa_pantalla.bmp", nombre, sizeof(nombre), ini);
        if (nombre[0] && !at_busca(nombre, "\\") && !at_busca(nombre, "/")) {           /* sólo junto a la dll */
            lstrcpyA(g_at_imagen_ruta, g_carpeta);
            lstrcatA(g_at_imagen_ruta, nombre);
            if (GetFileAttributesA(g_at_imagen_ruta) == INVALID_FILE_ATTRIBUTES) g_at_imagen_ruta[0] = 0;
        }
        g_at_pantalla_min = GetPrivateProfileIntA("antitrampa", "pantalla_min", 3000, ini);
        g_at_pantalla_max = GetPrivateProfileIntA("antitrampa", "pantalla_max", 8000, ini);
        g_at_pantalla_centro = GetPrivateProfileIntA("antitrampa", "pantalla_centro", 0, ini);
        g_at_navidad = GetPrivateProfileIntA("antitrampa", "pantalla_navidad", 1, ini);
        if (g_at_pantalla_max < g_at_pantalla_min) g_at_pantalla_max = g_at_pantalla_min;
        HANDLE hp = CreateThread(NULL, 0, at_hilo_pantalla, NULL, 0, NULL);
        if (hp) CloseHandle(hp);
    }
    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
    IMAGE_NT_HEADERS32 *nt = base ? at_cabecera(base) : NULL;
    if (!nt) return;
    DWORD paginas = (nt->OptionalHeader.SizeOfImage + AT_PAGINA - 1) / AT_PAGINA;
    HANDLE heap = GetProcessHeap();
    g_at_vigila = (BYTE *)HeapAlloc(heap, HEAP_ZERO_MEMORY, paginas);
    g_at_sospecha = (BYTE *)HeapAlloc(heap, HEAP_ZERO_MEMORY, paginas);
    g_at_informada = (BYTE *)HeapAlloc(heap, HEAP_ZERO_MEMORY, paginas);
    g_at_abiertas = (volatile LONG *)HeapAlloc(heap, HEAP_ZERO_MEMORY, paginas * sizeof(LONG));
    g_at_copia = (BYTE *)HeapAlloc(heap, 0, (SIZE_T)paginas * AT_PAGINA);
    if (!g_at_vigila || !g_at_sospecha || !g_at_informada || !g_at_abiertas || !g_at_copia) {
        apuntar("  [antitrampa] ⛔ sin memoria para la copia del exe: apagado");
        return;
    }
    int vigiladas = 0;
    IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
        if (s[i].Characteristics & IMAGE_SCN_MEM_WRITE) continue;
        DWORD p0 = s[i].VirtualAddress / AT_PAGINA;
        DWORD p1 = (s[i].VirtualAddress + s[i].Misc.VirtualSize + AT_PAGINA - 1) / AT_PAGINA;
        for (DWORD p = p0; p < p1 && p < paginas; p++) {
            g_at_vigila[p] = 1;
            CopyMemory(g_at_copia + (SIZE_T)p * AT_PAGINA, base + (SIZE_T)p * AT_PAGINA, AT_PAGINA);
            vigiladas++;
        }
    }
    g_at_paginas = paginas;
    InitializeCriticalSection(&g_at_cs);
    g_at_ini = base;                                             /* desde acá la envoltura anota */
    char exe[MAX_PATH];
    DWORD tam = 0;
    BYTE *archivo = GetModuleFileNameA(NULL, exe, MAX_PATH) ? at_leer_archivo(exe, &tam) : NULL;
    if (archivo) {
        g_at_previo = at_comparar_con_disco(archivo, tam, &g_at_previo_va);
        HeapFree(heap, 0, archivo);
    }
    apuntar("  [antitrampa] ★ vigilo %d páginas de sólo lectura del exe; contra el disco: %d distintas%s",
            vigiladas, g_at_previo, g_at_previo > 0 ? " ⛔ (alguien lo tocó antes que nosotros)" : "");
    g_at_reto2_vivo = 1;                                         /* ★ 03-dic: ya puede contestar el reto de memoria */
    HANDLE h = CreateThread(NULL, 0, at_hilo, NULL, 0, NULL);
    if (h) CloseHandle(h);
    h = CreateThread(NULL, 0, at_hilo_teclado, NULL, 0, NULL);
    if (h) CloseHandle(h);
}
