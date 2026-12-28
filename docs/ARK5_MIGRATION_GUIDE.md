# Guía Técnica de Migración: 6.61 PRO-C → ARK-5 (Sony PSP Go N1000)

> [!CAUTION]
> **Documento de preparación únicamente (no ejecuta instalaciones).**
> No descargues paquetes desde sitios de terceros, no escribas en `flash0:`, `flash1:`, NAND ni IPL sin autorización explícita, y nunca inicies una migración sin respaldo completo verificado por SHA-256.

---

## 1. Fuentes oficiales y versión estable vigente

Usa **exclusivamente** los repositorios oficiales de la organización **PSP-Arkfive**:
* **ARK-5 (proyecto principal / código y releases):** https://github.com/PSP-Arkfive/ARK-5 y https://github.com/PSP-Arkfive/ARK-5/releases
* **FasterARK (cargador e instalador oficial para PSP y Vita):** https://github.com/PSP-Arkfive/FasterARK y https://github.com/PSP-Arkfive/FasterARK/releases

Antes de descargar manualmente en el PC, comprueba en la página oficial de **Releases de FasterARK** la última versión etiquetada como **Latest / Stable** (paquete recomendado: `FasterARK_psp_full.zip`, o `FasterARK_psp_lite.zip` si solo deseas el cargador básico sin utilidades extra).

---

## 2. Compatibilidad específica con Sony PSP Go N1000 y firmware 6.61

* **Modelo:** Compatible con **Sony PSP Go N1000** (memoria interna `ef0:` de 16 GB y 64 MB de RAM).
* **Firmware base:** Compatible con **OFW 6.60 y 6.61**. Tu consola ya está en **6.61**, por lo que **no necesitas reinstalar ni actualizar el firmware oficial** (ni ejecutar `661PROUPDATE` de nuevo).
* **Ventajas específicas para PSP Go (`ef0:`):**
  * Soporte nativo de `ef0:` e integración de parcheo automático para plugins antiguos que asumían `ms0:`.
  * Mejor gestión de memoria extendida (64 MB RAM), soporte para hibernación/pausa de PSP Go y relojes CPU estables.
  * Integración directa de ajustes CFW dentro del XMB (sin depender de archivos sueltos en `seplugins/`).

---

## 3. Diferencias clave: PRO-C vs. PRO-C2 vs. ARK-5

| Característica | 6.61 PRO-C / PRO-C2 (2015) | ARK-5 (PSP-Arkfive) |
| :--- | :--- | :--- |
| **Mantenimiento** | Descontinuado (~2015); PRO-C2 corrigió errores de PS1/PSN respecto a PRO-C original | Activo, compilado con PSPSDK moderno |
| **Driver ISO/CSO** | Inferno v1 antiguo (sensible a nombres/mayúsculas `.ISO`, menor compatibilidad moderna) | Inferno actualizado, mayor compatibilidad y soporte ISO/CSO/ZSO/JSO |
| **Soporte PSP Go `ef0:`** | Básico; muchos plugins fallan si apuntan a `ms0:` | Nativo con redirección/parcheo para `ef0:` y gestión de 64 MB RAM |
| **Activación** | Temporal con `661FastRecovery` (si se apaga, desaparecen las ISO hasta relanzarlo) | Temporal con **FasterARK**; permanente opcional mediante **CustomIPL (cIPL)** |
| **Recuperación** | Recovery Menu clásico vía `seplugins/` | Ajustes CFW integrados en XMB + soporte **DC10** (`Despertar del Cementerio`) |

---

## 4. Archivos necesarios (descarga manual por el usuario desde GitHub oficial)

1. Desde `https://github.com/PSP-Arkfive/FasterARK/releases`, descarga manualmente el paquete oficial vigente **`FasterARK_psp_full.zip`** (recomendado porque incluye el cargador y las utilidades oficiales) o **`FasterARK_psp_lite.zip`**.
2. Verifica que tu respaldo íntegro en `C:\Users\apalm\PSP_GO_BACKUP` haya pasado `04-verify-backup.ps1` con `Match = true`.
3. En tu PSP Go (`ef0:`):
   * Ya confirmamos que `ef0:/seplugins/` no tiene `vsh.txt`, `game.txt` ni `pops.txt` activos (sin conflictos previos de plugins).
   * Como tu PRO-C actual es **temporal** (`661FastRecovery`), basta un **apagado completo** de la consola (manteniendo el interruptor de encendido ~5 segundos) para volver a **OFW 6.61 limpio** antes de probar FasterARK.

---

## 5. Método de instalación TEMPORAL y REVERSIBLE (Recomendado como primer paso)

> [!TIP]
> Este método **no modifica la IPL ni el arranque permanente**. Si apagas por completo la PSP Go, vuelve inmediatamente a 6.61 oficial sin riesgo de brick.

1. **Requisitos previos obligatorios:**
   * Respaldo completo verificado (`04-verify-backup.ps1` → 100% SHA-256).
   * `05-ark5-preflight.ps1` ejecutado y revisado.
   * Batería de la PSP Go **≥ 75%** y cargador conectado.
2. **Apagado completo de PRO-C:** apaga completamente la PSP Go y enciéndela de nuevo para verificar en *Ajustes > Información del sistema* que muestra `6.61` limpio (sin PRO-C activo).
3. **Copia a `ef0:` (solo tras aprobación explícita):**
   * Copiar la carpeta del cargador **FasterARK** extraída del ZIP oficial en `ef0:/PSP/GAME/` (respetando la estructura exacta indicada en el README del release oficial vigente).
   * **No tocar ni borrar** `ef0:/ISO/`, `ef0:/PSP/SAVEDATA/` ni tus emuladores/juegos PS1.
4. **Prueba en modo temporal:**
   * Desconecta USB de forma segura.
   * En la PSP Go, ve a **Juego > Almacenamiento del sistema** y ejecuta **FasterARK**.
   * Verifica que aparezcan tus juegos en `ef0:/ISO/`, comprueba la fluidez del XMB y prueba un juego PSP y una partida guardada.

---

## 6. Riesgos de la modificación permanente del arranque (`CustomIPL` / `cIPL`)

> [!WARNING]
> **NO ejecutes `CustomIPL` (cIPL) automáticamente ni en la primera prueba.**

* Instalar `cIPL` escribe directamente en el área de arranque (IPL/NAND) de la consola.
* **Riesgos reales en PSP Go N1000:**
  * Un corte de energía, batería baja o paquete incompatible durante la escritura en NAND/IPL puede producir un **brick** (consola sin arranque).
  * A diferencia de las PSP-1000/2000 antiguas, **la PSP Go N1000 NO admite batería Pandora tradicional** (su batería es interna y la placa TA-091 no soporta Pandora estándar).
* **Regla del proyecto:** solo considerar `CustomIPL` **después** de:
  1. Validar que ARK-5 en modo temporal funciona estable en tu PSP Go.
  2. Verificar la compatibilidad exacta del instalador `CustomIPL` en la documentación oficial vigente de `PSP-Arkfive` para **PSP Go N1000**.
  3. Obtener tu **autorización explícita** para ese paso independiente.

---

## 7. Procedimiento de recuperación específico para PSP Go N1000

1. **Recuperación por software (cuando la consola aún arranca):**
   * En modo temporal: un apagado completo devuelve la consola a `6.61` oficial de inmediato.
   * Con ARK-5 + `cIPL` + `DC10` instalados correctamente: el ecosistema `PSP-Arkfive` permite configurar un disparador de arranque (como mantener pulsado el gatillo **L** al encender) para abrir el entorno de recuperación **DC10** (`Despertar del Cementerio`).
2. **Recuperación ante brick severo en PSP Go:**
   * No existe Pandora simple por batería. Un desbrickeo por hardware en PSP Go requiere herramientas avanzadas (**Baryon Sweeper** + tarjeta **Memory Stick Micro M2** preparada como Magic Memory Stick + DC10). Por eso la prevención (respaldo SHA-256, modo temporal primero, batería ≥ 75% con cargador y fuentes oficiales) es crítica.

---

## 8. Preservación de `ef0:` y partidas guardadas

* Tu memoria interna actual (`10.92 GiB` usados, **18 partidas en `PSP/SAVEDATA`**, **10 juegos en `ISO/`**, emuladores y PS1) queda íntegramente respaldada en `C:\Users\apalm\PSP_GO_BACKUP` y verificada por SHA-256.
* Ningún paso de instalación temporal de FasterARK formatea `ef0:` ni altera `PSP/SAVEDATA` o `ISO/`.
* Los 3 nombres de archivo con caracteres/extensiones problemáticas (`Dantes Inferno...ISO`, `Grande Fausto...#TeslaLoquendo969.iso`, `Prince of Persia Revelations .cso`) solo se normalizarán en una fase separada **después** de confirmar el respaldo 100% verificado y con tu aprobación explícita.
