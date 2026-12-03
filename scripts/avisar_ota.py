#!/usr/bin/env python3
"""Publica el aviso OTA en el broker MQTT (QoS 1, mensaje retenido)."""
import json
import os
import sys

import paho.mqtt.client as mqtt

MAX_PAYLOAD_BYTES = 900
PUBLISH_TIMEOUT_SEC = 20


def create_client(client_id: str):
    try:
        return mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=client_id)
    except AttributeError:
        return mqtt.Client(client_id=client_id)


def main() -> int:
    required = ["FIRMWARE_VERSION", "FIRMWARE_URL", "DEVICE_TOPIC", "MQTT_SERVER"]
    missing = [k for k in required if not os.environ.get(k, "").strip()]
    if missing:
        print(f"Faltan variables requeridas: {', '.join(missing)}", file=sys.stderr)
        return 1

    version = os.environ["FIRMWARE_VERSION"].strip()
    url = os.environ["FIRMWARE_URL"].strip()
    topic = os.environ["DEVICE_TOPIC"].strip()
    server = os.environ["MQTT_SERVER"].strip()
    port = int(os.environ.get("MQTT_PORT", "8883") or "8883")
    user = os.environ.get("MQTT_USER", "").strip() or None
    password = os.environ.get("MQTT_PASSWORD", "").strip()
    use_tls = os.environ.get("MQTT_TLS", "").strip().lower() == "true" or port == 8883

    payload = json.dumps({"version": version, "url": url})
    if len(payload) > MAX_PAYLOAD_BYTES:
        print(
            f"El payload ({len(payload)} bytes) excede el limite de {MAX_PAYLOAD_BYTES} bytes.",
            file=sys.stderr,
        )
        return 1

    client = create_client("github-actions-ota-publisher")
    if user:
        client.username_pw_set(user, password)
    if use_tls:
        client.tls_set()

    try:
        client.connect(server, port, keepalive=30)
    except Exception as exc:
        print(f"No se pudo conectar a {server}:{port}: {exc}", file=sys.stderr)
        return 1

    client.loop_start()
    confirmed = False
    try:
        info = client.publish(topic, payload, qos=1, retain=True)
        info.wait_for_publish(timeout=PUBLISH_TIMEOUT_SEC)
        confirmed = info.is_published()
    except (ValueError, RuntimeError) as exc:
        print(f"Error durante la publicacion MQTT: {exc}", file=sys.stderr)
    finally:
        client.loop_stop()
        client.disconnect()

    if not confirmed:
        print(f"El broker no confirmo la publicacion en {topic}.", file=sys.stderr)
        return 1

    print(f"OTA publicado en {topic}: version={version} ({len(payload)} bytes, retenido)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
