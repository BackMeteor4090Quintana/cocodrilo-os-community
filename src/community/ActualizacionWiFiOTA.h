#ifndef COCODRILO_ACTUALIZACION_WIFI_OTA_H
#define COCODRILO_ACTUALIZACION_WIFI_OTA_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <Update.h>
#include <mbedtls/sha256.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <time.h>

namespace ActualizacionWiFiOTA {

// Solo se aceptan binarios publicados explicitamente en nuestro GitHub Pages.
// El codigo fuente privado nunca se expone; el firmware se publica por separado.
static constexpr const char *URL_BASE =
    "https://backmeteor4090quintana.github.io/arcade-console-updates/community/";

// CA DigiCert Global Root G2, valida cadena TLS y nombre del servidor.
// Si GitHub Pages cambia de CA, se actualiza esta raiz; NO usar setInsecure().
static constexpr const char *ROOT_CA = R"PEM(
-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
)PEM";

using CallbackProgreso = void (*)(size_t actual, size_t total);

struct Paquete {
  String url;
  String sha256;
  size_t tamano = 0;
};

inline bool rollbackCompilado() {
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) && CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  return esp_ota_get_next_update_partition(nullptr) != nullptr;
#else
  // Sin rollback del bootloader, una actualizacion OTA se rechaza.
  return false;
#endif
}

inline bool paqueteSeguro(const Paquete &p) {
  if (!p.url.startsWith(URL_BASE) || p.url.length() <= strlen(URL_BASE)) return false;
  // Evitar URL con credenciales, query, fragmentos y rutas ajenas.
  String ruta = p.url.substring(strlen(URL_BASE));
  if (ruta.indexOf("..") >= 0 || ruta.indexOf('?') >= 0 ||
      ruta.indexOf('#') >= 0 || ruta.indexOf('@') >= 0 ||
      ruta.indexOf("//") >= 0 || !ruta.endsWith(".bin")) return false;
  if (p.sha256.length() != 64 || p.tamano < 1024) return false;
  for (size_t i = 0; i < 64; ++i)
    if (!isxdigit((unsigned char)p.sha256[i])) return false;
  const esp_partition_t *particion = esp_ota_get_next_update_partition(nullptr);
  return particion && p.tamano <= particion->size;
}

inline void validarArranque(bool sistemaOK) {
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) && CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
  const esp_partition_t *actual = esp_ota_get_running_partition();
  esp_ota_img_states_t estado = ESP_OTA_IMG_UNDEFINED;
  if (!actual || esp_ota_get_state_partition(actual, &estado) != ESP_OK ||
      estado != ESP_OTA_IMG_PENDING_VERIFY) return;
  if (sistemaOK) {
    esp_err_t r = esp_ota_mark_app_valid_cancel_rollback();
    Serial.printf("[OTA] Arranque validado: %d\n", (int)r);
  } else {
    Serial.println("[OTA] Fallo de autocomprobacion: restaurando firmware previo");
    esp_ota_mark_app_invalid_rollback_and_reboot();
  }
#else
  (void)sistemaOK;
#endif
}

// Devuelve cadena vacia solo cuando Update.end() finalizo correctamente.
// Los errores abortan la escritura: el slot de arranque actual NO cambia.
inline String instalar(const Paquete &paquete, CallbackProgreso progreso = nullptr) {
  if (!rollbackCompilado()) return "Rollback del bootloader no habilitado";
  if (!paqueteSeguro(paquete)) return "Manifiesto OTA invalido";
  if (WiFi.status() != WL_CONNECTED) return "Wi-Fi sin conexion";
  if (time(nullptr) < 1700000000) return "Sin hora valida para verificar HTTPS";

  WiFiClientSecure cliente;
  cliente.setCACert(ROOT_CA);
  cliente.setTimeout(15000);

  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  if (!http.begin(cliente, paquete.url)) return "No se pudo abrir HTTPS";

  const int codigo = http.GET();
  if (codigo != HTTP_CODE_OK) {
    http.end();
    return String("Descarga HTTP ") + codigo;
  }
  if (http.getSize() <= 0 || (size_t)http.getSize() != paquete.tamano) {
    http.end();
    return "Tamano de descarga diferente al manifiesto";
  }

  if (!Update.begin(paquete.tamano, U_FLASH)) {
    http.end();
    return "No hay espacio en la particion OTA";
  }

  mbedtls_sha256_context hash;
  mbedtls_sha256_init(&hash);
  if (mbedtls_sha256_starts(&hash, 0) != 0) {
    mbedtls_sha256_free(&hash);
    Update.abort(); http.end();
    return "No se pudo iniciar SHA-256";
  }

  uint8_t buffer[2048];
  size_t leidosTotal = 0;
  uint32_t ultimaRespuesta = millis();
  String error;
  WiFiClientSecure *stream = &cliente;
  while (leidosTotal < paquete.tamano) {
    const size_t disponibles = stream->available();
    if (!disponibles) {
      if (!http.connected() || (uint32_t)(millis() - ultimaRespuesta) > 15000UL) {
        error = "Descarga incompleta o sin respuesta";
        break;
      }
      delay(5);
      continue;
    }
    size_t bloque = min((size_t)sizeof(buffer),
                        min(disponibles, paquete.tamano - leidosTotal));
    int n = stream->read(buffer, bloque);
    if (n <= 0) { delay(5); continue; }
    ultimaRespuesta = millis();
    if (leidosTotal == 0 && buffer[0] != 0xE9) {
      error = "No es una imagen de firmware ESP32";
      break;
    }
    if (mbedtls_sha256_update(&hash, buffer, n) != 0 ||
        Update.write(buffer, n) != (size_t)n) {
      error = "Error al escribir el firmware";
      break;
    }
    leidosTotal += (size_t)n;
    if (progreso) progreso(leidosTotal, paquete.tamano);
    delay(1);
  }

  uint8_t digest[32] = {};
  if (!error.length() && mbedtls_sha256_finish(&hash, digest) != 0)
    error = "Error al verificar SHA-256";
  mbedtls_sha256_free(&hash);
  http.end();

  if (!error.length()) {
    char recibido[65];
    for (int i = 0; i < 32; ++i)
      snprintf(recibido + (i * 2), 3, "%02x", digest[i]);
    recibido[64] = 0;
    String esperado = paquete.sha256; esperado.toLowerCase();
    if (esperado != recibido) error = "SHA-256 incorrecto: instalacion cancelada";
  }
  if (error.length()) {
    Update.abort();
    return error;
  }
  if (!Update.end(true) || !Update.isFinished()) {
    Update.abort();
    return "Firmware no pudo validarse";
  }
  return "";
}

} // namespace ActualizacionWiFiOTA
#endif
