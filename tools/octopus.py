#!/usr/bin/env python3
"""Local Octopus build, flash, settings, and script utility."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
SCHEMA = ROOT / "config/settings.schema.json"
DEFAULT_SETTINGS = ROOT / "config/settings.json"
PARSER_HEADER = ROOT / "firmware/components/module_hid/include/ducky_script.h"
PARTITIONS = ROOT / "firmware/partitions.csv"


def validate_settings(path):
    schema = json.loads(SCHEMA.read_text(encoding="utf-8"))
    raw = Path(path).read_bytes()
    def unique_pairs(pairs):
        result = {}
        for key, value in pairs:
            if key in result:
                raise ValueError(f"duplicate JSON field: {key}")
            result[key] = value
        return result
    try:
        value = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_pairs)
    except (UnicodeError, json.JSONDecodeError) as exc:
        raise ValueError(f"invalid UTF-8 JSON: {exc}") from exc

    def check(node, spec, name):
        kind = spec.get("type")
        if kind == "object":
            if not isinstance(node, dict):
                raise ValueError(f"{name}: expected object")
            for required in spec.get("required", []):
                if required not in node:
                    raise ValueError(f"{name}.{required}: required field missing")
            for key, item in node.items():
                if key in spec.get("properties", {}):
                    check(item, spec["properties"][key], f"{name}.{key}")
                elif spec.get("additionalProperties") is False:
                    raise ValueError(f"{name}.{key}: unknown field")
        elif kind == "string":
            if not isinstance(node, str):
                raise ValueError(f"{name}: expected string")
            if not spec.get("minLength", 1) <= len(node) <= spec.get("maxLength", 32):
                raise ValueError(f"{name}: string length out of range")
            if any(ord(ch) < 32 or ord(ch) > 126 or ch in '\\"' for ch in node):
                raise ValueError(f"{name}: unsupported string character")
        elif kind == "integer":
            if type(node) is not int and not (type(node) is float and node.is_integer()):
                raise ValueError(f"{name}: expected integer")
            if not spec.get("minimum", node) <= node <= spec.get("maximum", node):
                raise ValueError(f"{name}: integer out of range")
        elif kind == "boolean" and type(node) is not bool:
            raise ValueError(f"{name}: expected boolean")
        if "const" in spec and node != spec["const"]:
            raise ValueError(f"{name}: unsupported value")
        if "enum" in spec and node not in spec["enum"]:
            raise ValueError(f"{name}: unsupported value")

    check(value, schema, "settings")
    encoded = json.dumps(value, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    if len(encoded) > 1536:
        raise ValueError(f"settings: {len(encoded)} bytes after compacting (max 1536)")
    return encoded


def serial_command(port, command, timeout=8):
    try:
        import serial
    except ImportError as exc:
        raise RuntimeError("Install serial support: python -m pip install pyserial") from exc
    with serial.Serial(port, 115200, timeout=0.5, write_timeout=5) as device:
        device.dtr = False
        device.rts = False
        time.sleep(1.5)
        device.reset_input_buffer()
        device.write(command + b"\n")
        device.flush()
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            line = device.readline().decode("utf-8", errors="replace").strip()
            if line.startswith("OCTOPUS_CFG "):
                if line.startswith("OCTOPUS_CFG ERR "):
                    raise RuntimeError(line)
                return line
        raise TimeoutError("No configuration response; check COM port, console, and firmware version")


def header_limit(name):
    match = re.search(r"^#define\s+" + re.escape(name) + r"\s+(\d+)\s*$",
                      PARSER_HEADER.read_text(encoding="utf-8"), re.M)
    if not match:
        raise RuntimeError(f"Missing {name} in {PARSER_HEADER}")
    return int(match.group(1))


def validate_script(raw, name):
    maximum = header_limit("OCTOPUS_MAX_SCRIPT_BYTES")
    line_max = header_limit("OCTOPUS_MAX_LINE_BYTES")
    if not 1 <= len(raw) <= maximum or b"\0" in raw:
        raise ValueError(f"{name}: script must be 1-{maximum} bytes without NUL")
    for number, line in enumerate(raw.split(b"\n"), 1):
        line = line.removesuffix(b"\r")
        token = line.lstrip(b" \t").split(maxsplit=1)[0].upper() if line.strip() else b""
        if len(line) > line_max and token not in (b"REM", b"STRING", b"STRINGLN"):
            raise ValueError(f"{name}: line {number} is {len(line)} bytes (max {line_max})")


def partition(name):
    for line in PARTITIONS.read_text(encoding="utf-8").splitlines():
        fields = [piece.strip() for piece in line.split(",")]
        if len(fields) >= 5 and fields[0] == name:
            if fields[1:3] != ["data", "littlefs"]:
                raise ValueError(f"{name}: expected data/littlefs partition")
            return int(fields[3], 0), int(fields[4], 0)
    raise ValueError(f"Partition {name} missing")


def update_scripts(source, transport, port, generate_only):
    source = Path(source)
    if not source.is_absolute():
        source = ROOT / source
    raw = source.read_bytes()
    validate_script(raw, source)
    target = "notepad.txt" if transport == "USB" else "hello.txt"
    files = {}
    for path in (ROOT / "scripts").iterdir():
        if path.is_file():
            if not re.fullmatch(r"[A-Za-z0-9_.-]{1,43}\.txt", path.name):
                raise ValueError(f"Unsupported script filename: {path.name}")
            data = path.read_bytes()
            validate_script(data, path)
            files[path.name] = data
    files[target] = raw
    if len(files) > 16:
        raise ValueError("At most 16 scripts are supported")
    offset, size = partition("scripts")
    output = ROOT / "build/script-upload/scripts.bin"
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="octopus-scripts-") as directory:
        stage = Path(directory)
        for name, data in files.items():
            (stage / name).write_bytes(data)
        subprocess.run([sys.executable, "-m", "littlefs", "create", "--name-max", "64",
                        "--block-size", "4096", "--fs-size", str(size), str(stage), str(output)], check=True)
    if output.stat().st_size != size:
        raise RuntimeError("LittleFS image size mismatch")
    print(f"Script image: {output}; firmware was not rebuilt")
    if not generate_only:
        if not port:
            raise ValueError("--port required for script upload")
        subprocess.run([sys.executable, "-m", "esptool", "--chip", "esp32s3",
                        "--port", port, "write-flash", hex(offset), str(output)], check=True)
        print(f"Updated {target} at partition offset {hex(offset)}")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    group = cli.add_subparsers(dest="area", required=True)
    firmware = group.add_parser("firmware")
    firmware.add_argument("action", choices=["build", "flash"])
    firmware.add_argument("--port")
    scripts = group.add_parser("scripts")
    scripts.add_argument("action", choices=["upload", "validate"])
    scripts.add_argument("--file", default="payload.txt")
    scripts.add_argument("--transport", choices=["USB", "BLE"], default="USB")
    scripts.add_argument("--port")
    scripts.add_argument("--generate-only", action="store_true")
    config = group.add_parser("config")
    config.add_argument("action", choices=["validate", "get", "set", "defaults", "backup"])
    config.add_argument("--file")
    config.add_argument("--port")
    device = group.add_parser("device")
    device.add_argument("action", choices=["info", "logs"])
    device.add_argument("--port", required=True)
    args = cli.parse_args()
    if args.area == "firmware":
        command = ["idf.py"]
        if args.action == "flash":
            if not args.port:
                raise ValueError("--port required for firmware flash")
            command += ["-p", args.port]
        command += ["build" if args.action == "build" else "flash"]
        subprocess.run(command, cwd=ROOT, check=True)
    elif args.area == "scripts":
        if args.action == "validate":
            path = Path(args.file)
            if not path.is_absolute():
                path = ROOT / path
            validate_script(path.read_bytes(), path)
            print(f"Valid size and line boundaries: {path}")
        else:
            update_scripts(args.file, args.transport, args.port, args.generate_only)
    elif args.area == "config":
        if args.action == "backup" and not args.file:
            raise ValueError("--file required for backup; choose a path outside the repository")
        if not args.file:
            args.file = str(DEFAULT_SETTINGS)
        if args.action == "validate":
            print(f"Valid schema version 1 settings ({len(validate_settings(args.file))} bytes)")
        else:
            if not args.port:
                raise ValueError("--port required for device configuration")
            if args.action == "set":
                print(serial_command(args.port, b"CFG SET " + validate_settings(args.file)))
            elif args.action == "defaults":
                print(serial_command(args.port, b"CFG DEFAULTS"))
            elif args.action in ("get", "backup"):
                response = serial_command(args.port, b"CFG GET")
                data = response.removeprefix("OCTOPUS_CFG DATA ")
                if args.action == "get":
                    print(json.dumps(json.loads(data), indent=2))
                else:
                    target = Path(args.file)
                    with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=target.parent,
                                                     delete=False) as temporary:
                        json.dump(json.loads(data), temporary, indent=2)
                        temporary.write("\n")
                    os.replace(temporary.name, target)
                    print(f"Saved backup: {target}")
    else:
        if args.action == "info":
            print(serial_command(args.port, b"CFG INFO"))
        else:
            import serial
            with serial.Serial(args.port, 115200, timeout=1) as device:
                device.dtr = False
                device.rts = False
                while True:
                    chunk = device.readline()
                    if chunk:
                        print(chunk.decode("utf-8", errors="replace"), end="")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError, TimeoutError, OSError, ImportError, subprocess.CalledProcessError) as exc:
        print(f"octopus: {exc}", file=sys.stderr)
        sys.exit(1)
