# `exe/` — nuestra `d3d9.dll`

El binario del repo, y es **nuestro** (además, las imágenes de `n2hock_piedras/`): el fuente está en
[`herramientas/dll_d3d9/fuente/`](../herramientas/dll_d3d9/fuente/) y se compila con
[`herramientas/dll_d3d9/compilar.py`](../herramientas/dll_d3d9/compilar.py) (da exactamente este archivo).

Se pone **al lado de `R2Beat.exe`**. Windows la carga antes que el D3D9 del sistema, y se mete en el
medio sin tocar un byte del juego: más cuadros por segundo y un bucle que duerme menos (el juego se
siente más fluido), MSAA, alt+enter, y los arreglos de pantalla del server (carteles de la sala de 12,
picker, estilos de texto…). Para sacarla, se borra.

| archivo | qué es |
|---|---|
| `d3d9.dll` | la dll compilada |
| `d3d9_proxy.ini` | su configuración (video, motor, métricas). Va al lado de la dll |
| `d3d9_caras.ini` | las caras por sexo (sólo sirve si tu cliente tiene esas carpetas de caras) |
| `antitrampa_pantalla.bmp` | la imagen de la pantalla «Ñ2-AntiCheat» al abrir el juego. Va al lado de la dll (sin ella se dibuja una propia) |
| `n2hock_piedras/` | ★ 28-nov: 39 piedras para Ñ2Hock · Personalización · Piedras (PNG 256×256, las del ToolBit). La carpeta va **al lado de la dll**, tal cual: Ñ2Hock la lee sola |
| `rnr_ui_lt_mision_nueva.pak` | ★ 05-dic: las imágenes de la misión 20 «¡Reto de Navidad!»: la tarjeta (`rnr_mission/64.bmp`), la hecha (`64_done.bmp`), la del candado con el temporizador (`64_candado.bmp`) y la intro de Navidad del cooperativo. ⛔ NO va al repo (los paks del juego no se publican): llega por la LISTA del launcher (la de prueba) |
| `rnr_script_mision_nueva.pak` | ★ 05-dic: el texto de la misión 20 (`rnr_script/mission/64.txt`). ⛔ NO va al repo: llega por la LISTA del launcher. Sin los dos paks la misión sale en la lista pero la tarjeta va sin imagen |
| `rnr_char_mision_nueva.pak` | ★ 05-dic: Silver **vestido de Santa** sólo en la misión 20 (`rnr_char/SP/boy_silver_navidad/`: el modelo de Silver con barba, gorro y peluca, y sus texturas). La dll lo cambia por el de fábrica mientras el server diga que estás en la sala de la misión. ⛔ NO va al repo: llega por la LISTA del launcher; sin él, Silver sale normal |
| `rnr_ui_lt_bonus_time.pak` | ★ 05-dic: el cartel **«BONUS TIME»** del resultado (cuando hay x2), armado con las letras de burbuja del propio cliente: una copia de la hoja de mayo (`rnr_ui/multi/bonus_2013_01_bt`) con el cartel agregado. ⛔ NO va al repo: llega por la LISTA del launcher. Lo arma [`herramientas/bonus_time/armar_paks.py`](../herramientas/bonus_time/armar_paks.py) |
| `rnr_script_bonus_time.pak` | ★ 05-dic: el `bonus.xml` de fábrica con los bonos 7 y 8 apuntando a ese cartel. Va **junto** con el de arriba (uno sin el otro: sin el script se ve «Bono Duplicar»; sin la imagen, el cartel falta). ⛔ NO va al repo: llega por la LISTA del launcher |

⚠ Algunas partes de la dll dibujan cosas que sólo existen en un cliente con contenido agregado (caras,
monturas, auras). En un cliente de fábrica esas partes no encuentran nada y no hacen nada; lo demás anda.
