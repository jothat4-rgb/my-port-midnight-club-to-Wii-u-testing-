#!/usr/bin/env python3
"""Audit the real lifter's REP string paths without changing production code.

The checks deliberately identify raw host-pointer shortcuts that would bypass
future guest-endian/MMIO accessors. They are expected findings, not failures.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "xboxrecomp"))
from tools.recomp.disasm import Instruction, Operand
from tools.recomp.lifter import Lifter


def lift(mnemonic):
    insn = Instruction(0x2000, 2, mnemonic, "", "")
    insn.operands = []
    return "\n".join(Lifter().lift_instruction(insn))


def require(label, code, fragment):
    if fragment not in code:
        raise SystemExit(f"FAIL {label}: expected generated fragment {fragment!r}")
    print(f"PASS {label}")


def main():
    movsb = lift("rep movsb")
    movsw = lift("rep movsw")
    movsd = lift("rep movsd")
    stosb = lift("rep stosb")
    stosw = lift("rep stosw")
    stosd = lift("rep stosd")

    for name, code, width in (
        ("movsb", movsb, 1),
        ("movsw", movsw, 2),
        ("movsd", movsd, 4),
    ):
        require(f"{name} clears ECX", code, "ecx = 0")
        require(f"{name} has backward-DF path", code, "else { uint32_t _i")
        if width > 1:
            require(f"{name} overlap path uses width-{width} MEM accessor",
                    code, f"MEM{width * 8}(edi + _i*{width})")

    # Forward non-overlap paths use raw host pointers and memcpy. This copies
    # bytes faithfully for ordinary RAM, but bypasses accessor/MMIO routing.
    for name, code in (("movsb", movsb), ("movsw", movsw), ("movsd", movsd)):
        require(f"{name} raw-pointer memcpy shortcut", code, "memcpy(_d, _s, _n)")
        require(f"{name} obtains raw Xbox pointers", code, "XBOX_PTR(edi)")

    # STOSB's memset repeats one byte correctly, but it too bypasses accessors.
    require("stosb uses byte fill", stosb, "memset((void*)XBOX_PTR(edi), (uint8_t)eax, ecx)")
    require("stosb has backward-DF path", stosb, "MEM8(edi - _i)")

    # Word/dword STOS must preserve the low 16/32-bit pattern per element.
    # Current generated code does that at the instruction level through MEM16/32,
    # but those lvalue macros are not endian-correct on a big-endian host.
    require("stosw stores 16-bit elements", stosw, "MEM16(edi + _i*_st) = LO16(eax)")
    require("stosd stores 32-bit elements", stosd, "MEM32(edi + _i*_st) = eax")
    require("stosw applies DF step", stosw, "RECOMP_DF_STEP(2)")
    require("stosd applies DF step", stosd, "RECOMP_DF_STEP(4)")

    print("KNOWN GAP: REP MOVS raw-pointer/memcpy paths bypass guest accessor routing.")
    print("KNOWN GAP: REP STOSB raw-pointer/memset path bypasses guest accessor routing.")
    print("KNOWN GAP: REP MOVSW/MOVSD overlap and REP STOSW/STOSD use legacy MEM16/32 lvalues.")
    print("No production source was changed.")


if __name__ == "__main__":
    main()
