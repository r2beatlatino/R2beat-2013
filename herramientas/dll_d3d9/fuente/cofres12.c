/* cofres12.c — LOS 12 COFRES DEL COOPERATIVO DE 12 (03-dic-2026)
 *
 *   Eñeños: «que el modo cooperativo permita marcar 6 y 12 jugadores … los jugadores hicieron un bug para hacer que
 *   funcione, me dijeron que solamente no pagaba el cofre» · «rediseñar el cartel de resultado, como hicimos con el de
 *   12 … con 12 cofres … o lo que sea más barato».
 *
 *   Por qué no pagaba: el aplicador de premios del cliente (0x57D140) sólo suma si la caja es SUYA (0x57ABD0: la caja
 *   existe en la lista de la pantalla y su dueño == mi asiento), y la lista tiene 6 cajas. Con 12 corredores, del 7.º
 *   en adelante no queda caja ⇒ en su pantalla no cobra nada (documentacion/GORILA_CAJAS_DE_PREMIO.md §1).
 *
 *   Lo más barato y de fábrica: la pantalla arma sus cajas en 0x57DFC0 con un ciclo de 6 (`cmp esi,6` en 0x57E1EB) y
 *   cada caja es un modelo 3D puesto en una grilla de 3×2 que sale de una tabla de la pila (x −220 / 0 / 220,
 *   y 40 / −80; [esp+esi*8+0x48/+0x4C]). El resto (el clic, el dueño, el premio, el pago) recorre la LISTA, sea del
 *   largo que sea. ⇒ En la sala de 12 (g_gr_sala == 12) el ciclo va hasta 12 y las posiciones salen de una tabla
 *   nuestra (4 × 3 por defecto, [cofres12] en el ini para acomodarla sin compilar). En la de 6, todo de fábrica.
 *
 *   ★ Y LOS DATOS DEL GORILA: 0x568118 elige la fila de npcitemtable/itemappear por la cantidad de jugadores, y sólo
 *   las hay para 6/5/4/3 (`cmp al,6 · jne` …): con 12 no cargaba ninguna. El `jne` de 0x56812D pasa a `jb` ⇒ 6 o más
 *   usan la fila de 6 (la más parecida). Con 3..6, igual que siempre.
 *
 *   ⚠ La guarda: los sitios con sus bytes de fábrica; si uno no calza, no se toca nada (el del gorila va aparte).
 */
#define CF12V(x) (g_cf12_base + ((DWORD)(x) - 0x400000))

static BYTE *g_cf12_base = NULL;
static float g_cf12_pos[12][2];                 /* x, y de cada caja en la sala de 12 */
static DWORD g_cf12_n = 6;                       /* cuántas cajas arma la pantalla AHORA (lo pone la cueva) */
static int g_cf12_avisado = 0;

/* lo llama la cueva al principio de cada caja (esi = la caja): ¿sala de 12? → 12 y nuestra tabla */
static int g_cf12_cajas12 = 0;                 /* [cofres12] cajas12=1: las 12 cajas de fábrica (⛔ ver abajo) */
static int __cdecl cf12_doce(int caja)
{
    /* ⛔ 03-dic, medido: la pantalla de fábrica NO es sólo la lista — 6 retratos arriba, los números 1..6 en lugares
     *   fijos y arreglos internos de 6: con 12 cajas se ve rota y el cliente se cayó al pagar (0x57D08B, leyendo fuera).
     *   ⇒ Apagado por defecto: 6 cajas (el server también arma 6: COOP_DOCE_CAJAS). Lo que sigue sirviendo de acá: el
     *   gorila con 12 y que el cartel de 12 se corra cuando aparece la pantalla de cofres. */
    int doce = g_gr_sala == 12 && g_cf12_cajas12;
    if (g_gr_sala == 12) g_k12_cofres_de = g_gr_carreras;
    g_cf12_n = doce ? 12 : 6;
    if (doce && caja == 0 && g_cf12_avisado++ < 20)
        apuntar("  [cofres12] la pantalla de premios del cooperativo de 12: 12 cajas (grilla nuestra)");
    return doce;
}

/* ★ 03-dic · EL GORILA CON 12 (Eñeños: «la distancia del mono se ve 0 para el que está cerca» · «los ataques del mono no
 *   les llegan a los 12»). Medido en el exe (_trabajo/duo/_re_coop/gorila):
 *     · 0x54D890 distancia(asiento) empieza con `cmp dl,6 · jb · xor eax,eax · ret`: del 7.º en adelante, 0 m — y esa
 *       distancia decide también cuánto pega cada ataque (0x571D00) y la música de tensión. → `cmp dl,12`.
 *     · los ataques los decide el ANFITRIÓN (0x569710): la máscara de víctimas (0x5683F0) se arma en un BYTE (`mov al,1 ·
 *       shl al,cl · or bl,al`: del 9.º en adelante no entran), viaja en el FF4E 0x26 como A = máscara<<16 | tipo (el server
 *       releva el u32 entero), se guarda en [gorila+0x224] como byte y se recorre hasta 6 (0x56CFC5). → la máscara de 16
 *       bits de punta a punta (bts en vez de shl de 8; movzx de word; mov word en +0x224, el +0x225 no lo usa nadie) y el
 *       recorrido hasta 12. ⚠ Todos los clientes con esta dll: uno viejo lee los 8 de abajo (como hoy).
 *     · las tablas por cantidad de jugadores (6/5/4/3): 0x56CA8E fila de 6 con 6 o más (como 0x56812B); 0x56C916 el
 *       puesto (0..11) se escala a 0..5 dentro de la fila de 6 (el puesto 11 caía en la fila de 5). */
static int g_gor12_hechos = 0;
static void gor12_pisar(DWORD va, const BYTE *fab, int n, const BYTE *nuevo, const char *que)
{
    DWORD viejo;
    if (memcmp(CF12V(va), fab, n)) { apuntar("  [cofres12] ⚠ gorila: 0x%06X (%s) no es el de fábrica", va, que); return; }
    VirtualProtect(CF12V(va), n, PAGE_EXECUTE_READWRITE, &viejo);
    CopyMemory(CF12V(va), nuevo, n);
    VirtualProtect(CF12V(va), n, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), CF12V(va), n);
    g_gor12_hechos++;
}

static void gorila12_iniciar(void)
{
    static const BYTE f1[3] = { 0x80, 0xFA, 0x06 }, n1[3] = { 0x80, 0xFA, 0x0C };                 /* distancia */
    static const BYTE f2[2] = { 0x32, 0xDB }, n2[2] = { 0x33, 0xDB };                             /* xor ebx,ebx */
    static const BYTE f3[10] = { 0x8A, 0x0C, 0x32, 0xB0, 0x01, 0xD2, 0xE0, 0x46, 0x0A, 0xD8 };
    static const BYTE n3[10] = { 0x0F, 0xB6, 0x0C, 0x32, 0x0F, 0xAB, 0xCB, 0x46, 0x90, 0x90 };   /* movzx ecx · bts ebx,ecx */
    static const BYTE f4[2] = { 0x8A, 0xC3 }, n4[2] = { 0x8B, 0xC3 };                             /* mov eax,ebx */
    static const BYTE f5[3] = { 0x0F, 0xB6, 0xF0 }, n5[3] = { 0x0F, 0xB7, 0xF0 };                 /* movzx esi,ax */
    static const BYTE f6[7] = { 0x0F, 0xB6, 0x96, 0x24, 0x02, 0x00, 0x00 }, n6[7] = { 0x0F, 0xB7, 0x96, 0x24, 0x02, 0x00, 0x00 };
    static const BYTE f7[5] = { 0x0F, 0xB6, 0x44, 0x24, 0x34 }, n7[5] = { 0x0F, 0xB7, 0x44, 0x24, 0x34 };
    static const BYTE f8[2] = { 0x3C, 0x06 }, n8[2] = { 0x3C, 0x0C };                             /* el recorrido: 12 */
    static const BYTE f9[2] = { 0x3C, 0x06 }, n9a[1] = { 0x72 };
    gor12_pisar(0x54D894, f1, 3, n1, "la distancia");
    gor12_pisar(0x568551, f2, 2, n2, "la máscara: el cero");
    gor12_pisar(0x568566, f3, 10, n3, "la máscara: el bit");
    gor12_pisar(0x5685D0, f4, 2, n4, "la máscara: el retorno");
    gor12_pisar(0x569765, f5, 3, n5, "la máscara: al paquete");
    gor12_pisar(0x5679FA, f6, 7, n6, "la máscara: de +0x224");
    gor12_pisar(0x56CEF0, f7, 5, n7, "la máscara: al recorrido");
    gor12_pisar(0x56CFC5, f8, 2, n8, "el recorrido hasta 12");
    if (!memcmp(CF12V(0x56CA8E), f9, 2) && CF12V(0x56CA90)[0] == 0x75) {
        static const BYTE f10[1] = { 0x75 };
        gor12_pisar(0x56CA90, f10, 1, n9a, "la fila de la tabla: 6 o más");
    }
    BYTE *k = (BYTE *)VirtualAlloc(NULL, 96, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!k) return;
    {   /* 0x568678 (6 B): mov byte [esi+0x224],bl → mov word [esi+0x224],bx · jmp 0x56867E */
        static const BYTE f[6] = { 0x88, 0x9E, 0x24, 0x02, 0x00, 0x00 };
        int i = 0;
        k[i++] = 0x66; k[i++] = 0x89; k[i++] = 0x9E; *(DWORD *)(k + i) = 0x224; i += 4;
        k[i++] = 0xE9; *(int *)(k + i) = (int)((DWORD)CF12V(0x56867E) - (DWORD)(k + i + 4)); i += 4;
        BYTE p[6] = { 0xE9, 0, 0, 0, 0, 0x90 };
        *(int *)(p + 1) = (int)((DWORD)k - ((DWORD)CF12V(0x568678) + 5));
        gor12_pisar(0x568678, f, 6, p, "la máscara: a +0x224 (word)");
    }
    {   /* 0x56C916 (9 B): cmp al,6 · jne 0x56C91F · movzx ecx,bl · jmp 0x56C953  →  con 6 o más: el puesto escalado a
         *   0..5 (puesto × 6 / cantidad) en la fila de 6; con menos, el camino de 5/4/3 de siempre */
        static const BYTE f[9] = { 0x3C, 0x06, 0x75, 0x05, 0x0F, 0xB6, 0xCB, 0xEB, 0x34 };
        BYTE *c = k + 32;
        int i = 0, a_menos, a_fin;
        c[i++] = 0x3C; c[i++] = 0x06;                                   /* cmp al,6 */
        c[i++] = 0x72; a_menos = i++;                                   /* jb menos */
        c[i++] = 0x0F; c[i++] = 0xB6; c[i++] = 0xCB;                    /* movzx ecx,bl */
        c[i++] = 0x74; a_fin = i++;                                     /* je fin (6: como siempre) */
        c[i++] = 0x52; c[i++] = 0x50;                                   /* push edx · push eax */
        c[i++] = 0x6B; c[i++] = 0xC1; c[i++] = 0x06;                    /* imul eax,ecx,6 */
        c[i++] = 0x0F; c[i++] = 0xB6; c[i++] = 0x0C; c[i++] = 0x24;     /* movzx ecx,byte [esp] (la cantidad) */
        c[i++] = 0x33; c[i++] = 0xD2;                                   /* xor edx,edx */
        c[i++] = 0xF7; c[i++] = 0xF1;                                   /* div ecx */
        c[i++] = 0x8B; c[i++] = 0xC8;                                   /* mov ecx,eax */
        c[i++] = 0x58; c[i++] = 0x5A;                                   /* pop eax · pop edx */
        c[a_fin] = (BYTE)(i - (a_fin + 1));
        c[i++] = 0xE9; *(int *)(c + i) = (int)((DWORD)CF12V(0x56C953) - (DWORD)(c + i + 4)); i += 4;
        c[a_menos] = (BYTE)(i - (a_menos + 1));
        c[i++] = 0xE9; *(int *)(c + i) = (int)((DWORD)CF12V(0x56C91F) - (DWORD)(c + i + 4)); i += 4;
        BYTE p[9] = { 0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90 };
        *(int *)(p + 1) = (int)((DWORD)c - ((DWORD)CF12V(0x56C916) + 5));
        gor12_pisar(0x56C916, f, 9, p, "la tabla por puesto: escalado");
    }
    apuntar("  [cofres12] ★ el gorila con 12: distancia, máscara de víctimas de 16 bits y tablas por cantidad (%d de 11)",
            g_gor12_hechos);
}

static void cofres12_iniciar(void)
{
    char ini[MAX_PATH], s[256];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("cofres12", "activo", 1, ini)) {
        apuntar("  [cofres12] apagado ([cofres12] activo=0): 6 cajas siempre");
        return;
    }
    g_cf12_base = (BYTE *)GetModuleHandleA(NULL);
    g_cf12_cajas12 = GetPrivateProfileIntA("cofres12", "cajas12", 0, ini);
    gorila12_iniciar();
    /* la grilla: columnas × filas, centrada en la de fábrica (x 0, y −20); paso en x y en y (la de fábrica: 220 y 120) */
    int cols = GetPrivateProfileIntA("cofres12", "columnas", 4, ini);
    int dx = GetPrivateProfileIntA("cofres12", "paso_x", 200, ini);
    int dy = GetPrivateProfileIntA("cofres12", "paso_y", 110, ini);
    int cy = GetPrivateProfileIntA("cofres12", "centro_y", -20, ini);
    if (cols < 1 || cols > 12) cols = 4;
    int filas = (12 + cols - 1) / cols;
    for (int k = 0; k < 12; k++) {
        int c = k % cols, f = k / cols;
        g_cf12_pos[k][0] = (float)((c - (cols - 1) / 2.0) * dx);
        g_cf12_pos[k][1] = (float)(cy + ((filas - 1) / 2.0 - f) * dy);
    }
    static const BYTE e_pos[15] = { 0xD9, 0x44, 0xF4, 0x48, 0xD9, 0x9C, 0x24, 0xD8, 0x00, 0x00, 0x00, 0xD9, 0x44, 0xF4, 0x4C };
    static const BYTE e_fin[9] = { 0x83, 0xFE, 0x06, 0x0F, 0x82, 0x03, 0xFF, 0xFF, 0xFF };   /* cmp esi,6 · jb 0x57E0F7 */
    if (memcmp(CF12V(0x57E17F), e_pos, 15) || memcmp(CF12V(0x57E1EB), e_fin, 9)) {
        apuntar("  [cofres12] ⛔ la pantalla de premios (0x57E17F / 0x57E1EB) no es la esperada: 6 cajas siempre");
        return;
    }
    BYTE *k = (BYTE *)VirtualAlloc(NULL, 128, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!k) return;
    /* cueva 1 (0x57E17F, 15 B): pushad · push esi · call cf12_doce · add esp,4 · test eax,eax · popad (no toca flags)
     *   · jnz nuestra · [lo de fábrica] · jmp 0x57E18E · nuestra: fld [T+esi*8] · fstp [esp+0xD8] · fld [T+esi*8+4]
     *   · jmp 0x57E18E */
    int i = 0, a_nuestra;
    k[i++] = 0x60;
    k[i++] = 0x56;
    k[i++] = 0xE8; *(int *)(k + i) = (int)((DWORD)cf12_doce - (DWORD)(k + i + 4)); i += 4;
    k[i++] = 0x83; k[i++] = 0xC4; k[i++] = 0x04;
    k[i++] = 0x85; k[i++] = 0xC0;
    k[i++] = 0x61;
    k[i++] = 0x75; a_nuestra = i++;
    CopyMemory(k + i, e_pos, 15); i += 15;
    k[i++] = 0xE9; *(int *)(k + i) = (int)((DWORD)CF12V(0x57E18E) - (DWORD)(k + i + 4)); i += 4;
    k[a_nuestra] = (BYTE)(i - (a_nuestra + 1));
    k[i++] = 0xD9; k[i++] = 0x04; k[i++] = 0xF5; *(DWORD *)(k + i) = (DWORD)&g_cf12_pos[0][0]; i += 4;  /* fld [esi*8+T] */
    k[i++] = 0xD9; k[i++] = 0x9C; k[i++] = 0x24; *(DWORD *)(k + i) = 0xD8; i += 4;                    /* fstp [esp+0xD8] */
    k[i++] = 0xD9; k[i++] = 0x04; k[i++] = 0xF5; *(DWORD *)(k + i) = (DWORD)&g_cf12_pos[0][1]; i += 4;  /* fld [esi*8+T+4] */
    k[i++] = 0xE9; *(int *)(k + i) = (int)((DWORD)CF12V(0x57E18E) - (DWORD)(k + i + 4)); i += 4;
    /* cueva 2 (0x57E1EB, 9 B): cmp esi,[g_cf12_n] · jb 0x57E0F7 · jmp 0x57E1F4 */
    BYTE *k2 = k + 96;
    int j = 0;
    k2[j++] = 0x3B; k2[j++] = 0x35; *(DWORD *)(k2 + j) = (DWORD)&g_cf12_n; j += 4;
    k2[j++] = 0x0F; k2[j++] = 0x82; *(int *)(k2 + j) = (int)((DWORD)CF12V(0x57E0F7) - (DWORD)(k2 + j + 4)); j += 4;
    k2[j++] = 0xE9; *(int *)(k2 + j) = (int)((DWORD)CF12V(0x57E1F4) - (DWORD)(k2 + j + 4)); j += 4;
    BYTE s1[15], s2[9];
    s1[0] = 0xE9; *(int *)(s1 + 1) = (int)((DWORD)k - ((DWORD)CF12V(0x57E17F) + 5));
    for (int x = 5; x < 15; x++) s1[x] = 0x90;
    s2[0] = 0xE9; *(int *)(s2 + 1) = (int)((DWORD)k2 - ((DWORD)CF12V(0x57E1EB) + 5));
    for (int x = 5; x < 9; x++) s2[x] = 0x90;
    DWORD viejo;
    VirtualProtect(CF12V(0x57E17F), 0x80, PAGE_EXECUTE_READWRITE, &viejo);
    CopyMemory(CF12V(0x57E17F), s1, 15);
    CopyMemory(CF12V(0x57E1EB), s2, 9);
    VirtualProtect(CF12V(0x57E17F), 0x80, viejo, &viejo);
    FlushInstructionCache(GetCurrentProcess(), CF12V(0x57E17F), 0x80);
    {   /* el gorila con más de 6: la fila de 6 (0x56812B: cmp al,6 · jne +6 → jb +6) */
        static const BYTE e_gor[4] = { 0x3C, 0x06, 0x75, 0x06 };
        if (memcmp(CF12V(0x56812B), e_gor, 4) == 0) {
            VirtualProtect(CF12V(0x56812D), 1, PAGE_EXECUTE_READWRITE, &viejo);
            *CF12V(0x56812D) = 0x72;
            VirtualProtect(CF12V(0x56812D), 1, viejo, &viejo);
            FlushInstructionCache(GetCurrentProcess(), CF12V(0x56812D), 1);
            apuntar("  [cofres12] el gorila con más de 6 jugadores usa los datos de 6 (0x56812D)");
        } else
            apuntar("  [cofres12] ⚠ la fila del gorila (0x56812B) no es la esperada: con 12 queda sin datos");
    }
    wsprintfA(s, "%d,%d … %d,%d", (int)g_cf12_pos[0][0], (int)g_cf12_pos[0][1], (int)g_cf12_pos[11][0], (int)g_cf12_pos[11][1]);
    apuntar("  [cofres12] ★ la pantalla de premios del cooperativo: 12 cajas en la sala de 12 (%d columnas, de %s)", cols, s);
}
