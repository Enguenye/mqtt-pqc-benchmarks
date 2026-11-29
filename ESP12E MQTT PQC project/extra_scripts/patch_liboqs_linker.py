from pathlib import Path

Import("env")


def patch_liboqs_linker_script(source, target, env):
    build_dir = Path(env.subst("$BUILD_DIR"))
    linker_script = build_dir / "ld" / "local.eagle.app.v6.common.ld"

    if not linker_script.exists():
        print("liboqs linker patch: generated linker script not found yet")
        return

    text = linker_script.read_text()
    liboqs_flash_rule = "    *liboqs.a:(.literal .text .literal.* .text.*)\n"

    if liboqs_flash_rule in text:
        return

    bearssl_flash_rule = "    *libbearssl.a:(.literal .text .literal.* .text.*)\n"
    generic_flash_rule = (
        "    *(.irom0.literal .irom.literal .irom.text.literal .irom0.text "
        ".irom0.text.* .irom.text .irom.text.*)\n"
    )

    if bearssl_flash_rule in text:
        text = text.replace(bearssl_flash_rule, bearssl_flash_rule + liboqs_flash_rule)
    elif generic_flash_rule in text:
        text = text.replace(generic_flash_rule, liboqs_flash_rule + generic_flash_rule)
    else:
        print("liboqs linker patch: flash text section anchor not found")
        return

    linker_script.write_text(text)
    print("liboqs linker patch: routed liboqs.a code to flash")


env.AddPreAction("$BUILD_DIR/${PROGNAME}.elf", patch_liboqs_linker_script)
