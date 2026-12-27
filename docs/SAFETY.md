# Seguridad y límites de la primera entrega

## Permitido ahora
- Enumerar unidades y detectar estructura PSP.
- Copiar PSP -> PC a una carpeta de respaldo nueva.
- Calcular SHA-256 de ISO/CSO.
- Generar informes locales.

## Prohibido en esta fase
- Formatear memoria interna.
- Eliminar, renombrar o mover archivos del dispositivo.
- Escribir en `flash0:`, `flash1:`, NAND o áreas de arranque.
- Ejecutar instaladores CFW, cIPL/New cIPL, DC10 o herramientas de recuperación.
- Cambiar permanentemente la política de ejecución de PowerShell.
- Actualizar firmware oficial: la consola ya indica 6.61 y no es necesario reinstalarlo para el diagnóstico.

## Antes de migrar
1. Confirmar si PRO-C es PRO-C2 y obtener la pantalla de información del sistema.
2. Completar copia total y verificar SHA-256 de archivos importantes.
3. Confirmar la versión/modelo exactos de PSP Go y el estado de batería.
4. Leer instrucciones actuales del repositorio ARK-5 y FasterARK.
5. Definir método específico para PSP Go, almacenamiento interno `ef0:` y ruta de arranque.
6. Preparar una ruta de recuperación realista. No asumir que Pandora funciona en PSP Go.
7. Realizar cambios permanentes solo tras explicar riesgos y obtener autorización del usuario.

## Nota sobre la unidad USB
La PSP Go puede presentar su almacenamiento interno al PC al activar Conexión USB. La ruta `ef0:` es el nombre del dispositivo dentro del entorno PSP; Windows normalmente la verá como una letra de unidad, no como `ef0:`.
