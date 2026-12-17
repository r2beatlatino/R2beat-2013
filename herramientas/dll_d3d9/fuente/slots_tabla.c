/* slots_tabla.c — LA TABLA de los fondos animados: `d3d9_slots.ini`, una línea por ítem (16-dic-2026)
 *
 *   [asientos]   código = cuadros, milésimas de la vuelta, px que asoma [, x, y]  (los «Pack de Slot»; x, y = cuánto se
 *                corre, con ESE fondo puesto, la licencia con su nivel: -3, 15 = 3 a la izquierda y 15 para abajo)
 *   [tarjetas]   código = cuadros, milésimas, bruma|flama, blanco|normal         (los «Slot para Game ID»)
 *
 * ★ La misma tabla va ADENTRO de la dll (`#embed`, el `d3d9_slots.ini` de esta carpeta) ⇒ un cliente sin el archivo anda igual.
 *   Después se lee el que está al lado de la dll: cada línea agrega o reemplaza.
 * ★ Una línea mala se salta y se anota en el log: nunca deja a los demás sin animar. Los números se acotan acá, y el
 *   que dibuja comprueba además cuántos recortes tiene la hoja de verdad: un número de más no puede leer afuera.
 * Se INCLUYE desde tarjeta_bruma.c. */

enum { SLOT_ASIENTO = 1, SLOT_TARJETA = 2 };
enum { SLOT_BRUMA = 1, SLOT_FLAMA = 2 };
typedef struct { DWORD item; int clase, cuadros, ms, asoma, forma, blanco, lic_x, lic_y; } SLOT_LINEA;

#define SLOTS_TOPE 1024
static SLOT_LINEA g_slots[SLOTS_TOPE];
static int g_slots_n = 0;

static const char SLOTS_DE_FABRICA[] = {
#embed "d3d9_slots.ini"
    , 0
};

static const SLOT_LINEA *slots_buscar(int clase, DWORD item)
{
    for (int i = 0; i < g_slots_n; i++)
        if (g_slots[i].item == item && g_slots[i].clase == clase) return g_slots[i].cuadros ? &g_slots[i] : NULL;
    return NULL;
}

/* el número que sigue en [*p, fin); -1 si no hay (espacios y UNA coma o un igual antes; tope 9 cifras) */
static int slots_numero(const char **p, const char *fin)
{
    const char *q = *p;
    while (q < fin && (*q == ' ' || *q == '\t')) q++;
    if (q < fin && (*q == ',' || *q == '=')) q++;
    while (q < fin && (*q == ' ' || *q == '\t')) q++;
    int n = 0, cifras = 0;
    while (q < fin && *q >= '0' && *q <= '9' && cifras < 9) { n = n * 10 + (*q++ - '0'); cifras++; }
    *p = q;
    return cifras ? n : -1;
}

/* como slots_numero, con signo y optativo: 1 si hay un número (en *n), 0 si ya no queda nada, -1 si hay otra cosa */
static int slots_corrida(const char **p, const char *fin, int *n)
{
    const char *q = *p;
    while (q < fin && (*q == ' ' || *q == '\t')) q++;
    if (q >= fin) return 0;
    if (*q != ',') return -1;
    for (q++; q < fin && (*q == ' ' || *q == '\t'); q++) { }
    int menos = q < fin && *q == '-';
    if (menos) q++;
    if (q >= fin || *q < '0' || *q > '9') return -1;
    *n = slots_numero(&q, fin);
    if (menos) *n = -*n;
    *p = q;
    return 1;
}

static int slots_dice(const char *p, const char *fin, const char *palabra)
{
    int n = lstrlenA(palabra);
    for (; p + n <= fin; p++)
        if (!memcmp(p, palabra, n)) return 1;
    return 0;
}

static void slots_leer(const char *txt, int largo, const char *de_donde)
{
    int clase = 0, buenas[3] = { 0, 0, 0 }, malas = 0, renglon = 0;
    const char *p = txt, *fin = txt + largo;
    while (p < fin) {
        const char *q = p, *corte;
        while (q < fin && *q != '\n') q++;
        const char *sigue = q < fin ? q + 1 : q;
        renglon++;
        for (corte = p; corte < q && *corte != ';' && *corte != '#' && *corte != '\r'; corte++) { }     /* sin el comentario */
        q = corte;
        while (p < q && (*p == ' ' || *p == '\t' || (BYTE)*p == 0xEF || (BYTE)*p == 0xBB || (BYTE)*p == 0xBF)) p++;  /* y el BOM */
        while (q > p && (q[-1] == ' ' || q[-1] == '\t')) q--;
        if (p < q && *p == '[') {
            clase = slots_dice(p, q, "[asientos]") ? SLOT_ASIENTO : slots_dice(p, q, "[tarjetas]") ? SLOT_TARJETA : 0;
        } else if (p < q && clase) {
            SLOT_LINEA l;
            memset(&l, 0, sizeof l);
            l.clase = clase;
            l.item = (DWORD)slots_numero(&p, q);
            l.cuadros = slots_numero(&p, q);
            l.ms = slots_numero(&p, q);
            int ok = (int)l.item > 0 && (l.cuadros == 0 || (l.cuadros > 0 && l.cuadros <= 2000 && l.ms >= 100 && l.ms <= 600000));
            if (clase == SLOT_ASIENTO) {
                l.asoma = slots_numero(&p, q);
                ok = ok && (l.cuadros == 0 || (l.asoma >= 0 && l.asoma <= 40));
                int hay = ok && l.cuadros ? slots_corrida(&p, q, &l.lic_x) : 0;                /* los dos o ninguno */
                if (hay) ok = hay == 1 && slots_corrida(&p, q, &l.lic_y) == 1 && l.lic_x >= -60 && l.lic_x <= 60 &&
                              l.lic_y >= -60 && l.lic_y <= 60;
            } else {
                l.forma = slots_dice(p, q, "bruma") ? SLOT_BRUMA : slots_dice(p, q, "flama") ? SLOT_FLAMA : 0;
                l.blanco = slots_dice(p, q, "blanco");
                ok = ok && (l.cuadros == 0 || l.forma);
            }
            int i = 0;
            while (ok && i < g_slots_n && !(g_slots[i].item == l.item && g_slots[i].clase == clase)) i++;
            if (ok && i < SLOTS_TOPE) {
                g_slots[i] = l;
                if (i == g_slots_n) g_slots_n++;
                buenas[clase]++;
            } else {
                malas++;
                apuntar("  [slots] ⚠ %s, renglón %d: no lo entiendo, lo salto", de_donde, renglon);
            }
        }
        p = sigue;
    }
    apuntar("  [slots] %s: %d asiento(s) y %d tarjeta(s)%s", de_donde, buenas[SLOT_ASIENTO], buenas[SLOT_TARJETA],
            malas ? " · ⚠ con renglones malos" : "");
}

static void slots_cargar(void)
{
    static char txt[65536];
    char ruta[MAX_PATH];
    slots_leer(SLOTS_DE_FABRICA, (int)sizeof(SLOTS_DE_FABRICA) - 1, "la tabla de fábrica");
    lstrcpyA(ruta, g_carpeta);
    lstrcatA(ruta, "d3d9_slots.ini");
    HANDLE f = CreateFileA(ruta, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) {
        apuntar("  [slots] sin d3d9_slots.ini al lado: queda la de fábrica");
        return;
    }
    DWORD n = 0, tam = GetFileSize(f, NULL);
    if (tam > sizeof txt) apuntar("  [slots] ⛔ d3d9_slots.ini pesa %lu B (tope %lu): queda la de fábrica", tam, (DWORD)sizeof txt);
    else if (ReadFile(f, txt, tam, &n, NULL)) slots_leer(txt, (int)n, "d3d9_slots.ini");
    CloseHandle(f);
}
