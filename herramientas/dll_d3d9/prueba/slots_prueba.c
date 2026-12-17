/* slots_prueba.c — la tabla de los fondos animados, sin el juego (16-dic-2026). La corre `probar_slots.py`.
 *   Uso: slots_prueba.exe CARPETA\     → lee la tabla de fábrica y CARPETA\d3d9_slots.ini, y escribe lo que quedó:
 *        clase item cuadros ms asoma forma blanco lic_x lic_y   (clase 1 asiento, 2 tarjeta · forma 1 bruma, 2 flama) */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>

static char g_carpeta[MAX_PATH];
static void apuntar(const char *f, ...) { va_list a; va_start(a, f); vfprintf(stderr, f, a); va_end(a); fputc('\n', stderr); }
#include "../fuente/slots_tabla.c"

int main(int c, char **v)
{
    lstrcpynA(g_carpeta, c > 1 ? v[1] : ".\\", MAX_PATH);
    slots_cargar();
    for (int i = 0; i < g_slots_n; i++) {
        const SLOT_LINEA *l = &g_slots[i];
        if (slots_buscar(l->clase, l->item))
            printf("%d %lu %d %d %d %d %d %d %d\n", l->clase, l->item, l->cuadros, l->ms, l->asoma, l->forma, l->blanco, l->lic_x, l->lic_y);
    }
    return 0;
}
