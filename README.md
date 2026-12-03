# ESP32-S3 OTA Firmware (AWS S3 + GitHub Actions + MQTT TLS)

Proyecto PlatformIO para ESP32-S3 configurado para compilar en la nube con GitHub Actions, almacenar los binarios versionados en AWS S3 y notificar actualizaciones OTA por MQTT TLS.

## Estructura

- `platformio.ini`: configuración de PlatformIO (`esp32-s3-devkitc-1`, `espressif32@6.8.1`).
- `include/config.h`: valores por defecto y certificado raíz TLS.
- `src/main.cpp`: firmware base con conexión WiFi, MQTT TLS y descarga OTA por HTTPS.
- `scripts/add_env_defines.py`: inyecta variables de entorno y `ROOT_CA` de forma segura.
- `scripts/avisar_ota.py`: publica el aviso retenido con QoS 1 en el broker MQTT.
- `.github/workflows/ota-update.yml`: compila en cada push a `main` y sube/notifica en cada tag `v*.*.*`.

## Flujo de publicación

1. Push a `main` → compila el `.bin` y lo deja disponible como artifact en GitHub Actions.
2. Push de un tag `v1.0.0` → compila, sube `firmware_v1.0.0.bin` a S3, genera una URL pre-firmada (7 días) y publica el JSON OTA por MQTT si `MQTT_SERVER` está configurado.
