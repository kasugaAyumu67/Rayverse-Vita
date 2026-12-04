# Rayverse Vita: plan de port

Port de Rayman 1 para PC (v1.21) a PS Vita, con ultrawide sin estirar, compilado solo con GitHub Actions.

## Base

`engine/` es el motor de **Rayverse-Android-Port** (ya tiene el ultrawide funcional). Ese port parte de RayVerse (SDL2 + OpenGL) y añade:

- `g_screen_w` en lugar de `SCREEN_WIDTH` fijo: 320 por defecto, tope `SCREEN_WIDTH_MAX` = 640.
- Ancho calculado a partir de la proporción de la pantalla: `ancho / alto × 240`.
- `copy_picture_to_frame()` para pantallas completas (título, logo, opciones) con laterales en negro.
- `UI_X0`: la interfaz (textos, vidas, cajas) se dibuja en una caja de 320 columnas centrada.
- Corrección en `fplot_Normal`: descarta puntos fuera de pantalla (antes SIGSEGV con el ancho nuevo).

Pendiente que hereda del port Android (según su README): fondos de menús y mapa del mundo siguen en 320 px; el HUD está anclado a la izquierda; el fondo de los niveles no se repite en horizontal (`Display_Back_Screen`, `Copy_Plan0_To_Buf` en `screen.c`).

## Pantalla de Vita

- Resolución: 960×544 (proporción ≈ 1.765).
- Ancho del juego: `g_screen_w ≈ 1.765 × 240 ≈ 424` columnas (tope 640), calculado en `linux_main.c`.
- Se escala el búfer 423×200 a 960×544 manteniendo la proporción del búfer (letterbox si hace falta).

## Piezas a portar (desde la base Android)

| Área | Android (base) | Vita (objetivo) | Estado |
|---|---|---|---|
| Ventana/contexto | SDL2 + GLES 3 | SDL2 (backend Vita) + vitaGL | pendiente de verificar |
| Shaders | `#version 300 es` | vitaGL: revisar versión GLSL soportada | pendiente |
| Entrada | overlay táctil Java + `nativeKey()` | `SDL_GameController` / `sceCtrl`: stick o d-pad → flechas; Cross = salto (CTRL); Square = puño (ALT); Circle = mueca (X) | pendiente |
| Menús | gestos táctiles | navegación con d-pad, confirmar con Cross, volver con Circle | pendiente |
| Audio | SDL2, S16 44100 estéreo | igual | pendiente |
| Música CD | OGG en `Music/` | igual, ruta en `ux0:data/rayverse/` | pendiente |
| Datos del juego | carpeta de app en Android | `ux0:data/rayverse/` desde secreto de URL (como Wario) | pendiente |
| Registro | `rayverse_log.txt` | mismo log en `ux0:data/rayverse/` | pendiente |

## Estado (2026-12-04)

- Fase 0 (toolchain): en verde. El stub genera un VPK.
- Fase 1 (compilar el motor): en verde. `engine/src/rayverse.c` compila y enlaza para ARMv7 con SDL2 (2.32, backend Vita) + vitaGL, y genera `rayverse_vita.vpk` (workflow `engine.yml`).
  - Cambios: `vita_opengl.c` (vitaGL, pipeline fijo sin shaders, textura BGRA), `#elif __vita__` en cabeceras, entrada de mando (`vita_process_pad_event`), ventana sin atributos de GL de escritorio.
  - Sin probar en hardware todavía.
- Pendiente de fase 2: datos en `ux0:data/RAYVRS002/` (ya hay `chdir` a esa ruta); audio y controles sin probar; sin secreto de URL para datos.

## Fases

1. **Fase 0, toolchain:** workflow de GitHub Actions con contenedor VitaSDK que compile un VPK mínimo (`vita-stub/`). Validar que el VPK se genera.
2. **Fase 1, compilar el motor:** compilar `engine/src` para ARMv7 con SDL2 + vitaGL. Quitar lo específico de Android (`android_*`, JNI, Java). Resolver GLSL y tipos.
3. **Fase 2, ejecutar:** arrancar hasta el título con datos (secreto de URL). Entrada con mando y audio.
4. **Fase 3, widescreen en Vita:** fijar `g_screen_w` para 960×544 y revisar menús, mapa, HUD y niveles con scroll.
5. **Fase 4, empaquetado:** VPK final con icono, título y versión; prueba en la Vita.

## Riesgos

- vitaGL no implementa todo GLES 3 ni todos los shaders; el renderer puede necesitar un camino de API fija.
- SDL2 para Vita tiene detalles de backend (input, audio) que hay que verificar contra la versión que use la imagen de VitaSDK.
- Sin Linux local: cada prueba es una ejecución de Actions. Los logs y el VPK se revisan desde ahí.
