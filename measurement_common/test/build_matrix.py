"""Compile both measurement modes without changing the user's platformio.ini."""
import argparse
import configparser
import re
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[2]
projects = {"uno": "Arduino UNO R4 Wifi", "esp32": "ESP-32 MQTT PQC tests",
            "esp8266": "ESP12E MQTT PQC project"}
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--boards", nargs="+", choices=list(projects), default=list(projects))
parser.add_argument("--modes", nargs="+", type=int, choices=[1, 2], default=[1, 2])
parser.add_argument("--diagnostics", nargs="+", type=int, choices=[0, 1], default=[0, 1])
args = parser.parse_args()
for board in args.boards:
    project = root / projects[board]
    for mode in args.modes:
        for diagnostic in args.diagnostics:
            config = configparser.ConfigParser(interpolation=None)
            config.read(project / "platformio.ini")
            section = next(s for s in config.sections() if s.startswith("env:"))
            flags = config[section]["build_flags"]
            for name, value in (("EXPERIMENT_MODE", mode), ("MEASUREMENT_DIAGNOSTICS", diagnostic)):
                flags = re.sub(r"-D" + name + r"=\d+", f"-D{name}={value}", flags)
            config[section]["build_flags"] = flags
            if "platformio" not in config:
                config.add_section("platformio")
            # Reuse one validation build directory per board; PlatformIO tracks flags.
            config["platformio"]["build_dir"] = ".pio/measurement-validation"
            config_path = project / ".pio/measurement-validation.ini"
            config_path.parent.mkdir(exist_ok=True)
            with config_path.open("w") as stream:
                config.write(stream)
            log = project / f".pio/measurement-mode{mode}-diag{diagnostic}.log"
            print(f"Building {board}: experiment {mode}, diagnostics {diagnostic}", flush=True)
            with log.open("w") as stream:
                result = subprocess.run([sys.executable, "-m", "platformio", "run", "-d", str(project),
                                         "-c", str(config_path)], stdout=stream, stderr=subprocess.STDOUT)
            lines = log.read_text(errors="replace").splitlines()
            if result.returncode:
                print("\n".join(lines[-70:]), flush=True)
                raise SystemExit(result.returncode)
            print("\n".join(line for line in lines if "SUCCESS" in line or
                            line.startswith(("RAM:", "Flash:", "Stack and GOT"))), flush=True)
