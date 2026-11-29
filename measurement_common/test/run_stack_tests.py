"""Run the actual C++ regression checks without requiring the Windows CRT SDK."""
import ctypes
import sys
from pathlib import Path

if __name__ == "__main__":
    library = ctypes.CDLL(str(Path(sys.argv[1]).resolve()))
    name = sys.argv[2] if len(sys.argv) > 2 else "runStackTests"
    check = getattr(library, name)
    check.argtypes = []
    check.restype = ctypes.c_int
    line = check()
    if line:
        raise SystemExit(f"{name} failed at C++ source line {line}")
    print(f"{name}: all C++ regression checks passed.")
