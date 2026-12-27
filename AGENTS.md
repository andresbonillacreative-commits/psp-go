# Instrucciones para el agente Antigravity

Trabaja únicamente dentro de este repositorio salvo autorización explícita.

## Reglas obligatorias
1. Nunca formatees, borres ni sobrescribas contenido de la PSP.
2. Nunca escribas en `flash0:`, `flash1:`, NAND, IPL/cIPL ni áreas de arranque.
3. Nunca ejecutes instaladores de firmware, cIPL, New cIPL, DC10 o recovery automáticamente.
4. No descargues firmware ni CFW por tu cuenta. Usa solo las páginas oficiales enlazadas por el usuario y verifica versión/modelo.
5. Antes de cualquier copia hacia la PSP, presenta el plan, archivos afectados y pide aprobación explícita.
6. Para los scripts de diagnóstico, usa modo de solo lectura. Para respaldos, el destino siempre es el PC.
7. No inventes que el dispositivo está montado como E:. Detecta y pide confirmación de letra.
8. Mantén los scripts idempotentes, con logs y manejo de errores.
9. No cambies la configuración de seguridad de Windows de forma permanente.
10. Antes de modificar un script, explica qué hace y añade pruebas.

## Objetivo
PSP Go N1000, firmware 6.61 PRO-C, memoria interna `ef0:`, Windows 10/11, Antigravity. Prioridades: respaldo íntegro, diagnosticar por qué ISO no aparece, preparar entorno PSPDEV en WSL2 y desarrollar un launcher PlayStation moderno de bajo consumo.
