/* ventana_datos.h — GENERADO por _trabajo/duo/ventana/ventana_real.py (la ventana de crear sala con DÚO,
 * maqueta A3). No editar a mano. */
#define S12W_N 5                         /* las casillas de la dll: 0 sala de 6 · 1 de 12 · 2 «2 equipos» · 3 «4» · 4 DÚO */
static const char *const S12W_RUI_TILDE[S12W_N] = { "Image_check6", "Image_check12", "Image_check12_2", "Image_check12_4", "Image_check12_d" };
static const char *const S12W_RUI_ROTULO[S12W_N] = { "Image_mode6", "Image_mode12", "Image_mode12_2", "Image_mode12_4", "Image_mode12_d" };
static const char *const S12W_RUI_BASE[S12W_N] = { "Base_mode6", "Base_mode12", "Base_mode12_2", "Base_mode12_4", "Base_mode12_d" };
/* el corte de cada rótulo: [k][0 normal · 1 encendido · 2 apagado] */
static const int S12W_CORTE[S12W_N][3] = { { 2, 3, 4 }, { 5, 6, 7 }, { 8, 9, 10 }, { 11, 12, 13 }, { 14, 15, 16 } };
#define S12W_RUI_RESUMEN "Image_resumen"
/* el corte del resumen: [modo 0 velocidad · 1 ítem][tipo 0 equipo · 1 personal · 2 relevo · 3 colab · 4 jefe]
 *                       [0 sala de 6 · 1 de 12][equipos 0 «2» · 1 «4» · 2 DÚO]  (ya normalizado acá) */
static const unsigned char S12W_RESUMEN[2][5][2][3] = {
  { { { 21, 21, 22 }, { 23, 24, 25 } },
    { { 26, 26, 26 }, { 27, 27, 27 } },
    { { 28, 28, 29 }, { 30, 30, 31 } },
    { { 32, 32, 32 }, { 33, 33, 33 } },
    { { 34, 34, 34 }, { 35, 35, 35 } } },
  { { { 36, 36, 37 }, { 38, 39, 40 } },
    { { 41, 41, 41 }, { 42, 42, 42 } },
    { { 43, 43, 44 }, { 45, 45, 46 } },
    { { 32, 32, 32 }, { 33, 33, 33 } },
    { { 34, 34, 34 }, { 35, 35, 35 } } }
};
/* lo que dice cada corte del resumen (lo lee pruebas/probar_ventana_duo.py):
 *   corte 21: Sala de 6 · 2 equipos · Equipo · Velocidad
 *   corte 22: Sala de 6 · DÚO · Equipo · Velocidad
 *   corte 23: Sala de 12 · 2 equipos · Equipo · Velocidad
 *   corte 24: Sala de 12 · 4 equipos · Equipo · Velocidad
 *   corte 25: Sala de 12 · DÚO · Equipo · Velocidad
 *   corte 26: Sala de 6 · Personal · Velocidad
 *   corte 27: Sala de 12 · Personal · Velocidad
 *   corte 28: Sala de 6 · 2 equipos · Relevo · Velocidad
 *   corte 29: Sala de 6 · DÚO · Relevo · Velocidad
 *   corte 30: Sala de 12 · 4 equipos · Relevo · Velocidad
 *   corte 31: Sala de 12 · DÚO · Relevo · Velocidad
 *   corte 32: Sala de 6 · Colaboración
 *   corte 33: Sala de 12 · Colaboración
 *   corte 34: Sala de 6 · Batalla de Jefes
 *   corte 35: Sala de 12 · 4 equipos · Batalla de Jefes
 *   corte 36: Sala de 6 · 2 equipos · Equipo · Ítem
 *   corte 37: Sala de 6 · DÚO · Equipo · Ítem
 *   corte 38: Sala de 12 · 2 equipos · Equipo · Ítem
 *   corte 39: Sala de 12 · 4 equipos · Equipo · Ítem
 *   corte 40: Sala de 12 · DÚO · Equipo · Ítem
 *   corte 41: Sala de 6 · Personal · Ítem
 *   corte 42: Sala de 12 · Personal · Ítem
 *   corte 43: Sala de 6 · 2 equipos · Relevo · Ítem
 *   corte 44: Sala de 6 · DÚO · Relevo · Ítem
 *   corte 45: Sala de 12 · 4 equipos · Relevo · Ítem
 *   corte 46: Sala de 12 · DÚO · Relevo · Ítem
 */
