/* letras_banco.c — el estilos_texto.c de la dll, TAL CUAL, en un programita aparte (sin el juego). Lo usa probar_letras_rapidas.py.
 *   igual            la cuenta rápida contra la larga, píxel por píxel: los 28 estilos, 2 nombres, 180 instantes
 *   igual torcido    lo mismo con la rápida torcida a propósito (el control al revés: tiene que dar MAL)
 *   vel [seg] [fps]  con un Direct3D 9 y un ID3DXFont de verdad: cuánto se lleva cada parte, con 12 corredores con crayón
 *   estilo           cuánto tarda en pintarse cada estilo */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d9.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
static char g_carpeta[MAX_PATH] = "";
static void apuntar(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); printf("\n"); fflush(stdout); }
static int g_dispositivo_es_ex = 0;
typedef struct { INT Pitch; void *pBits; } CALC_BLOQUEO;
typedef long (__stdcall *T_BLOQUEAR)(void *tex, UINT nivel, CALC_BLOQUEO *r, const RECT *rc, DWORD b);
typedef long (__stdcall *T_SOLTAR)(void *tex, UINT nivel);
static int id_a_ancho(const char *s, WCHAR *w, int cap) { return MultiByteToWideChar(1252, 0, s, -1, w, cap); }
static int bru_mirar(const DWORD *va, const DWORD *dst, int n, const char *q) { return 1; }
static int bru_desviar(DWORD va, DWORD destino, void *nuevo, const char *q) { return 1; }
#include "estilos_texto.c"
static void rfs_en_texto(int x, int y, DWORD *col) {}
static DWORD g_banco_antes[EL_LADO * EL_LADO];
static IDirect3DDevice9 *dv;
static void *__fastcall dame_dev(void *yo, void *nada) { return dv; }
typedef HRESULT (WINAPI *CREAF)(IDirect3DDevice9 *, INT, UINT, UINT, UINT, BOOL, DWORD, DWORD, DWORD, DWORD, const char *, void **);
static const struct { int n; const char *s; int f; } T[] = {   /* los del server de prueba: nombre y círculo, uno por asiento */
    { 0, "NeonDoradoXX", 0 }, { 9, "ArcoirisNeon", 0 }, { 10, "admin03", 0 }, { 18, "Lord.Fenix", 0 }, { 14, "OroBrillante", 0 }, { 2, "MMMMMMMMMMMM", 0 },
    { 20, "Cursivo.Azul", 0 }, { 21, "Cursivo.Rosa", 0 }, { 22, "Medieval_Az", 0 }, { 23, "Medieval_Ro", 0 }, { 11, "Galaxia_1234", 0 }, { 15, "Ola-Roja-Nue", 0 },
    { 9, "Corredor9", 1 }, { 10, "Corredor9", 1 }, { 19, "Corredor9", 1 }, { 14, "Corredor9", 1 }, { 2, "Corredor9", 1 },
    { 24, "Corredor9", 1 }, { 25, "Corredor9", 1 }, { 26, "Corredor9", 1 }, { 27, "Corredor9", 1 }, { 11, "Corredor9", 1 } };
#define NT ((int)(sizeof(T) / sizeof(T[0])))
int main(int c, char **v)
{
    SetConsoleOutputCP(65001);
    if (c < 2) return 1;
    if (!strcmp(v[1], "igual")) {
        static DWORD larga[EL_LADO * EL_LADO];
        int peor = 0, mal = 0;
        estilos_texto_iniciar();
        for (int car = 0; car < 2; car++) for (int i = 0; i < EST_N * 2; i++) {
            g_el_carrera = car ? (GetTickCount() | 1) - 2 : 0;
            EL_ENT *e = el_buscar(i & 1 ? "\xD1" "and\xFA_27g" : "Corredor9", i / 2, i & 1 ? 12 : 14, 70, 0);
            if (!e) return printf("no se armó el estilo %d\n", i / 2), 1;
            if (c > 2 && e->horno.fijo) for (int q = 0; q < e->w * e->h; q++) e->horno.fijo[4 * q] += 640;
            int esta = 0;
            for (int k = 0; k < 90; k++) {                     /* a saltos, y de a cuadritos como en el juego */
                long long ms = 1000000000LL + (k < 45 ? k * 397 : k * 33);
                el_componer_largo(e, ms);
                CopyMemory(larga, g_el_px, sizeof(larga));
                if (k) CopyMemory(g_el_px, g_banco_antes, sizeof(larga));      /* la rápida pinta sobre SU cuadro anterior */
                el_componer(e, ms);
                CopyMemory(g_banco_antes, g_el_px, sizeof(larga));
                for (int y = 0; y < e->h; y++) for (int x = 0; x < e->w * 4; x++) {
                    int d = ((BYTE *)&g_el_px[(e->ay + y) * EL_LADO + e->ax])[x] - ((BYTE *)&larga[(e->ay + y) * EL_LADO + e->ax])[x];
                    if (d < 0) d = -d;
                    if (d > esta) esta = d;
                }
            }
            if (esta > peor) peor = esta;
            if (esta > 2) mal++;
        }
        printf("RESULTADO: %d de %d distintos, la mayor diferencia %d de 255\n", mal, EST_N * 4, peor);
        return mal ? 2 : 0;
    }
    HWND w = CreateWindowA("STATIC", "banco", WS_POPUP, 0, 0, 1024, 768, 0, 0, 0, 0);          /* no se muestra */
    IDirect3D9 *d = Direct3DCreate9(32);
    D3DPRESENT_PARAMETERS pp = { 0 };
    pp.Windowed = 1; pp.SwapEffect = D3DSWAPEFFECT_COPY; pp.BackBufferFormat = D3DFMT_X8R8G8B8; pp.BackBufferWidth = 1024; pp.BackBufferHeight = 768; pp.hDeviceWindow = w; pp.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    if (FAILED(d->lpVtbl->CreateDevice(d, 0, D3DDEVTYPE_HAL, w, D3DCREATE_HARDWARE_VERTEXPROCESSING, &pp, &dv))) return printf("sin dispositivo\n"), 1;
    CREAF cf = (CREAF)GetProcAddress(LoadLibraryA("d3dx9_36.dll"), "D3DXCreateFontA");
    void *f[2]; cf(dv, 14, 0, 400, 1, 0, 0, 0, 0, 0, "Verdana", &f[0]); cf(dv, 12, 0, 400, 1, 0, 0, 0, 0, 0, "Lucida console", &f[1]);
    estilos_texto_iniciar();
    g_est_base = calloc(1, 0x700000);
    static void *vt[64]; static void **obj = vt; vt[0x58 / 4] = (void *)dame_dev; *(void **)ESTV(0x931498) = &obj;
    if (!strcmp(v[1], "estilo")) {                             /* us por cada pintada, estilo por estilo */
        el_textura(dv); g_el_medir = 1; g_el_carrera = (GetTickCount() | 1) - 2;
        for (int n = 0; n < EST_N; n++) {
            EL_ENT *e = el_buscar(n >= 24 || n == 19 ? "Corredor9" : "Cursivo.Azul", n, 14, 90, 0);
            LONGLONG t = el_reloj(); int q = 0;
            for (; q < 1200; q++) el_componer(e, 1000000000LL + q * 33);
            printf("%2d anim %d  %3dx%-3d %6.1f us\n", n, g_est[n].anim, e->w, e->h, (el_reloj() - t) * 1e6 / g_est_hz.QuadPart / q);
        }
        return 0;
    }
    g_el_medir = 1;
    int seg = c > 2 ? atoi(v[2]) : 11, fps = c > 3 ? atoi(v[3]) : 55;
    LONGLONG t0 = el_reloj(), sig = t0; int cu = 0;
    while (el_reloj() - t0 < seg * g_est_hz.QuadPart) {
        g_el_carrera = (GetTickCount() | 1) - 2;
        dv->lpVtbl->Clear(dv, 0, 0, 1, 0xFF203040, 1, 0); dv->lpVtbl->BeginScene(dv);
        for (int i = 0; i < NT; i++) {
            int x = 20 + (i % 6) * 160, y = 40 + (i / 6) * 60 + cu % 3;
            if (!el_texto(f[T[i].f], x, y, T[i].s, T[i].n, NULL)) printf("no dibujó %d\n", i);
        }
        dv->lpVtbl->EndScene(dv); dv->lpVtbl->Present(dv, 0, 0, 0, 0); cu++;
        sig += g_est_hz.QuadPart / fps; while (el_reloj() < sig) Sleep(0);
    }
    printf("%d cuadros\n", cu);
    return 0;
}
