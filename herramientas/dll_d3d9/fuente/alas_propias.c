/* alas_propias.c — EL MUÑEQUITO DEL ARMARIO NO SE PONE ALAS QUE NO TENÉS (17-dic-2026)
 *
 * 0x4B1740 recorre wing.txt y, por cada ala, pregunta «¿tengo puesto algo con este ItemEffect?» (0x489160). Hay ítems que comparten el
 * número con unas alas sin tener nada que ver: con los «Anteojos de Gato de la Amistad» (2281) flotaban los «Tres Duendes del Rayo», con el
 * «Crayón de Círculo Rosa» (3399) unas alas doradas, y lo mismo con un anillo y 4 personajes. En la sala no pasa: ahí mandan las alas del server.
 * ⇒ además del efecto, el ítem de ESAS alas tiene que estar en la lista de lo puesto (items+0x118, el nodo con el código en +8).
 * [alas_propias] activo=0 lo apaga. */

typedef BYTE (__attribute__((thiscall)) *F_AP_TIENE)(void *items, DWORD efecto);                                 /* 0x489160 */

__attribute__((used)) static BYTE __fastcall ap_tiene(BYTE *items, DWORD codigo, DWORD efecto) __asm__("ap_tiene_ala");
__attribute__((used)) static BYTE __fastcall ap_tiene(BYTE *items, DWORD codigo, DWORD efecto)
{
    if (!((F_AP_TIENE)AUV(0x489160))(items, efecto)) return 0;
    BYTE *fin = *(BYTE **)(items + 0x118);
    int tope = 4096;
    for (BYTE *n = *(BYTE **)fin; n != fin && tope--; n = *(BYTE **)n)
        if (*(DWORD *)(n + 8) == codigo) return 1;
    return 0;
}

/* en 0x4B1798: ecx = los ítems, edi = la fila de wing.txt (ItemCode en +0xC), en la pila el efecto */
__attribute__((naked, used)) static void ap_puente(void)
{
    __asm__("movl 12(%edi), %edx\n\tjmp ap_tiene_ala");
}

static void alas_propias_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!g_au_base) g_au_base = (BYTE *)GetModuleHandleA(NULL);
    if (!GetPrivateProfileIntA("alas_propias", "activo", 1, ini)) { apuntar("  [alas_propias] APAGADO ([alas_propias] activo=0)"); return; }
    int ok = bru_desviar(0x4B1798, 0x489160, (void *)ap_puente, "alas_propias: ¿tengo ESTAS alas?");
    apuntar("  [alas_propias] %s el muñequito sólo lleva las alas que tenés puestas", ok ? "★" : "⛔");
}
