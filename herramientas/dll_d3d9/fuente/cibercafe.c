/* cibercafe.c — LA LUCKY STAR SIN LO DEL CIBERCAFÉ: ni el logo «NB» ni el huevo «R» (17-dic-2026)
 *
 * Para que la Lucky Star salga en la pista el server tiene que prender una bandera del jugador (FF0C cola[18] → padrón+0xC1). Esa
 * bandera era la del «cibercafé» (PC-bang) y el juego la mira también para dos cosas que acá no van:
 *   · el logo «NB»: en el asiento de la sala (0x5986A3, recorte 92 de 02.spr) y al lado del nombre en los resultados (4 lugares);
 *   · las notas-huevo 0xF1: de 2 a 4 por carrera, las pone la misma función que la estrella (0x565C20), después de ella.
 * La estrella se sortea y se pone ANTES que los huevos: sacarlos no le cambia ni el lugar ni la chance.
 * [cibercafe] logo=1 / huevo=1 los deja como de fábrica. */

static BYTE __attribute__((thiscall)) cib_no(void *padron, DWORD asiento) { (void)padron; (void)asiento; return 0; }

static void cibercafe_iniciar(void)
{
    static const DWORD RESULTADOS[4] = { 0x537573, 0x53785E, 0x53DC80, 0x53E0C7 };
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    int logos = 0, huevo = 0;
    if (!GetPrivateProfileIntA("cibercafe", "logo", 0, ini)) {
        /* cmp byte [esp+19],0 · je +14   →   jmp +14: no se dibuja nunca */
        static const BYTE e[7] = { 0x80, 0x7C, 0x24, 0x19, 0x00, 0x74, 0x14 }, n[7] = { 0x80, 0x7C, 0x24, 0x19, 0x00, 0xEB, 0x14 };
        logos += escribir_bytes(0x5986A3, e, n, 7, "cibercafe: el logo en el asiento") != 0;
        for (int i = 0; i < 4; i++) logos += bru_desviar(RESULTADOS[i], 0x4ECBD0, (void *)cib_no, "cibercafe: el logo en los resultados") != 0;
    }
    if (!GetPrivateProfileIntA("cibercafe", "huevo", 0, ini)) {
        /* 0x565DC7..0x565DDF arma y llama a 0x5659F0(cuántas = esi, 0xF1, …)   →   xor esi,esi · jmp 0x565DDF */
        static const BYTE e[24] = { 0x8B, 0x54, 0x24, 0x18, 0x52, 0x53, 0x8D, 0x44, 0x24, 0x24, 0x50, 0x68,
                                    0xF1, 0x00, 0x00, 0x00, 0x56, 0x8B, 0xCF, 0xE8, 0x11, 0xFC, 0xFF, 0xFF };
        BYTE n[24];
        for (int i = 0; i < 24; i++) n[i] = 0x90;
        n[0] = 0x31; n[1] = 0xF6; n[2] = 0xEB; n[3] = 0x14;
        huevo = escribir_bytes(0x565DC7, e, n, 24, "cibercafe: los huevos") != 0;
    }
    apuntar("  [cibercafe] %s sin el logo (%d de 5) y sin los huevos (%d de 1); la Lucky Star sigue", logos == 5 && huevo ? "★" : "·", logos, huevo);
}
