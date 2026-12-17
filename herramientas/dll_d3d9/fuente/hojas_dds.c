/* hojas_dds.c — LAS HOJAS COMPRIMIDAS de la interfaz mezclan su transparencia (17-dic-2026)
 *
 * Al entrar a una sala el juego carga las hojas de TODOS los fondos (Pack de Slot, Slot para Game ID), se usen o no, en .tga: 4 bytes
 * por píxel. El cargador (0x641640) acepta .dds tal cual viene y en DXT5 es 1 byte por píxel: la cuarta parte.
 * Pero así el borde suave salía cortado, píxel puesto o nada. Es un error del juego: para saber si una hoja se MEZCLA compara el
 * formato contra 'DXT2'..'DXT5', que son cuatro letras, habiendo leído UNA (`mov al,[eax+28h]`): no coincide nunca.
 * ⇒ se lee entero y se saca el recorte que venía después. Las .tga siguen igual (su formato entra en un byte). Dos lugares:
 *     0x64E784  al ponerle el color a un recorte     0x64EACD  al agregar un recorte
 * ⛔ Una hoja .dds con transparencia necesita esta dll: sin ella sale con los bordes cortados.  [hojas_dds] activo=0 lo apaga. */

static void hojas_dds_iniciar(void)
{
    /* mov al,[eax+28] · … · movzx eax,al   →   mov eax,[eax+28] · … · (nada) */
    static const BYTE e1[32] = { 0x8A, 0x40, 0x28, 0x3C, 0x15, 0x74, 0x3A, 0x3C, 0x1A, 0x74, 0x36, 0x8B, 0x4C, 0x24, 0x18, 0x81,
                                 0xE1, 0x00, 0x00, 0x00, 0xFF, 0x81, 0xF9, 0x00, 0x00, 0x00, 0xFF, 0x75, 0x24, 0x0F, 0xB6, 0xC0 };
    static const BYTE e2[32] = { 0x8A, 0x40, 0x28, 0x3C, 0x19, 0x74, 0x2E, 0x3C, 0x15, 0x74, 0x2A, 0x3C, 0x1A, 0x74, 0x26, 0x81,
                                 0xE7, 0x00, 0x00, 0x00, 0xFF, 0x81, 0xFF, 0x00, 0x00, 0x00, 0xFF, 0x75, 0x18, 0x0F, 0xB6, 0xC0 };
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("hojas_dds", "activo", 1, ini)) {
        apuntar("  [hojas_dds] APAGADO ([hojas_dds] activo=0): las hojas comprimidas salen con el borde cortado");
        return;
    }
    BYTE n1[32], n2[32];
    CopyMemory(n1, e1, 32);
    CopyMemory(n2, e2, 32);
    n1[0] = n2[0] = 0x8B;
    for (int i = 29; i < 32; i++) n1[i] = n2[i] = 0x90;
    int ok = escribir_bytes(0x64E784, e1, n1, 32, "hojas_dds: el color de un recorte") != 0;
    ok += escribir_bytes(0x64EACD, e2, n2, 32, "hojas_dds: un recorte nuevo") != 0;
    apuntar("  [hojas_dds] %s las hojas comprimidas mezclan su transparencia (%d de 2)", ok == 2 ? "★" : "⛔", ok);
}
