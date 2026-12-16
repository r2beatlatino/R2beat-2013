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
| `d3d9_slots.ini` | (opcional) fondos de asiento y tarjetas animadas NUEVOS, sin cambiar la dll: los de siempre ya van adentro. El formato: [`herramientas/dll_d3d9/LEEME.md`](../herramientas/dll_d3d9/LEEME.md) |
| `antitrampa_pantalla.bmp` | la imagen de la pantalla «Ñ2-AntiCheat» al abrir el juego. Va al lado de la dll (sin ella se dibuja una propia) |
| `n2hock_piedras/` | ★ 28-nov: 39 piedras para Ñ2Hock · Personalización · Piedras (PNG 256×256, las del ToolBit). La carpeta va **al lado de la dll**, tal cual: Ñ2Hock la lee sola |
| `rnr_ui_lt_mision_nueva.pak` | ★ 05-dic: las imágenes de la misión 20 «¡Reto de Navidad!»: la tarjeta (`rnr_mission/64.bmp`), la hecha (`64_done.bmp`), la del candado con el temporizador (`64_candado.bmp`) y la intro de Navidad del cooperativo. ⛔ NO va al repo (los paks del juego no se publican): llega por la LISTA del launcher (la de prueba) |
| `rnr_script_mision_nueva.pak` | ★ 05-dic: el texto de la misión 20 (`rnr_script/mission/64.txt`). ⛔ NO va al repo: llega por la LISTA del launcher. Sin los dos paks la misión sale en la lista pero la tarjeta va sin imagen |
| `rnr_char_mision_nueva.pak` | ★ 05-dic: Silver **vestido de Santa** sólo en la misión 20 (`rnr_char/SP/boy_silver_navidad/`: el modelo de Silver con barba, gorro y peluca, y sus texturas). La dll lo cambia por el de fábrica mientras el server diga que estás en la sala de la misión. ⛔ NO va al repo: llega por la LISTA del launcher; sin él, Silver sale normal |
| `rnr_ui_lt_bonus_time.pak` | ★ 05-dic: el cartel **«BONUS TIME»** del resultado (cuando hay x2): la `rnr_game/image/04.tga` de fábrica con el «Bono Duplicar» cambiado por «BONUS TIME» (letras de burbuja del propio cliente, con brillo y estrellas). Y la `rnr_ui/multi/04_3_kr.tga` con los GIF de anonimo03: «EXP x2» (sólo el x2 de EXP, bono 126) y «RCOIN» (sólo el x2 de RCoin, bono 51); «BONUS TIME» queda para los dos x2 juntos. Y la `rnr_ui/gacha/gacha_bonus.tga` con «Bono Soplón» y «Bono Sapo» (bonos 101 y 103, al azar con horario: `servidor/bonos_azar.py`) y «Bono Navidad» (bonos 99 y 100: el x2.5 del 24 al 25 de diciembre, `HORARIO_ESPECIALES`). Y en la `04_3_kr.tga`, el recorte «Bono Pista» cambiado por «Bono Año Nuevo» (bonos 119 y 120: EXP y RCoin al azar para todos del 31-dic 16:00 al 1-ene 24:00, `servidor/bonos_fecha.py`). Los GIF tampoco van al repo (`--gif-exp`, `--gif-rcoin`). Lo demás de las imágenes, igual. ★ Está en el repo (anonimo03: «súbelo al repo»; la única excepción de pak) y a los jugadores les llega por la LISTA del launcher; sin él se ve «Bono Duplicar». Lo arma [`herramientas/bonus_time/armar_paks.py`](../herramientas/bonus_time/armar_paks.py) |
| `rnr_licencias_nuevas.pak` | ★ 06-dic: los íconos animados de **Luna Roja** y **Sol Nova** (`rnr_game/image/licencias_nuevas.tga`, hoja 512×256 con los cuadros de los GIF). Los dibuja la dll (`licencias.c`) en el lugar del ícono de Luna o Sol de los que ganaron la licencia. ⛔ NO va al repo: llega por la LISTA del launcher; sin él no se ve el ícono nuevo. Lo arma [`herramientas/licencias/armar_pak.py`](../herramientas/licencias/armar_pak.py) |
| `rnr_script_licencias.pak` | ★ 06-dic: los guiones de las misiones Luna Roja (`rnr_script/mission/3845.txt`) y Sol Nova (`3846.txt`): rival, canción, mapa oscuro, 95 % y, en Sol Nova, ganar. ⛔ NO va al repo: llega por la LISTA del launcher. ⛔ Nunca subir el armado con `--facil` |
| `rnr_ui_lt_licencias.pak` | ★ 06-dic: las tarjetas de las dos misiones (`rnr_mission/3845.bmp`, `3846.bmp` y sus `_done`) y el retrato de Sue (`rnr_mission/img_sue.tga`). ⛔ NO va al repo: llega por la LISTA del launcher; sin él las tarjetas salen sin imagen. Los dos los arma [`herramientas/licencias/armar_misiones.py`](../herramientas/licencias/armar_misiones.py) |

⚠ Algunas partes de la dll dibujan cosas que sólo existen en un cliente con contenido agregado (caras,
monturas, auras). En un cliente de fábrica esas partes no encuentran nada y no hacen nada; lo demás anda.
