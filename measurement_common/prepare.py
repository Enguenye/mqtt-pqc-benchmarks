"""Set flags before PlatformIO clones environments for libraries."""
from pathlib import Path
Import("env")
env.AppendUnique(CCFLAGS=["-fstack-usage"])
env.AppendUnique(CPPPATH=[str(Path(env.subst("$BUILD_DIR")).resolve())])
defines = env.ParseFlags(env.get("BUILD_FLAGS", []))["CPPDEFINES"]
options = {item[0]: str(item[1]) for item in defines if isinstance(item, (tuple, list))}
value = options.get("MEASUREMENT_DIAGNOSTICS", "0")
if value not in ("0", "1"):
    raise RuntimeError("MEASUREMENT_DIAGNOSTICS must be 0 or 1")
if value == "1":
    env.AppendUnique(LINKFLAGS=["-Wl,--wrap=" + name for name in ("malloc", "calloc", "realloc", "free")])
