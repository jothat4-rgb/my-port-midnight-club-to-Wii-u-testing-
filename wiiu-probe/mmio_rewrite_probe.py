#!/usr/bin/env python3
"""Focused diagnostics for the repository's current MMIO text rewriter.

This intentionally records both supported routing and known limitations.
It does not modify production code.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "xboxrecomp"))
from tools.recomp.mmio_rewrite import rewrite


def check(label, source, expected):
    actual = rewrite(source)
    if actual != expected:
        raise SystemExit(
            f"FAIL {label}:\n expected: {expected!r}\n actual:   {actual!r}"
        )
    print(f"PASS {label}")


def main():
    check(
        "ordinary scalar read routes to MMIO",
        "v = MEM32(address);",
        "v = MMIO_RD32(address);",
    )
    check(
        "signed read retains sign extension",
        "v = SMEM16(address);",
        "v = ((int16_t)MMIO_RD16(address));",
    )
    check(
        "byte store routes to MMIO",
        "MEM8(address) = value;",
        "MMIO_WR8(address, (value));",
    )
    check(
        "compound store becomes read-modify-write",
        "MEM32(address) |= bits;",
        "MMIO_WR32(address, MMIO_RD32(address) | (bits));",
    )
    check(
        "nested reads route recursively",
        "MEM32(MEM32(base) + offset) = MEM16(src);",
        "MMIO_WR32(MMIO_RD32(base) + offset, (MMIO_RD16(src)));",
    )

    # Known limitation: side-effecting lvalue addresses are evaluated twice
    # for compound writes, and twice across the read/write expression.
    got = rewrite("MEM32(next_address()) += 4;")
    if got.count("next_address()") != 2:
        raise SystemExit(
            "Unexpected MMIO address evaluation behavior: " + got
        )
    print("CONFIRMED LIMITATION: compound MMIO address expression is evaluated twice")

    # These accessors are not currently handled by the legacy MMIO pass.
    untouched = "f = MEMF(address); d = MEMD(address); q = SMEM64(address);"
    if rewrite(untouched) != untouched:
        raise SystemExit("Unexpected rewrite of unsupported accessor family")
    print("CONFIRMED LIMITATION: MEMF/MEMD/SMEM64 are not routed by this pass")

    print("MMIO rewrite diagnostics passed (known limitations are expected).")


if __name__ == "__main__":
    main()
