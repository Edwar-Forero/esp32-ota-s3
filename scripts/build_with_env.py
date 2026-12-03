#!/usr/bin/env python3
"""Carga variables desde .env y ejecuta PlatformIO (compilar, subir o monitor)."""
import os
import subprocess
import sys
from pathlib import Path

project_dir = Path(__file__).resolve().parent.parent
os.chdir(project_dir)

env_file = project_dir / ".env"
if env_file.exists():
    with open(env_file, "r", encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith("#") and "=" in line:
                key, value = line.split("=", 1)
                key = key.strip()
                value = value.strip()
                if (value.startswith('"') and value.endswith('"')) or (
                    value.startswith("'") and value.endswith("'")
                ):
                    value = value[1:-1]
                os.environ[key] = value

pio_python = Path.home() / ".platformio" / "penv" / "Scripts" / "python.exe"
if pio_python.exists():
    cmd = [str(pio_python), "-m", "platformio"]
else:
    cmd = ["pio"]

args = sys.argv[1:]
if not args:
    cmd.append("run")
elif args[0] == "upload":
    cmd.extend(["run", "-t", "upload"] + args[1:])
elif args[0] == "monitor":
    cmd.extend(["device", "monitor"] + args[1:])
else:
    cmd.extend(["run"] + args)

subprocess.run(cmd, check=True)
