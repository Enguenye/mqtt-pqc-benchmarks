"""Shared, post-framework measurement configuration for the three boards."""
import hashlib
import json
import re
import subprocess
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
workspace = project.parent
build = Path(env.subst("$BUILD_DIR"))
defines = env.ParseFlags(env.get("BUILD_FLAGS", []))["CPPDEFINES"]
options = {item[0]: str(item[1]) for item in defines if isinstance(item, (tuple, list))}
diagnostics = int(options.get("MEASUREMENT_DIAGNOSTICS", "0"))
if diagnostics not in (0, 1):
    raise RuntimeError("MEASUREMENT_DIAGNOSTICS must be 0 or 1")

target = env.subst("$PIOENV")
board, libdir, cache = {
    "nodemcuv2": ("ESP8266-NodeMCU", "liboqs_esp8266", workspace / "liboqs/build-esp8266-crypto"),
    "esp32dev": ("ESP32-D0WD-V3", "liboqs_esp32", workspace / "liboqs/build-esp32-crypto"),
    "uno_r4_wifi": ("Arduino-UNO-R4-WiFi", "liboqs_unor4", project / ".pio/liboqs-unor4"),
}[target]

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest() if path.is_file() else None

archive = project / "lib" / libdir / "lib/liboqs.a"
archive_hash = digest(archive)
cache_matches = archive_hash is not None and archive_hash == digest(cache / "lib/liboqs.a")
cache_values = {}
if cache_matches and (cache / "CMakeCache.txt").is_file():
    for line in (cache / "CMakeCache.txt").read_text().splitlines():
        match = re.match(r"([^:#]+):[^=]+=(.*)", line)
        if match:
            cache_values[match[1]] = match[2]
oqs_keys = ("CMAKE_BUILD_TYPE", "CMAKE_C_FLAGS", "CMAKE_C_FLAGS_MINSIZEREL",
            "OQS_MEMOPT_BUILD", "OQS_EMBEDDED_BUILD", "OQS_DIST_BUILD",
            "OQS_OPT_TARGET", "OQS_USE_OPENSSL", "OQS_MINIMAL_BUILD")
oqs = {key: cache_values.get(key) for key in oqs_keys}
oqs.update(archive_sha256=archive_hash, cache_archive_match=cache_matches)
oqs_config = project / "lib" / libdir / "include/oqs/oqsconfig.h"
version = re.search(r'#define OQS_VERSION_TEXT "([^"]+)"', oqs_config.read_text()) if oqs_config.is_file() else None
oqs["version"] = version[1] if version else None
oqs["compiler_version"] = None
if cache_matches:
    for compiler in (cache / "CMakeFiles").glob("*/CMakeCCompiler.cmake"):
        version = re.search(r'set\(CMAKE_C_COMPILER_VERSION "([^"]+)"', compiler.read_text())
        if version:
            oqs["compiler_version"] = version[1]
wolf_dir = workspace / "wolfssl"
wolf_version = re.search(r'#define LIBWOLFSSL_VERSION_STRING\s+"([^"]+)"', (wolf_dir / "wolfssl/version.h").read_text())
def git_output(*args):
    result = subprocess.run(["git", "-C", str(wolf_dir), *args], capture_output=True)
    return result.stdout if result.returncode == 0 else None
wolf_revision = git_output("rev-parse", "HEAD")
wolf_diff = git_output("diff", "HEAD", "--", "src", "wolfcrypt", "wolfssl")
settings = [workspace / "wolfssl/user_settings.h", project / "include/user_settings.h"]
config = {
    "kind": "build_config", "measurement_schema": 2, "board": board,
    "experiment_mode": int(options.get("EXPERIMENT_MODE", "1")),
    "measurement_diagnostics": bool(diagnostics), "mqtt_payload_b": 64,
    "application_ccflags": env.subst("$CCFLAGS"),
    "experiment_defines": {key: value for key, value in options.items()
                           if key.startswith(("ENABLE_", "EXPERIMENT_", "UNOR4_", "BOARD_", "MQTT_", "ARDUINO_LOOP_STACK"))
                           and not any(secret in key for secret in ("PASSWORD", "SECRET", "HOST", "USER"))},
    "liboqs": oqs,
    "wolfssl_version": wolf_version[1] if wolf_version else None,
    "wolfssl_revision": wolf_revision.decode().strip() if wolf_revision else None,
    "wolfssl_tracked_source_diff_sha256": hashlib.sha256(wolf_diff).hexdigest() if wolf_diff is not None else None,
    "wolfssl_settings_sha256": [digest(path) for path in settings],
    "heap_method": ("allocator_boundaries_plus_phase_snapshots_v1"
                    if int(options.get("EXPERIMENT_MODE", "1")) == 2
                    else "allocator_boundary_observations") if diagnostics else "snapshots_only",
    "cycles_method": "raw32_when_unambiguous_plus_clock_estimate64",
    "timing_limit_us": 4294967295,
}
build.mkdir(parents=True, exist_ok=True)
header = build / "measurement_build_config.h"
content = "#pragma once\n#define MEASUREMENT_BUILD_JSON_PREFIX " + json.dumps(json.dumps(config, separators=(",", ":"))[:-1]) + "\n"
if not header.exists() or header.read_text() != content:
    header.write_text(content)
(build / "measurement-build.json").write_text(json.dumps(config, indent=2))
