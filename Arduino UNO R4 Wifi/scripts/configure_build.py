from pathlib import Path
import re
import sys

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
sys.path.insert(0, str(project / "scripts"))
env.Append(CCFLAGS=["-fstack-usage"])
defines = env.ParseFlags(env.get("BUILD_FLAGS", []))["CPPDEFINES"]
options = {item[0]: str(item[1]) for item in defines if isinstance(item, (list, tuple))}
mode = int(options.get("EXPERIMENT_MODE", "1"))
if mode not in (1, 2):
    raise RuntimeError("EXPERIMENT_MODE must be 1 (crypto) or 2 (MQTT)")
if int(options.get("MQTT_EXPERIMENT_TRANSPORT", "0")) not in (0, 1, 2, 3):
    raise RuntimeError("MQTT_EXPERIMENT_TRANSPORT must be 0, 1, 2, or 3")
if options.get("ENABLE_SIGNATURE_TESTS", "0") != "0":
    raise RuntimeError("Signature tests are not ported to the UNO; keep ENABLE_SIGNATURE_TESTS=0")
stack = int(options.get("UNOR4_STACK_BYTES", "12288" if mode == 1 else "6144"))
if not 4096 <= stack <= 26624:
    raise RuntimeError("UNOR4_STACK_BYTES must be between 4096 and 26624")
if stack % 8:
    raise RuntimeError("UNOR4_STACK_BYTES must be a multiple of 8")
if options.get("UNOR4_KEM_RAM_GUARD", "1") not in ("0", "1"):
    raise RuntimeError("UNOR4_KEM_RAM_GUARD must be 0 or 1")
if options.get("UNOR4_TLS_DEBUG", "0") not in ("0", "1"):
    raise RuntimeError("UNOR4_TLS_DEBUG must be 0 or 1")
if "UNOR4_STACK_BYTES" not in options:
    env.Append(CPPDEFINES=[("UNOR4_STACK_BYTES", stack)])

if mode == 1:
    oqs = project / "lib/liboqs_unor4"
    if not (oqs / "lib/liboqs.a").is_file():
        raise RuntimeError("Run scripts/build_liboqs.ps1 first")
    env.Append(CPPPATH=[str(oqs / "include")], LIBPATH=[str(oqs / "lib")], LIBS=["oqs"])
    env.Replace(SRC_FILTER=["+<*>", "-<mqtt_tls_pubsub.cpp>", "-<wolfssl_wifi_client.cpp>"])
    env.GetProjectConfig().set("env:" + env["PIOENV"], "lib_ignore",
                              ["wolfssl-local", "PubSubClient", "WiFiS3"])
else:
    if options.get("UNOR4_TLS_DEBUG", "0") == "1":
        from generate_error_trace import generate
        trace_dir = Path(env.subst("$BUILD_DIR")) / "tls-debug"
        generate(project.parent / "wolfssl", trace_dir)
        env.Prepend(CPPPATH=[str(trace_dir)])
    env.Append(CPPDEFINES=["WOLFSSL_USER_SETTINGS", "WOLFSSL_HAVE_SP_RSA"])
    # Force one configuration for both the application and linked wolfSSL sources.
    env.Append(CCFLAGS=["-include", str(project / "include/user_settings.h")])
    env.Replace(SRC_FILTER=["+<*>", "-<experiment_runner.cpp>"])
    env.GetProjectConfig().set("env:" + env["PIOENV"], "lib_ignore",
                              ["bearssl_x25519", "monocypher", "liboqs_unor4"])

framework = Path(env.PioPlatform().get_package_dir("framework-arduinorenesas-uno"))
variant = framework / "variants/UNOWIFIR4"
output = Path(env.subst("$BUILD_DIR")) / "unor4-linker"
output.mkdir(parents=True, exist_ok=True)
regions = (variant / "memory_regions.ld").read_text()
# The precompiled FSP reset vector points to g_main_stack + 0x400. Keep that
# object at the vendor address; enlarge the protected space BELOW it instead.
regions += f"\nUNOR4_STACK_RESERVE_BYTES = {stack};\n"
(output / "memory_regions.ld").write_text(regions)
linker = (variant / "fsp.ld").read_text()
linker, count = re.subn(r'INCLUDE\s+"?memory_regions.ld"?',
                        'INCLUDE "' + (output / "memory_regions.ld").as_posix() + '"', linker)
if count != 1:
    raise RuntimeError("Unexpected UNO linker INCLUDE")
# FSP's unused g_heap placeholder enforces an 8 KiB minimum. Our bounded
# _sbrk uses __HeapBase..__HeapLimit instead; discard only that startup object.
linker, count = re.subn(r"\bSECTIONS\s*\{",
                       "SECTIONS\n{\n  /DISCARD/ : { *libfsp.a:startup.o(.heap) }", linker)
if count != 1:
    raise RuntimeError("Unexpected UNO linker SECTIONS")
linker, count = re.subn(r"KEEP\s*\(\s*\*\(\.heap\)\s*\)",
                       "KEEP(*(.heap))\n        __HeapStaticEnd = .;", linker)
if count != 1:
    raise RuntimeError("Unexpected UNO linker heap reservation")
# liboqs builds PIC even as a static archive. Its GOT must be copied from flash
# with .data; FSP startup does not initialize orphan .got output sections.
linker, count = re.subn(r"(?m)^(\s*)__data_end__\s*=\s*\.;",
                       r"\1*(.got .got.*)\n\1. = ALIGN(4);\n\1__data_end__ = .;", linker)
if count != 1:
    raise RuntimeError("Unexpected UNO initialized-data boundary")
for symbol in ("__HeapLimit", "__StackLimit"):
    linker, count = re.subn(rf"{symbol}\s*=\s*\.;",
                            f"{symbol} = ABSOLUTE(__StackTop - UNOR4_STACK_RESERVE_BYTES);", linker)
    if count != 1:
        raise RuntimeError(f"Unexpected UNO linker definition for {symbol}")
linker += '\nASSERT(__StackTopAll == __StackTop, "FSP stack object is misplaced")\n'
linker += 'ASSERT(__HeapStaticEnd <= __HeapLimit, "Reserved stack overlaps heap")\n'
(output / "fsp.ld").write_text(linker)
env.Replace(LDSCRIPT_PATH=str(output / "fsp.ld"))
env.BoardConfig().update("build.ldscript", str(output / "fsp.ld"))

sys.path.insert(0, str(project / "scripts"))
from verify_stack import verify_elf

def check_stack_after_link(source, target, env):
    layout = verify_elf(str(target[0]))
    print(f"Stack and GOT layout verified: initial SP=0x{layout['initial_sp']:08x}, "
          f"reserved={layout['reserve']} bytes, "
          f"heap capacity={layout['heap_limit'] - layout['heap_base']} bytes")

env.AddPostAction("$BUILD_DIR/${PROGNAME}.elf", check_stack_after_link)
