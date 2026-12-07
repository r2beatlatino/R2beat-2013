/* ★ 06-dic · EL JUEGO AUTOMÁTICO DE LA TIENDA NO VA EN EL MODO GORILA (pedido de Hysteria: «el automático no debería
 *   funcionar, el de la tienda, no el que da»).
 *
 *   Hay dos automáticos y son caminos distintos del cliente:
 *     · el de la TIENDA = ítem 1000659 «Juego automático» (ItemEffect 1630 = 0x65E, packs x2/x10/x100). Se gasta con la
 *       acción 0xDC (`0x50CA4C`..`0x50CAB6`: si quedan usos en `[player+0x334]` y no hay ya un 0x19/0x0A, resta uno y
 *       prende el efecto 0x19).
 *     · el que DA EL MODO = el ítem de carrera 0x0A («오토», `COOP_NOMBRES_EFECTO[10]` en el server). Ése sale de la caja
 *       de ítems de la carrera y va por la acción 200 (usar ítem). ESTE NO SE TOCA.
 *
 *   Los usos del de la tienda se cargan al empezar la carrera, en `0x4F0CF6`:
 *       movzx eax, word [esi+0xC]      ; la palabra de modo (CalcGameFlags 0x56B680)
 *       test  al, 0x0A   / je  sin_usos   ; tiene que ser VELOCIDAD (0x02) o 0x08
 *       test  al, 0x20   / jne sin_usos
 *       test  eax, 0x100 / jne sin_usos   ; ← 0x004F0D09
 *       … tener activo el efecto 0x65E → usos = min(cantidad de 1000659, 5)
 *       sin_usos: usos = 0
 *   El cooperativo (gorila) es 0x413: tiene el bit 0x02, así que pasa y carga hasta 5 usos. ⇒ con el automático de la
 *   tienda activado en Mi Casa, en el gorila se juega solo (las rondas de prod con 0/80/100 justos).
 *
 *   ARREGLO: la máscara de la tercera compuerta pasa de 0x100 a 0x500 (0x100 | 0x400, el bit de COOPERATIVO). En el gorila
 *   salta a `sin_usos` y la tecla 0xDC no hace nada (no gasta cargas: el `dec` está detrás del `usos == 0`). El jefe
 *   (0x2017), velocidad (0x12/0x16/0x56) no tienen el 0x400 y quedan como estaban.
 *   [gorila_auto] activo=0 lo apaga.
 */

static void gorila_auto_iniciar(void)
{
    char ini[MAX_PATH];
    lstrcpyA(ini, g_carpeta);
    lstrcatA(ini, "d3d9_proxy.ini");
    if (!GetPrivateProfileIntA("gorila_auto", "activo", 1, ini)) {
        apuntar("  [gorila_auto] apagado ([gorila_auto] activo=0): el automático de la tienda funciona en el gorila");
        return;
    }
    static const BYTE esp[5] = { 0xA9, 0x00, 0x01, 0x00, 0x00 };   /* test eax, 0x100 */
    static const BYTE nue[5] = { 0xA9, 0x00, 0x05, 0x00, 0x00 };   /* test eax, 0x500 */
    if (escribir_bytes(0x004F0D09, esp, nue, 5, "gorila_auto"))
        apuntar("  [gorila_auto] el automático de la tienda (1000659) no carga usos en el gorila (0x4F0D09 0x100 -> 0x500)");
}
