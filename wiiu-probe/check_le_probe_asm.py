#!/usr/bin/env python3
"""
Check optimized PowerPC assembly generated from guest_memory_le_probe.c.

This is a compiler-output shape check, not a proof of complete runtime
correctness or Wii U hardware safety.
"""

from pathlib import Path
import re
import sys


VOLATILE_ASM = Path("build/wiiu-probe/guest_memory_le_probe_volatile.s")
NONVOLATILE_ASM = Path("build/wiiu-probe/guest_memory_le_probe_nonvolatile.s")


def fail(message):
    print(f"FAIL: {message}", file=sys.stderr)
    raise SystemExit(1)


def read_text(path):
    if not path.is_file():
        fail(f"assembly file not found: {path}")
    return path.read_text(encoding="utf-8", errors="replace")


def extract_function(assembly, name):
    """Extract a GCC function using its symbol label and .size directive."""
    lines = assembly.splitlines()
    symbol = re.compile(rf"^\s*{re.escape(name)}:\s*(?:[#;].*)?$")
    size = re.compile(rf"^\s*\.size\s+{re.escape(name)}\s*,")

    start = None
    for index, line in enumerate(lines):
        if symbol.match(line):
            start = index
            break

    if start is None:
        fail(f"function symbol not found: {name}")

    end = None
    for index in range(start + 1, len(lines)):
        if size.match(lines[index]):
            end = index
            break

    if end is None:
        for index in range(start + 1, len(lines)):
            if re.match(r"^\s*\.globl\s+", lines[index]):
                end = index
                break

    if end is None:
        end = len(lines)

    return lines[start:end + 1]


def instruction(line):
    """Return (mnemonic, operands) for a likely PowerPC instruction."""
    stripped = line.strip()
    if not stripped or stripped.startswith((".", "#", ";")):
        return None

    match = re.match(r"^([A-Za-z][A-Za-z0-9_.]*)\s*(.*)$", stripped)
    if not match:
        return None

    return match.group(1).lower(), match.group(2).strip()


def labels_in(lines):
    result = {}
    for index, line in enumerate(lines):
        match = re.match(r"^\s*(\.L[A-Za-z0-9_.$]+):", line)
        if match:
            result[match.group(1)] = index
    return result


def branch_target(operands):
    # PPC conditional branches may include a condition-register operand
    # before the label, e.g. "beq+ 0,.L2". The target is the final
    # local-label operand.
    matches = re.findall(r"(?<![A-Za-z0-9_])\.L[A-Za-z0-9_.$]+", operands)
    return matches[-1] if matches else None


def find_backward_branches(lines):
    """Return backward branches as (target_index, branch_index, mnemonic)."""
    labels = labels_in(lines)
    found = []

    for index, line in enumerate(lines):
        parsed = instruction(line)
        if parsed is None:
            continue

        mnemonic, operands = parsed
        if mnemonic != "b" and not re.fullmatch(r"b[a-z0-9.]+", mnemonic):
            continue

        target = branch_target(operands)
        if target is None or target not in labels:
            continue

        target_index = labels[target]
        if target_index < index:
            found.append((target_index, index, mnemonic))

    return found


def count_mnemonic(lines, mnemonic):
    return sum(
        1
        for line in lines
        if (parsed := instruction(line)) is not None and parsed[0] == mnemonic
    )


def check_poll_loop(path, expect_volatile):
    assembly = read_text(path)
    lines = extract_function(assembly, "probe_poll_loop")
    branches = find_backward_branches(lines)

    if not branches:
        fail(f"{path}: no backward loop branch found in probe_poll_loop")

    target_index, branch_index, branch_mnemonic = branches[-1]
    loop_lines = lines[target_index:branch_index]
    before_loop_lines = lines[:target_index]

    loop_lbz = count_mnemonic(loop_lines, "lbz")
    before_lbz = count_mnemonic(before_loop_lines, "lbz")

    if expect_volatile:
        if loop_lbz < 4:
            fail(
                f"{path}: expected at least 4 lbz instructions inside the "
                f"volatile polling loop; found {loop_lbz}"
            )

        print(
            f"PASS: volatile polling loop contains {loop_lbz} byte loads "
            f"before backward branch {branch_mnemonic}"
        )
    else:
        if loop_lbz != 0:
            fail(
                f"{path}: expected non-volatile loads to be hoisted "
                f"outside the loop; found {loop_lbz} lbz in loop body"
            )

        before_loads = sum(
            count_mnemonic(before_loop_lines, mnemonic)
            for mnemonic in ("lbz", "lwbrx", "lwz")
        )

        if before_loads < 1:
            fail(
                f"{path}: expected at least one hoisted memory load "
                f"before the loop; found none"
            )

        print(
            f"PASS: non-volatile polling has {before_loads} recognized "
            f"memory loads before the loop and no lbz in its loop body"
        )


def check_no_guest_pointer_fp_memory(path, function_name):
    """
    Permit FP loads/stores based on r1 (stack pointer), but reject those
    based on another register, which would indicate direct FP memory access
    through the guest-memory pointer in these probe functions.
    """
    assembly = read_text(path)
    lines = extract_function(assembly, function_name)

    fp_ops = {"lfs", "stfs", "lfd", "stfd"}
    found = []

    for line in lines:
        parsed = instruction(line)
        if parsed is None:
            continue

        mnemonic, operands = parsed
        if mnemonic not in fp_ops:
            continue

        address = re.search(
            r",\s*[-+]?(?:0x[0-9a-fA-F]+|\d+)\(((?:r)?\d+)\)",
            operands,
        )
        if address is None:
            fail(
                f"{path}: cannot identify base register for "
                f"{mnemonic} instruction: {line.strip()}"
            )

        base_register = address.group(1)
        found.append((mnemonic, base_register, line.strip()))

        if base_register not in ("1", "r1"):
            fail(
                f"{path}: {function_name} has {mnemonic} based on "
                f"{base_register}, not the aligned stack pointer: "
                f"{line.strip()}"
            )

    print(
        f"PASS: {function_name} has no FP memory access through a "
        f"non-stack base register ({len(found)} stack-based FP accesses)"
    )


def main():
    check_poll_loop(VOLATILE_ASM, expect_volatile=True)
    check_poll_loop(NONVOLATILE_ASM, expect_volatile=False)

    for path in (VOLATILE_ASM, NONVOLATILE_ASM):
        check_no_guest_pointer_fp_memory(path, "probe_unaligned_rw")
        check_no_guest_pointer_fp_memory(path, "probe_float_double_bits")

    print("All guest-memory PowerPC assembly checks passed.")


if __name__ == "__main__":
    main()
