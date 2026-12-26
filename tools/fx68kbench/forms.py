# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
"""Synthetic 68k instruction-form corpus loader and image/state generator.

Reads tools/fx68kbench/corpus/*.json (invented from the MC68000 User's Manual and ISA rules; no game or emulator
data) and builds, for each case, a 64 KB big-endian memory image, the interpreter's initial state and the expected
metadata. Nothing is written unless --out DIR is given; when it is given, only that caller-chosen directory is
written (no implicit output location):
  forms.py                     validate the corpus and print its size
  forms.py --out DIR           write DIR/forms_manifest.json, DIR/images/<case>.img and DIR/states/<case>.in
"""
import argparse
import glob
import json
import os
import shutil
import sys

sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_CORPUS = os.path.join(HERE, "corpus")
START_PC = 0x400
HANDLER_BASE = 0x800
SUPERVISOR_STACK = 0x2F00
USER_STACK = 0x1F00
MEMORY_SIZE = 0x10000
VECTOR_COUNT = 64
RTE = 0x4E73
REG_NAMES_D = ["d%d" % i for i in range(8)]
REG_NAMES_A = ["a%d" % i for i in range(8)]
EXPECTED_KEYS = set(["pc", "sr", "otherSP", "supervisor", "stopped", "cycles", "irqAck", "irqAcks", "mem"] + REG_NAMES_D + REG_NAMES_A)
INITIAL_KEYS = set(["sr", "otherSP", "mem"] + REG_NAMES_D + REG_NAMES_A)


class CorpusError(Exception):
    """The corpus is not in the form forms.py and audit.py expect."""


def parse_int(value, what="value"):
    if isinstance(value, bool):
        raise CorpusError("%s: boolean where an integer was expected" % what)
    if isinstance(value, int):
        return value
    if not isinstance(value, str):
        raise CorpusError("%s: cannot read an integer from %r" % (what, value))
    text = value.strip()
    try:
        if text.lower().startswith("0x"):
            return int(text, 16)
        if text.startswith("$"):
            return int(text[1:], 16)
        return int(text, 10)
    except ValueError:
        raise CorpusError("%s: bad integer %r" % (what, value))


def parse_bytes(value, what="bytes"):
    if not isinstance(value, str):
        raise CorpusError("%s: hex string expected" % what)
    clean = "".join(value.split())
    if not clean or len(clean) % 2 or any(c not in "0123456789abcdefABCDEF" for c in clean):
        raise CorpusError("%s: bad hex bytes %r" % (what, value))
    return bytes.fromhex(clean)


def parse_mem(entries, name, what):
    if not isinstance(entries, list):
        raise CorpusError("%s: %s must be a list" % (name, what))
    out = []
    for n, entry in enumerate(entries):
        if not isinstance(entry, dict) or "addr" not in entry or "bytes" not in entry:
            raise CorpusError("%s: %s[%d] needs addr and bytes" % (name, what, n))
        addr = parse_int(entry["addr"], "%s %s[%d].addr" % (name, what, n))
        data = parse_bytes(entry["bytes"], "%s %s[%d].bytes" % (name, what, n))
        if not 0 <= addr < MEMORY_SIZE or addr + len(data) > MEMORY_SIZE:
            raise CorpusError("%s: %s[%d] at 0x%04X does not fit the 64 KB image" % (name, what, n, addr & 0xFFFF))
        out.append((addr, data))
    return out


def normalize_case(raw, where):
    if not isinstance(raw, dict):
        raise CorpusError("%s: case is not an object" % where)
    name = raw.get("name")
    if not isinstance(name, str) or not name:
        raise CorpusError("%s: case has no name" % where)
    if any(not (c.islower() or c.isdigit() or c == "_") for c in name):
        raise CorpusError("%s: case name %r must use only [a-z0-9_]" % (where, name))
    source = raw.get("source")
    if not isinstance(source, str) or not source.strip():
        raise CorpusError("%s: case %s has no source" % (where, name))
    expected_raw = raw.get("expected", raw.get("expect"))
    if not isinstance(expected_raw, dict) or not expected_raw:
        raise CorpusError("%s: case %s needs a non-empty expected object" % (where, name))
    cpu = raw.get("cpu", "68000")
    if cpu not in ("68000", "68020"):
        raise CorpusError("%s: case %s: cpu must be 68000 or 68020" % (where, name))
    code_raw = raw.get("code")
    if not isinstance(code_raw, list) or not code_raw:
        raise CorpusError("%s: case %s needs code words" % (where, name))
    code = []
    for n, word in enumerate(code_raw):
        value = parse_int(word, "%s code[%d]" % (name, n))
        if not 0 <= value <= 0xFFFF:
            raise CorpusError("%s: code[%d] is not a 16-bit word: %r" % (name, n, word))
        code.append(value)
    if START_PC + 2 * len(code) > HANDLER_BASE:
        raise CorpusError("%s: code runs into the exception handler area at 0x%X" % (name, HANDLER_BASE))
    steps = parse_int(raw.get("steps", 1), "%s steps" % name)
    if not 1 <= steps <= 64:
        raise CorpusError("%s: steps must be 1..64" % name)
    irq = parse_int(raw.get("irq", 0), "%s irq" % name)
    if not 0 <= irq <= 7:
        raise CorpusError("%s: irq must be 0..7" % name)
    irq_at_step = parse_int(raw.get("irq_at_step", 1), "%s irq_at_step" % name)
    if not 1 <= irq_at_step <= steps:
        raise CorpusError("%s: irq_at_step must be 1..steps (%d)" % (name, steps))
    initial_raw = raw.get("initial", {})
    if not isinstance(initial_raw, dict):
        raise CorpusError("%s: initial must be an object" % name)
    unknown = sorted(set(initial_raw) - INITIAL_KEYS)
    if unknown:
        raise CorpusError("%s: unknown initial key(s) %s" % (name, ", ".join(unknown)))
    d = [parse_int(initial_raw.get(n, 0), "%s initial.%s" % (name, n)) & 0xFFFFFFFF for n in REG_NAMES_D]
    a = []
    for i, n in enumerate(REG_NAMES_A):
        default = SUPERVISOR_STACK if i == 7 else 0
        a.append(parse_int(initial_raw.get(n, default), "%s initial.%s" % (name, n)) & 0xFFFFFFFF)
    init = {
        "sr": parse_int(initial_raw.get("sr", "0x2000"), "%s initial.sr" % name) & 0xFFFF,
        "d": d,
        "a": a,
        "otherSP": parse_int(initial_raw.get("otherSP", USER_STACK), "%s initial.otherSP" % name) & 0xFFFFFFFF,
        "mem": parse_mem(initial_raw.get("mem", []), name, "initial.mem"),
    }
    checks = {}
    expected_mem = []
    for key, value in expected_raw.items():
        if key not in EXPECTED_KEYS:
            raise CorpusError("%s: unknown expected key %r" % (name, key))
        if key == "mem":
            expected_mem = parse_mem(value, name, "expected.mem")
        elif key in ("supervisor", "stopped"):
            checks[key] = value if isinstance(value, bool) else bool(parse_int(value, "%s expected.%s" % (name, key)))
        elif key == "cycles":
            v = parse_int(value, "%s expected.cycles" % name)
            if v < 0:
                raise CorpusError("%s: expected.cycles must not be negative" % name)
            checks[key] = v
        elif key in ("irqAck", "irqAcks"):
            v = parse_int(value, "%s expected.%s" % (name, key))
            if v < 0 or (key == "irqAck" and v > 7):
                raise CorpusError("%s: expected.%s must be %s" % (name, key, "0..7" if key == "irqAck" else ">= 0"))
            checks[key] = v
        else:
            mask = 0xFFFF if key == "sr" else (0xFFFFFF if key == "pc" else 0xFFFFFFFF)
            checks[key] = parse_int(value, "%s expected.%s" % (name, key)) & mask
    return {
        "name": name,
        "category": str(raw.get("category", "")),
        "source": source.strip(),
        "cpu": cpu,
        "is020": cpu == "68020",
        "code": code,
        "steps": steps,
        "irq": irq,
        "irq_at_step": irq_at_step,
        "initial": init,
        "expected": {"checks": checks, "mem": expected_mem, "raw": expected_raw},
    }


def load_corpus(corpus_dir=None):
    directory = corpus_dir or DEFAULT_CORPUS
    paths = sorted(glob.glob(os.path.join(directory, "*.json")))
    if not paths:
        raise CorpusError("no corpus JSON files in %s" % directory)
    cases = []
    seen = set()
    for path in paths:
        try:
            with open(path, encoding="utf-8") as f:
                data = json.load(f)
        except Exception as e:
            raise CorpusError("%s: %s" % (os.path.basename(path), e))
        items = data.get("cases") if isinstance(data, dict) else data
        if not isinstance(items, list):
            raise CorpusError("%s: expected a list or an object with a cases list" % os.path.basename(path))
        for n, item in enumerate(items):
            case = normalize_case(item, "%s cases[%d]" % (os.path.basename(path), n))
            if case["name"] in seen:
                raise CorpusError("duplicate case name %s" % case["name"])
            seen.add(case["name"])
            cases.append(case)
    if not cases:
        raise CorpusError("corpus has no cases")
    return cases


def build_image(case):
    image = bytearray(MEMORY_SIZE)
    def put16(addr, value):
        image[addr] = (value >> 8) & 0xFF
        image[addr + 1] = value & 0xFF
    def put32(addr, value):
        put16(addr, (value >> 16) & 0xFFFF)
        put16(addr + 2, value & 0xFFFF)
    put32(0, SUPERVISOR_STACK)
    put32(4, START_PC)
    for vector in range(2, VECTOR_COUNT):
        handler = HANDLER_BASE + vector * 4
        put32(vector * 4, handler)
        put16(handler, RTE)
    for addr, data in case["initial"]["mem"]:
        image[addr:addr + len(data)] = data
    for n, word in enumerate(case["code"]):
        put16(START_PC + 2 * n, word)
    return bytes(image)


def build_state(case):
    init = case["initial"]
    lines = [
        "pc %08x" % START_PC,
        "sr %04x" % init["sr"],
    ]
    for i, value in enumerate(init["d"]):
        lines.append("d%d %08x" % (i, value))
    for i, value in enumerate(init["a"]):
        lines.append("a%d %08x" % (i, value))
    lines.append("otherSP %08x" % init["otherSP"])
    lines.append("is020 %x" % (1 if case["is020"] else 0))
    lines.append("steps %x" % case["steps"])
    lines.append("irq %x" % case["irq"])
    lines.append("irq_at_step %x" % case["irq_at_step"])
    for addr, data in case["expected"]["mem"]:
        lines.append("probe %08x %x" % (addr, len(data)))
    return "\n".join(lines) + "\n"


def write_bundle(cases, out_dir):
    out_dir = os.path.abspath(out_dir)
    image_dir = os.path.join(out_dir, "images")
    state_dir = os.path.join(out_dir, "states")
    for directory in (image_dir, state_dir):
        if os.path.isdir(directory):
            shutil.rmtree(directory)
        os.makedirs(directory, exist_ok=True)
    manifest_cases = []
    for case in cases:
        name = case["name"]
        image_rel = os.path.join("images", name + ".img")
        state_rel = os.path.join("states", name + ".in")
        with open(os.path.join(out_dir, image_rel), "wb") as f:
            f.write(build_image(case))
        with open(os.path.join(out_dir, state_rel), "w", encoding="ascii", newline="\n") as f:
            f.write(build_state(case))
        manifest_cases.append({
            "name": name,
            "category": case["category"],
            "cpu": case["cpu"],
            "source": case["source"],
            "code": ["0x%04x" % w for w in case["code"]],
            "steps": case["steps"],
            "irq": case["irq"],
            "irq_at_step": case["irq_at_step"],
            "image": image_rel,
            "state": state_rel,
            "probes": [{"addr": "0x%04x" % addr, "len": len(data)} for addr, data in case["expected"]["mem"]],
            "expected": case["expected"]["raw"],
        })
    manifest = {
        "schema": 1,
        "generator": "tools/fx68kbench/forms.py",
        "memory_size": MEMORY_SIZE,
        "start_pc": "0x%08x" % START_PC,
        "handler_base": "0x%08x" % HANDLER_BASE,
        "supervisor_stack": "0x%08x" % SUPERVISOR_STACK,
        "user_stack": "0x%08x" % USER_STACK,
        "case_count": len(cases),
        "cases": manifest_cases,
    }
    with open(os.path.join(out_dir, "forms_manifest.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")
    return manifest


def main(argv=None):
    parser = argparse.ArgumentParser(
        prog="forms.py",
        description="Load the synthetic 68k instruction-form corpus and generate, into --out DIR, each case's 64 KB memory image, initial interpreter state and expected metadata (forms_manifest.json). Nothing is written without --out; with --out DIR only that caller-chosen directory is written (the script has no implicit output location).")
    parser.add_argument("--out", metavar="DIR", help="write images/<case>.img, states/<case>.in and forms_manifest.json into DIR")
    parser.add_argument("--corpus", metavar="DIR", default=DEFAULT_CORPUS, help="corpus directory (default: tools/fx68kbench/corpus)")
    args = parser.parse_args(argv)
    try:
        cases = load_corpus(args.corpus)
        if args.out:
            manifest = write_bundle(cases, args.out)
            print("forms.py: generated %d cases in %s" % (manifest["case_count"], args.out), file=sys.stderr)
            print("forms.py: %d cases" % manifest["case_count"])
        else:
            print("forms.py: %d cases validated (no --out given, nothing written)" % len(cases), file=sys.stderr)
            print("forms.py: %d cases" % len(cases))
    except CorpusError as e:
        print("forms.py: error: %s" % e, file=sys.stderr)
        return 2
    except OSError as e:
        print("forms.py: error: %s" % e, file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
