"""Override only the Windows SAM-BA reset, after PlatformIO installs its tools."""
import sys
from pathlib import Path
from time import sleep

from serial import Serial

Import("env")

sys.path.insert(0, str(Path(env.subst("$PROJECT_DIR")) / "scripts"))
from upload_reset import install_windows_reset

if install_windows_reset(env, sys.platform, Serial, sleep):
    print("UNO R4 Windows DTR reset workaround enabled (project-local).")
