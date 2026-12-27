# Launcher PSP Go (MVP)

Prototipo inicial en C para PSPDEV/PSPSDK:
- Resolución lógica de pantalla PSP.
- Menú estático azul/negro.
- Navegación D-pad.
- X muestra una selección de prueba.
- HOME sale de la aplicación.

Compilación desde WSL/Ubuntu, dentro de esta carpeta:

```bash
make
```

El resultado esperado es `EBOOT.PBP`. Primero probar en PPSSPP y luego en hardware, copiándolo manualmente a una carpeta de prueba bajo `PSP/GAME/`. No instala CFW ni modifica flash.

Este prototipo usa la consola de depuración de PSP para validar el flujo de compilación y controles; no es todavía el launcher gráfico final. La siguiente iteración reemplazará el texto por una interfaz GU optimizada y añadirá lectura segura del contenido.
