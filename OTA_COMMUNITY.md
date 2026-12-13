# Actualizaciones OTA - Cocodrilo OS Community

Esta implementacion pertenece **solo al firmware Community**. No reutilizar el
firmware personalizado ni sus credenciales. El firmware de la consola personal
permanece sin instalacion OTA.

## Estado

- Incluido en `src/community/ActualizacionWiFiOTA.h`, con pantalla de
  instalacion en `staging/cocodrilo-os.ino` (B desde Actualizaciones,
  confirmacion adicional mediante A).
- El manifiesto se consulta en
  `https://backmeteor4090quintana.github.io/arcade-console-updates/community/update.json`.
  **No se ha publicado todavia un paquete OTA Community en esa ruta.**
- Se exige TLS con CA, fecha valida, descarga completa, tamaño y SHA-256
  coincidentes, al menos 40 % de bateria y una particion OTA suficiente.
- El instalador queda **bloqueado** si el bootloader no fue compilado con
  `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`. El build Arduino habitual no
  demuestra que esa opcion este habilitada: verificar/crear bootloader propio
  antes de utilizar OTA en dispositivos reales.
- Despues del primer arranque del nuevo firmware se confirma la imagen si
  concluye la inicializacion minima de pantalla; probar un firmware fallido
  de forma controlada y afinar los criterios de salud antes de una publicacion.
- USB y microSD siguen como medios de recuperacion independientes.

## Manifiesto propuesto

```json
{
  "version": "1.0.4",
  "available": false,
  "title": "Actualizacion Community",
  "message": "Publicacion de prueba",
  "firmware_url": "https://backmeteor4090quintana.github.io/arcade-console-updates/community/firmware-community.bin",
  "firmware_sha256": "<64 caracteres hexadecimales del BIN>",
  "firmware_size": 0
}
```

Los valores de firmware son solo un **ejemplo de esquema**: publicar un BIN
Community comprobado, calcular el SHA-256 y tamaño reales, y cambiar
`available` a `true` unicamente despues de validar integridad y rollback.
Nunca copiar un BIN desde `cocodrilo-os` personal al canal Community.

## Pendiente antes de uso real

1. Compilacion CI de Community completamente correcta.
2. Bootloader con rollback de ESP-IDF confirmado (no solo particiones OTA).
3. Firmware de prueba Community, artefacto accesible por HTTPS con su SHA-256.
4. Pruebas fisicas de actualizacion normal, corte de red y fallo al arrancar.
5. Verificar que el anuncio y `VERSION_ACTUAL` correspondan a Community.

El canal permanece inactivo mientras cualquiera de estas condiciones falte.
