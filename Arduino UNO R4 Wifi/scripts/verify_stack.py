"""Validate the FSP reset vector, stack boundaries and initialized GOT placement."""
import argparse
import struct


def validate_layout(layout):
    if layout["initial_sp"] != layout["stack_top"]:
        raise ValueError("Reset vector does not start at __StackTop")
    if layout["stack_top"] - layout["heap_limit"] != layout["reserve"]:
        raise ValueError("Heap limit does not protect the configured stack reserve")
    if layout["stack_limit"] != layout["heap_limit"]:
        raise ValueError("Stack and heap boundaries disagree")
    if layout["heap_end"] < layout["heap_base"]:
        raise ValueError("Static heap end precedes heap base")
    if layout["heap_end"] > layout["heap_limit"]:
        raise ValueError("Static heap reservation overlaps the stack")
    if layout["initial_sp"] % 8:
        raise ValueError("Initial SP is not 8-byte aligned")
    if layout["stack_limit"] % 8:
        raise ValueError("Stack limit is not 8-byte aligned")
    return layout


def validate_got(data_start, data_end, got_address, sections):
    if got_address is not None and not data_start <= got_address < data_end:
        raise ValueError("Global offset table is outside the initialized .data range")
    for name, address, size in sections:
        if (name == ".got" or name.startswith(".got.")) and size:
            if address < data_start or address + size > data_end:
                raise ValueError(f"{name} is not covered by startup data initialization")


def verify_elf(path):
    from elftools.elf.elffile import ELFFile

    with open(path, "rb") as stream:
        elf = ELFFile(stream)
        symbols = {symbol.name: symbol["st_value"]
                   for symbol in elf.get_section_by_name(".symtab").iter_symbols()}
        validate_got(symbols["__data_start__"], symbols["__data_end__"],
                     symbols.get("_GLOBAL_OFFSET_TABLE_"),
                     [(section.name, section["sh_addr"], section["sh_size"])
                      for section in elf.iter_sections()])
        text = elf.get_section_by_name(".text")
        vector_offset = symbols["__Vectors"] - text["sh_addr"]
        initial_sp = struct.unpack_from("<I", text.data(), vector_offset)[0]
        return validate_layout({
            "initial_sp": initial_sp,
            "stack_top": symbols["__StackTop"],
            "heap_limit": symbols["__HeapLimit"],
            "stack_limit": symbols["__StackLimit"],
            "heap_base": symbols["__HeapBase"],
            "heap_end": symbols["__HeapStaticEnd"],
            "reserve": symbols.get("UNOR4_STACK_RESERVE_BYTES", symbols["BSP_CFG_STACK_MAIN_BYTES"]),
        })


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("elf")
    print(verify_elf(parser.parse_args().elf))
