/* ═══════════════════════════════════════════════════════════════════════════
 * caras.c — LAS CARAS POR SEXO: el mismo número de cara sirve para una de chico
 *           y otra de chica (28-sep-2026)
 *
 *   ⛔ EL PROBLEMA. El 2013 guarda el número de cara ("Face Index") en UN BYTE: al
 *     cargar face.txt (0x523bbf), en el paquete de la sala (FF0C/FF15, 1 byte), en el
 *     ocupante (+0x1A5) y en la ruta. Hay 255 lugares y XYX trae ~230 caras más.
 *     El KR, el 2019 y XYX lo resolvieron recompilando con u16: portarlo son ~70
 *     lugares y cambiar el protocolo (medido; repo «Servidor R2Beat 2013 - traer del KR»,
 *     documentacion/TRAER_DEL_KR.md, "Caras").
 *
 *   ★ EL TRUCO: UN solo lugar. La función que arma la ruta de la carpeta
 *     (0x511B50) ya recibe el personaje que se dibuja (edi = char_id) y el objeto de
 *     tablas (esi), y el exe tiene GetGender (0x5105E0 = [hero+0x3C]: 0 chico, 1 chica).
 *     Las caras de chico y de chica son dibujos DISTINTOS (0 de 23 .dds iguales en los
 *     pares) ⇒ si la carpeta sale de (sexo, número), el mismo byte vale para DOS caras.
 *
 *     original, en 0x511BE6 (25 bytes):
 *         cmp bl,0x32 / jne / mov bl,0x31          ; la 50 se dibuja como la 49
 *         movzx ecx,bl / push ecx / push "rnr_char/FACE/%02d/" / push ebp
 *         call sprintf / add esp,0xC / jmp 0x511C20
 *     nuevo: jmp a una rutina propia que hace lo mismo, pero con
 *         carpeta = g_caras[sexo][bl]           (u16: la carpeta puede ser > 255)
 *
 *   ★ La tabla arranca en la IDENTIDAD (y la 50 -> 49, como el original): sin datos,
 *     el juego se comporta EXACTAMENTE igual que sin el parche. Las caras nuevas se
 *     declaran en `d3d9_caras.ini`, al lado de la dll:
 *         [chico]            [chica]
 *         17=300             17=301        ; el byte 17 dibuja la carpeta 300 / 301
 *   ⚠ Perilla: [caras] activo=0 en d3d9_proxy.ini lo apaga (ni engancha).
 *   ⚠ Se INCLUYE desde d3d9_proxy.c (después de `escribir_bytes`). No se compila suelta.
 * ═══════════════════════════════════════════════════════════════════════════ */

static WORD g_caras[2][256];
/* (copia de pruebas, 29-nov) la PÁGINA 2: los clones 130910 (chico) / 130911 (chica) de hero.txt — misma malla que
 * el básico; el byte de cara vale OTRA carpeta ([chico2]/[chica2] de d3d9_caras.ini). 0 = como la página 1. */
static WORD g_caras2[2][256];
/* (copia de pruebas, 30-nov) las caras NUEVAS de los 2 «model» (Galán 140022 / Belleza 150023): [model_chico] /
 * [model_chica] de d3d9_caras.ini. El chequeo de CharType de los model mira la PRIMERA fila del byte (0x50EAD0): por
 * eso van en los bytes de las caras model del OTRO sexo (su primera fila ya es CharType=1). 0 = su carpeta de siempre. */
static WORD g_carasM[2][256];
static WORD __cdecl caras_carpeta(DWORD char_id, int sexo, int byte)
{
    int s = sexo ? 1 : 0;
    byte &= 0xFF;
    if ((char_id == 130910 || char_id == 130911) && g_caras2[s][byte]) return g_caras2[s][byte];
    /* (copia de pruebas) los 2 «model» (CharType=1: 140022 / 150023) dibujan SU carpeta de siempre: así los 28
     * bytes de sus caras quedan libres para el chico y la chica básicos ([chico]/[chica] del ini) */
    if (char_id == 140022 || char_id == 150023)
        return g_carasM[s][byte] ? g_carasM[s][byte] : (WORD)(byte == 50 ? 49 : byte);
    return g_caras[s][byte];
}

static void caras_cargar_seccion_en(WORD tabla[2][256], const char *ini, const char *seccion, int sexo)
{
    static char buf[32768];
    DWORD n = GetPrivateProfileSectionA(seccion, buf, sizeof(buf), ini);
    int cuantas = 0;
    for (char *p = buf; p < buf + n && *p; p += lstrlenA(p) + 1) {
        /* "17=300" (se ignoran espacios y comentarios que empiecen con ; o #) */
        const char *q = p;
        while (*q == ' ' || *q == '\t') q++;
        if (*q == ';' || *q == '#') continue;
        int byte = 0, carpeta = 0, vio_igual = 0;
        for (; *q; q++) {
            if (*q >= '0' && *q <= '9') {
                if (vio_igual) carpeta = carpeta * 10 + (*q - '0');
                else byte = byte * 10 + (*q - '0');
            } else if (*q == '=') vio_igual = 1;
            else if (*q == ';' || *q == '#') break;
        }
        if (!vio_igual || byte < 1 || byte > 255 || carpeta < 1 || carpeta > 65535) {
            apuntar("  [caras] ⚠ [%s] renglón raro, lo ignoro: %s", seccion, p);
            continue;
        }
        tabla[sexo][byte] = (WORD)carpeta;
        cuantas++;
    }
    apuntar("  [caras] [%s]: %d cara(s) movidas de carpeta", seccion, cuantas);
}

static void caras_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("caras", "activo", 1, ini)) {
        apuntar("  [caras] apagado ([caras] activo=0)");
        return;
    }
    /* la identidad, con la 50 -> 49 del original */
    for (int s = 0; s < 2; s++)
        for (int b = 0; b < 256; b++)
            g_caras[s][b] = (WORD)(b == 50 ? 49 : b);
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_caras.ini");
    caras_cargar_seccion_en(g_caras, ini, "chico", 0);
    caras_cargar_seccion_en(g_caras, ini, "chica", 1);
    caras_cargar_seccion_en(g_caras2, ini, "chico2", 0);
    caras_cargar_seccion_en(g_caras2, ini, "chica2", 1);
    caras_cargar_seccion_en(g_carasM, ini, "model_chico", 0);
    caras_cargar_seccion_en(g_carasM, ini, "model_chica", 1);

    BYTE *base = (BYTE *)GetModuleHandleA(NULL);
#define CARAS_VA(va) ((DWORD)(base + ((va) - 0x400000)))
    BYTE *r = (BYTE *)VirtualAlloc(NULL, 128, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!r) {
        apuntar("  [caras] ⛔ no pude reservar memoria para la rutina");
        return;
    }
    int i = 0;
    DWORD v;
#define B(x) (r[i++] = (BYTE)(x))
#define D(x) (v = (DWORD)(x), r[i++] = (BYTE)v, r[i++] = (BYTE)(v >> 8), \
              r[i++] = (BYTE)(v >> 16), r[i++] = (BYTE)(v >> 24))
    /* entra con: bl = cara (1..255), esi = objeto de tablas, edi = char_id, ebp = buffer */
    B(0x57);                                   /* push edi              ; char_id               */
    B(0x8B); B(0xCE);                          /* mov ecx, esi          ; this                  */
    B(0xB8); D(CARAS_VA(0x005105E0));          /* mov eax, GetGender                            */
    B(0xFF); B(0xD0);                          /* call eax              ; al = sexo (ret 4)     */
    B(0x84); B(0xC0);                          /* test al, al                                   */
    B(0x0F); B(0x95); B(0xC0);                 /* setne al                                      */
    B(0x0F); B(0xB6); B(0xC0);                 /* movzx eax, al         ; 0 chico / 1 chica     */
    B(0x0F); B(0xB6); B(0xCB);                 /* movzx ecx, bl         ; el byte de la cara    */
    B(0x51);                                   /* push ecx                                      */
    B(0x50);                                   /* push eax                                      */
    B(0x57);                                   /* push edi              ; char_id               */
    B(0xB8); D(caras_carpeta);                 /* mov eax, caras_carpeta (cdecl)                */
    B(0xFF); B(0xD0);                          /* call eax              ; ax = la carpeta       */
    B(0x83); B(0xC4); B(0x0C);                 /* add esp, 0xC                                  */
    B(0x0F); B(0xB7); B(0xC0);                 /* movzx eax, ax                                 */
    B(0x50);                                   /* push eax              ; la carpeta            */
    B(0x68); D(CARAS_VA(0x0087DE60));          /* push "rnr_char/FACE/%02d/"                    */
    B(0x55);                                   /* push ebp              ; el buffer             */
    B(0xB8); D(CARAS_VA(0x0074F4BA));          /* mov eax, sprintf                              */
    B(0xFF); B(0xD0);                          /* call eax                                      */
    B(0x83); B(0xC4); B(0x0C);                 /* add esp, 0xC                                  */
    B(0xB8); D(CARAS_VA(0x00511C20));          /* mov eax, 0x511C20     ; donde seguía          */
    B(0xFF); B(0xE0);                          /* jmp eax                                       */
#undef B
#undef D

    /* el salto: 5 bytes sobre `cmp bl,0x32 / jne +2` (y la guarda mira los 25 que
     * reemplaza la rutina, para saber que el exe es el que creemos) */
    static const BYTE esp[25] = { 0x80, 0xFB, 0x32, 0x75, 0x02, 0xB3, 0x31, 0x0F, 0xB6, 0xCB,
                                  0x51, 0x68, 0x60, 0xDE, 0x87, 0x00, 0x55, 0xE8, 0xBE, 0xD8,
                                  0x23, 0x00, 0x83, 0xC4, 0x0C };
    BYTE nue[25];
    for (int k = 0; k < 25; k++) nue[k] = esp[k];
    DWORD sitio = CARAS_VA(0x00511BE6);
    DWORD rel = (DWORD)r - (sitio + 5);
    nue[0] = 0xE9;
    nue[1] = (BYTE)rel; nue[2] = (BYTE)(rel >> 8); nue[3] = (BYTE)(rel >> 16); nue[4] = (BYTE)(rel >> 24);
    {   /* (copia de pruebas) el básico acepta cualquier byte: 0x50F8A5 · 0x51698C · 0x516E19 */
        static const BYTE t[2] = { 0x84, 0xC0 }, c[2] = { 0x38, 0xC0 };
        int ok = escribir_bytes(0x0050F8A5, t, c, 2, "caras: chequeo del básico 1")
               & escribir_bytes(0x0051698C, t, c, 2, "caras: chequeo del básico 2")
               & escribir_bytes(0x00516E19, t, c, 2, "caras: chequeo del básico 3");
        apuntar("  [caras] %s el chequeo de CharType de los básicos", ok ? "★ sin" : "⛔ NO se pudo sacar");
    }
    if (escribir_bytes(0x00511BE6, esp, nue, 25, "caras por sexo"))
        apuntar("  [caras] ★ puesto: la carpeta de la cara sale de (sexo, número)");
    else
        VirtualFree(r, 0, MEM_RELEASE);
#undef CARAS_VA
}

/* ═══ (COPIA DE PRUEBAS de la Biblioteca, 29-nov) EL ESPÍA DE LAS CARAS ═════════════════════════════════════════════
 *   Para la «opción 2» (cara extendida): anotar QUIÉN pide cada cara. Se reescriben las 2 llamadas a 0x516930
 *   (thiscall(tablas, modelo, byte de cara, look*)) en 0x451949 y 0x451A09: pasan por ce_poner_cara, que anota
 *   (sitio, look, look-0x2110, look-0x2320, byte, char_id, look[1..11]) y llama a la original.
 *   [caras] espia=1 en d3d9_proxy.ini lo prende (apagado por omisión). */
typedef void (__attribute__((thiscall)) *F_CE_PONER)(void *tablas, int modelo, int cara, DWORD *look);
static int g_ce_n = 0;
static BYTE *g_ce_base = NULL;
#define CEV(x) (g_ce_base + ((DWORD)(x) - 0x400000))
static void ce_anotar(const char *sitio, int modelo, int cara, DWORD *look)
{
    if (g_ce_n++ > 400) return;
    apuntar("  [caras-espia] %s modelo=%d cara=%d look=%p (look-0x2110=%p look-0x2320=%p) char_id=%u "
            "partes=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u", sitio, modelo, cara, (void *)look,
            (void *)((BYTE *)look - 0x2110), (void *)((BYTE *)look - 0x2320), look ? look[0] : 0,
            look ? look[1] : 0, look ? look[2] : 0, look ? look[3] : 0, look ? look[4] : 0, look ? look[5] : 0,
            look ? look[6] : 0, look ? look[7] : 0, look ? look[8] : 0, look ? look[9] : 0, look ? look[10] : 0,
            look ? look[11] : 0);
}
static void __fastcall ce_poner_cara_a(void *tablas, void *nada, int modelo, int cara, DWORD *look)
{
    (void)nada;
    ce_anotar("0x451949", modelo, cara, look);
    ((F_CE_PONER)CEV(0x516930))(tablas, modelo, cara, look);
}
static void __fastcall ce_poner_cara_b(void *tablas, void *nada, int modelo, int cara, DWORD *look)
{
    (void)nada;
    ce_anotar("0x451A09", modelo, cara, look);
    ((F_CE_PONER)CEV(0x516930))(tablas, modelo, cara, look);
}
static void ce_llamada(DWORD sitio, void *nuevo)
{
    BYTE *s = CEV(sitio);
    DWORD destino = (DWORD)s + 5 + *(int *)(s + 1);
    if (s[0] != 0xE8 || destino != (DWORD)CEV(0x516930)) {
        apuntar("  [caras-espia] ⛔ 0x%06X no es «call 0x516930»: no se toca", sitio);
        return;
    }
    DWORD viejo = 0;
    VirtualProtect(s + 1, 4, PAGE_EXECUTE_READWRITE, &viejo);
    *(int *)(s + 1) = (int)((DWORD)nuevo - ((DWORD)s + 5));
    VirtualProtect(s + 1, 4, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, 5);
    apuntar("  [caras-espia] ★ 0x%06X -> espía", sitio);
}
static void caras_espia_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("caras", "espia", 0, ini)) return;
    g_ce_base = (BYTE *)GetModuleHandleA(NULL);
    ce_llamada(0x00451949, ce_poner_cara_a);
    ce_llamada(0x00451A09, ce_poner_cara_b);
}

/* (copia de pruebas) EL ESPÍA, 2.ª vuelta: las 4 llamadas a la que arma la RUTA (0x511B50:
 *   thiscall(tablas, char_id, cara, buffer, bandera)) — anota el sitio, los argumentos y 24 dwords de la pila de quien
 *   llama (para encontrar al personaje que se dibuja). */
typedef char *(__attribute__((thiscall)) *F_CE_RUTA)(void *tablas, DWORD char_id, int cara, char *buf, int bandera);
static char *ce_ruta_comun(const char *sitio, DWORD *pila, void *tablas, DWORD char_id, int cara, char *buf, int bandera)
{
    char *r = ((F_CE_RUTA)CEV(0x511B50))(tablas, char_id, cara, buf, bandera);
    if (g_ce_n++ < 400) {
        apuntar("  [caras-espia] ruta %s char_id=%u cara=%d bandera=%d -> %s", sitio, char_id, cara & 0xFF, bandera,
                r ? r : (buf ? buf : "?"));
        apuntar("  [caras-espia]   pila: %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X "
                "%08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X %08X", pila[0], pila[1], pila[2], pila[3],
                pila[4], pila[5], pila[6], pila[7], pila[8], pila[9], pila[10], pila[11], pila[12], pila[13], pila[14],
                pila[15], pila[16], pila[17], pila[18], pila[19], pila[20], pila[21], pila[22], pila[23]);
    }
    return r;
}
#define CE_RUTA(nombre, sitio) \
    static char *__fastcall nombre(void *tablas, void *nada, DWORD char_id, int cara, char *buf, int bandera) \
    { (void)nada; return ce_ruta_comun(sitio, (DWORD *)&bandera + 1, tablas, char_id, cara, buf, bandera); }
CE_RUTA(ce_ruta_1, "0x516A32")
CE_RUTA(ce_ruta_2, "0x516D3C")
CE_RUTA(ce_ruta_3, "0x516DB4")
CE_RUTA(ce_ruta_4, "0x57E88B")
static void ce_llamada_a(DWORD sitio, DWORD destino_esperado, void *nuevo)
{
    BYTE *s = CEV(sitio);
    if (s[0] != 0xE8 || (DWORD)s + 5 + *(int *)(s + 1) != (DWORD)CEV(destino_esperado)) {
        apuntar("  [caras-espia] ⛔ 0x%06X no llama a 0x%06X: no se toca", sitio, destino_esperado);
        return;
    }
    DWORD viejo = 0;
    VirtualProtect(s + 1, 4, PAGE_EXECUTE_READWRITE, &viejo);
    *(int *)(s + 1) = (int)((DWORD)nuevo - ((DWORD)s + 5));
    VirtualProtect(s + 1, 4, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), s, 5);
    apuntar("  [caras-espia] ★ 0x%06X -> espía (ruta)", sitio);
}
static void caras_espia_ruta_iniciar(void)
{
    if (!g_ce_base) return;
    ce_llamada_a(0x00516A32, 0x511B50, ce_ruta_1);
    ce_llamada_a(0x00516D3C, 0x511B50, ce_ruta_2);
    ce_llamada_a(0x00516DB4, 0x511B50, ce_ruta_3);
    ce_llamada_a(0x0057E88B, 0x511B50, ce_ruta_4);
}
