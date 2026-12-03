"""Inyecta variables de entorno en tiempo de compilacion sin romper builds sin secrets."""
import os

Import("env")

STRING_VARS = [
    "FIRMWARE_VERSION",
    "COUNTRY",
    "STATE",
    "CITY",
    "MQTT_SERVER",
    "MQTT_USER",
    "MQTT_PASSWORD",
    "WIFI_SSID",
    "WIFI_PASSWORD",
    "OTA_TOPIC",
]

for name in STRING_VARS:
    value = os.environ.get(name, "").strip()
    if value:
        env.Append(CPPDEFINES=[(name, env.StringifyMacro(value))])
        masked = "***" if any(s in name for s in ("PASSWORD", "USER")) else value
        print(f"[add_env_defines] {name}={masked}")

port_raw = os.environ.get("MQTT_PORT", "").strip()
if port_raw:
    try:
        int(port_raw)
        env.Append(CPPDEFINES=[("MQTT_PORT", port_raw)])
        print(f"[add_env_defines] MQTT_PORT={port_raw}")
    except ValueError:
        print(f"[add_env_defines] MQTT_PORT='{port_raw}' invalido; se usa valor por defecto")

ca = os.environ.get("ROOT_CA", "").strip().strip('"')
if ca and "BEGIN CERTIFICATE" in ca:
    pem = ca.replace("\\n", "\n").strip()
    dest = os.path.join(env.subst("$PROJECT_INCLUDE_DIR"), "root_ca_env.h")
    with open(dest, "w", encoding="utf-8") as f:
        f.write("// Generado automaticamente en tiempo de compilacion. No versionar.\n")
        f.write("#pragma once\n")
        f.write('static const char ROOT_CA_ENV[] = R"PEM(' + pem + '\n)PEM";\n')
    env.Append(CPPDEFINES=["ROOT_CA_DESDE_ENTORNO"])
    print("[add_env_defines] ROOT_CA cargado desde entorno")
