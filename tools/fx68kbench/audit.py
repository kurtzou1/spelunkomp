# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
"""Run the synthetic 68k instruction-form corpus on the port's interpreter and compare with ISA expectations.

Builds a small C++ harness (forms_runner.cpp) against machine/m68k.cpp and machine/m68k_020.cpp into --build-dir,
generates the corpus images/states there, runs every case through the real M68K interpreter, and checks the final
registers, SR, stack, stopped flag, interrupt acknowledge and memory probes against the MC68000UM/ISA expectations
in tools/fx68kbench/corpus. Prints a final line 'forms: N cases, M differing' on stdout and exits 0 only when
M == 0 and N >= 20 (and any requested --fx68k reference check did not fail). No ROM, no game data and no network
are used; fx68k is an optional external reference only.
"""
import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import forms  # noqa: E402

FX68K_FILES = ["fx68k.sv", "fx68kAlu.sv", "uaddrPla.sv", "microrom.mem", "nanorom.mem"]
FX68K_BUILD_TIMEOUT = 900.0
FX68K_IRQ_STEPS = 80
FX68K_MASK_STEPS = 60
FX68K_MASK_INSTRUCTIONS = ["46C1", "46D0", "46E8,0000", "46F9,0002,0000", "44C1", "44D0", "40C1", "40D0"]
COMPILE_TIMEOUT = 120.0


def run_command(cmd, cwd=None, timeout=None, env=None):
    """Run a command without a shell and return (returncode, stdout, stderr); timeouts map to 124."""
    try:
        proc = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, timeout=timeout, env=env)
    except subprocess.TimeoutExpired:
        return 124, "", "timed out after %.1f s" % (timeout if timeout is not None else 0.0)
    except OSError as e:
        return 127, "", "could not run %r: %s" % (cmd[0] if cmd else "", e)
    return proc.returncode, proc.stdout or "", proc.stderr or ""


def compiler_command():
    raw = os.environ.get("CXX", "c++")
    parts = shlex.split(raw)
    if not parts:
        raise RuntimeError("CXX is empty")
    exe = shutil.which(parts[0])
    if exe is None and os.path.isfile(parts[0]):
        exe = parts[0]
    if exe is None:
        raise RuntimeError("no C++ compiler found (tried %r; set CXX)" % raw)
    parts[0] = os.path.abspath(exe)
    return parts


def compile_runner(build_dir):
    compiler = compiler_command()
    exe = os.path.join(build_dir, "forms_runner")
    sources = [
        os.path.join(HERE, "forms_runner.cpp"),
        os.path.join(ROOT, "machine", "m68k.cpp"),
        os.path.join(ROOT, "machine", "m68k_020.cpp"),
    ]
    for source in sources:
        if not os.path.isfile(source):
            raise RuntimeError("missing source file %s" % source)
    # (-iquote, not -I: the tracked repository-root file VERSION appears as `version`, which on case-insensitive
    # filesystems would shadow <version> for angle-bracket includes; -iquote keeps angle-bracket headers out of ROOT)
    cmd = compiler + ["-std=c++20", "-O2", "-iquote", ROOT] + sources + ["-o", exe]
    rc, out, err = run_command(cmd, cwd=build_dir, timeout=COMPILE_TIMEOUT)
    if rc != 0:
        sys.stderr.write(out)
        sys.stderr.write(err)
        raise RuntimeError("compiling forms_runner failed with exit code %d" % rc)
    return exe


def parse_runner_output(text):
    state = {}
    mem = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) == 3 and parts[0] == "mem":
            mem[int(parts[1], 16)] = parts[2].lower()
        elif len(parts) == 2:
            state[parts[0]] = parts[1]
    return state, mem


def compare_case(case, state, mem):
    diffs = []
    checks = case["expected"]["checks"]
    for name in ["pc", "sr", "otherSP"] + forms.REG_NAMES_D + forms.REG_NAMES_A:
        if name not in checks:
            continue
        raw = state.get(name)
        if raw is None:
            diffs.append("%s: missing from runner output" % name)
            continue
        mask = 0xFFFF if name == "sr" else (0xFFFFFF if name == "pc" else 0xFFFFFFFF)
        width = mask.bit_length() // 4
        actual = int(raw, 16) & mask
        want = checks[name] & mask
        if actual != want:
            diffs.append("%s: got 0x%0*x, expected 0x%0*x" % (name, width, actual, width, want))
    for name in ["supervisor", "stopped"]:
        if name not in checks:
            continue
        raw = state.get(name)
        if raw is None:
            diffs.append("%s: missing from runner output" % name)
            continue
        actual = int(raw, 10) != 0
        if actual != checks[name]:
            diffs.append("%s: got %s, expected %s" % (name, actual, checks[name]))
    for name in ["cycles", "irqAck", "irqAcks"]:
        if name not in checks:
            continue
        raw = state.get(name)
        if raw is None:
            diffs.append("%s: missing from runner output" % name)
            continue
        actual = int(raw, 10)
        if actual != checks[name]:
            diffs.append("%s: got %d, expected %d" % (name, actual, checks[name]))
    for addr, data in case["expected"]["mem"]:
        raw = mem.get(addr)
        if raw is None:
            diffs.append("mem[0x%04X]: missing probe" % addr)
        elif raw.lower() != data.hex():
            diffs.append("mem[0x%04X]: got %s, expected %s" % (addr, raw.lower(), data.hex()))
    return diffs


def _fx_checked(cmd, cwd, timeout, what, env=None):
    rc, out, err = run_command(cmd, cwd=cwd, timeout=timeout, env=env)
    if rc != 0:
        tail = "\n".join((out + err).splitlines()[-6:])
        raise RuntimeError("%s failed with exit code %d: %s" % (what, rc, tail))
    return out, err


def _fx_run_log(cmd, cwd, timeout, what, log_path, env=None):
    out, err = _fx_checked(cmd, cwd, timeout, what, env=env)
    with open(log_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(out)
    return out, err


def _fx_failed(note, summary=None, extra=None):
    print("audit: --fx68k: failed: %s" % note, file=sys.stderr)
    for line in summary or []:
        print("audit: --fx68k: %s" % line, file=sys.stderr)
    info = {"status": "failed", "reason": note}
    if summary is not None:
        info["summary"] = summary
    if extra:
        info.update(extra)
    return info


def run_fx68k(fx_dir, build_dir, timeout=30.0):
    """Optional external reference check. fx68k is not in this repository and is never fetched or needed by the
    default path: an absent directory/files/toolchain is reported explicitly and skipped. When the prerequisites are
    present, the reference check builds its own fxbench and pb binaries (pb linked with both machine/m68k.cpp and
    machine/m68k_020.cpp), runs the existing movem/irq_stack/mask images and compare.py, and makes any command
    failure, timeout or mismatch a failed result."""
    fx_abs = os.path.abspath(fx_dir)
    missing = [name for name in FX68K_FILES if not os.path.isfile(os.path.join(fx_abs, name))]
    if missing:
        note = "skipped: %s lacks %s (external reference is never fetched)" % (fx_dir, ", ".join(missing))
        print("audit: --fx68k: %s" % note, file=sys.stderr)
        return {"status": "skipped", "reason": note}
    verilator = shutil.which("verilator")
    if verilator is None:
        note = "skipped: verilator is not in PATH"
        print("audit: --fx68k: %s" % note, file=sys.stderr)
        return {"status": "skipped", "reason": note}
    verilator = os.path.abspath(verilator)
    try:
        compiler = compiler_command()
    except RuntimeError as e:
        return _fx_failed(str(e))
    support = {
        "tb_cpp": os.path.join(HERE, "tb.cpp"),
        "pb_cpp": os.path.join(HERE, "pb.cpp"),
        "movem_py": os.path.join(HERE, "movem.py"),
        "irq_py": os.path.join(HERE, "irq_stack.py"),
        "mask_py": os.path.join(HERE, "mask.py"),
        "compare_py": os.path.join(HERE, "compare.py"),
        "m68k_cpp": os.path.join(ROOT, "machine", "m68k.cpp"),
        "m68k020_cpp": os.path.join(ROOT, "machine", "m68k_020.cpp"),
    }
    absent = [path for path in support.values() if not os.path.isfile(path)]
    if absent:
        return _fx_failed("repository support file(s) missing: %s" % ", ".join(absent))
    out_dir = os.path.abspath(os.path.join(build_dir, "fx68kbench"))
    summary = []
    try:
        os.makedirs(out_dir, exist_ok=True)
        for name in ("microrom.mem", "nanorom.mem"):
            shutil.copyfile(os.path.join(fx_abs, name), os.path.join(out_dir, name))
    except OSError as e:
        return _fx_failed("cannot prepare %s: %s" % (out_dir, e))
    py = sys.executable or "python3"
    env = dict(os.environ)
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    print("audit: --fx68k: building external fx68k reference in %s" % out_dir, file=sys.stderr)
    fxbench = os.path.join(out_dir, "obj_dir", "fxbench")
    pb_exe = os.path.join(out_dir, "pb")
    build_timeout = max(FX68K_BUILD_TIMEOUT, timeout * 10.0)
    try:
        verilator_cmd = [
            verilator, "--cc", "--exe", "--build", "-j", "2", "-O3", "-Wno-fatal", "-Wno-lint", "-Wno-style",
            "--top-module", "fx68k",
            os.path.join(fx_abs, "fx68k.sv"),
            os.path.join(fx_abs, "fx68kAlu.sv"),
            os.path.join(fx_abs, "uaddrPla.sv"),
            support["tb_cpp"], "-o", "fxbench",
        ]
        _fx_checked(verilator_cmd, out_dir, build_timeout, "verilator fx68k build")
        if not os.path.isfile(fxbench):
            raise RuntimeError("verilator build did not produce obj_dir/fxbench")
        pb_cmd = compiler + [
            "-std=c++20", "-O2", "-iquote", ROOT, support["pb_cpp"], support["m68k_cpp"],
            support["m68k020_cpp"], "-o", pb_exe,
        ]
        _fx_checked(pb_cmd, out_dir, max(COMPILE_TIMEOUT, timeout * 10.0), "compiling pb.cpp")
        if not os.path.isfile(pb_exe):
            raise RuntimeError("pb build did not produce %s" % pb_exe)

        _fx_checked([py, "-B", support["movem_py"], "movem.img", "movem.cases"], out_dir, timeout, "movem.py", env=env)
        _fx_run_log([fxbench, "movem.img", "fx.mem"], out_dir, timeout, "fxbench movem", os.path.join(out_dir, "fx.log"))
        _fx_run_log([pb_exe, "movem.img", "pb.mem", "movem.cases"], out_dir, timeout, "pb movem", os.path.join(out_dir, "pb.log"))
        out, _ = _fx_checked(
            [py, "-B", support["compare_py"], "timing", "fx.log", "pb.log", "fx.mem", "pb.mem"],
            out_dir, timeout, "compare.py timing", env=env,
        )
        movem_match = re.search(
            r"movem:\s+(\d+)\s+forms,\s+(\d+)\s+with another time,\s+(\d+)\s+bytes of registers and memory differing",
            out,
        )
        if not movem_match:
            raise RuntimeError("compare.py timing produced no movem summary")
        movem_forms, movem_time_bad, movem_byte_bad = (int(x) for x in movem_match.groups())
        summary.append("movem: %d forms, %d with another time, %d bytes of registers and memory differing" %
                       (movem_forms, movem_time_bad, movem_byte_bad))

        _fx_checked([py, "-B", support["irq_py"], "irq.img"], out_dir, timeout, "irq_stack.py", env=env)
        irq_total = 0
        irq_same = 0
        irq_examples = []
        for k in range(FX68K_IRQ_STEPS + 1):
            _fx_run_log([fxbench, "irq.img", "fxi.mem", "0", str(k + 1)], out_dir, timeout, "fxbench irq",
                        os.path.join(out_dir, "fxi.log"))
            _fx_run_log([pb_exe, "irq.img", "pbi.mem", "-", "0", str(k)], out_dir, timeout, "pb irq",
                        os.path.join(out_dir, "pbi.log"))
            out, _ = _fx_checked(
                [py, "-B", support["compare_py"], "irq", "fxi.log", "pbi.log", "fxi.mem", "pbi.mem", str(k)],
                out_dir, timeout, "compare.py irq k=%d" % k, env=env,
            )
            line = out.strip().splitlines()[-1] if out.strip() else ""
            if not line:
                raise RuntimeError("compare.py irq produced no line for k=%d" % k)
            irq_total += 1
            if line.endswith(" same"):
                irq_same += 1
            elif len(irq_examples) < 5:
                irq_examples.append(line)
        summary.append("irq_stack: %d of %d rise times the same on both" % (irq_same, irq_total))

        mask_total = 0
        mask_same = 0
        mask_examples = []
        for sr in ("2700", "2000"):
            for ins in FX68K_MASK_INSTRUCTIONS:
                _fx_checked([py, "-B", support["mask_py"], "mask.img", sr, ins], out_dir, timeout, "mask.py", env=env)
                for k in range(FX68K_MASK_STEPS + 1):
                    _fx_run_log([fxbench, "mask.img", "fxi.mem", "0", str(k + 1)], out_dir, timeout, "fxbench mask",
                                os.path.join(out_dir, "fxi.log"))
                    _fx_run_log([pb_exe, "mask.img", "pbi.mem", "-", "0", str(k)], out_dir, timeout, "pb mask",
                                os.path.join(out_dir, "pbi.log"))
                    out, _ = _fx_checked(
                        [py, "-B", support["compare_py"], "irq", "fxi.log", "pbi.log", "fxi.mem", "pbi.mem", str(k)],
                        out_dir, timeout, "compare.py mask sr=%s ins=%s k=%d" % (sr, ins, k), env=env,
                    )
                    line = out.strip().splitlines()[-1] if out.strip() else ""
                    if not line:
                        raise RuntimeError("compare.py mask produced no line for sr=%s ins=%s k=%d" % (sr, ins, k))
                    mask_total += 1
                    if line.endswith(" same"):
                        mask_same += 1
                    elif len(mask_examples) < 5:
                        mask_examples.append("%s %s %s" % (sr, ins, line))
        summary.append("mask: %d of %d the same on both" % (mask_same, mask_total))
    except (RuntimeError, OSError) as e:
        return _fx_failed(str(e), summary=summary)

    problems = []
    if movem_time_bad or movem_byte_bad:
        problems.append("movem: %d timing and %d byte difference(s)" % (movem_time_bad, movem_byte_bad))
    if irq_same != irq_total:
        problems.append("irq_stack: %d of %d differ" % (irq_total - irq_same, irq_total))
    if mask_same != mask_total:
        problems.append("mask: %d of %d differ" % (mask_total - mask_same, mask_total))
    if problems:
        extra = {}
        if irq_examples:
            extra["irq_examples"] = irq_examples
        if mask_examples:
            extra["mask_examples"] = mask_examples
        return _fx_failed("; ".join(problems), summary=summary, extra=extra)
    for line in summary:
        print("audit: --fx68k: %s" % line, file=sys.stderr)
    return {"status": "ran", "exit": 0, "summary": summary}


def build_arg_parser():
    parser = argparse.ArgumentParser(
        prog="audit.py",
        description="Run the synthetic 68k instruction-form corpus (tools/fx68kbench/corpus) on the port's interpreter "
        "(machine/m68k.cpp, machine/m68k_020.cpp) through a small C++ harness and compare every result with "
        "MC68000UM/ISA expectations. Prints 'forms: N cases, M differing' on stdout and exits 0 only when M == 0 and "
        "N >= 20. No network access; fx68k is optional and never needed by the default path.",
        epilog="--build-dir DIR receives the compiled forms_runner, generated images/states and optional reference "
        "build (default: a fresh temporary directory, removed at exit). --out DIR receives forms_results.json. "
        "--fx68k DIR is an optional external reference check: it needs fx68k.sv, fx68kAlu.sv, uaddrPla.sv, "
        "microrom.mem and nanorom.mem in DIR plus verilator; audit.py builds its own fxbench and pb (linking "
        "machine/m68k.cpp and machine/m68k_020.cpp) and reuses movem.py, irq_stack.py, mask.py and compare.py. Any "
        "reference command failure, timeout or mismatch makes audit.py exit nonzero; when DIR or the toolchain is "
        "missing, that check is skipped with an explicit message and the interpreter/ISA audit still runs.")
    parser.add_argument("--build-dir", metavar="DIR", help="directory for forms_runner, generated images/states and optional fx68k build")
    parser.add_argument("--out", metavar="DIR", help="write forms_results.json into DIR")
    parser.add_argument("--fx68k", metavar="DIR", help="optional external fx68k RTL directory for the external reference check")
    parser.add_argument("--corpus", metavar="DIR", default=forms.DEFAULT_CORPUS, help="corpus directory (default: tools/fx68kbench/corpus)")
    parser.add_argument("--timeout", metavar="SECONDS", type=float, default=30.0, help="per-case forms_runner and per-command fx68k timeout in seconds (default 30)")
    return parser


def run_audit(args, build_dir):
    try:
        cases = forms.load_corpus(args.corpus)
    except forms.CorpusError as e:
        print("audit: corpus error: %s" % e, file=sys.stderr)
        return 2
    bundle_dir = os.path.join(build_dir, "bundle")
    try:
        forms.write_bundle(cases, bundle_dir)
    except OSError as e:
        print("audit: cannot write generated bundle: %s" % e, file=sys.stderr)
        return 2
    try:
        runner = compile_runner(build_dir)
    except RuntimeError as e:
        print("audit: %s" % e, file=sys.stderr)
        return 2
    results = []
    for case in cases:
        name = case["name"]
        image = os.path.join(bundle_dir, "images", name + ".img")
        state_file = os.path.join(bundle_dir, "states", name + ".in")
        diffs = []
        state = {}
        mem = {}
        try:
            proc = subprocess.run([runner, image, state_file], cwd=build_dir, capture_output=True, text=True,
                                  timeout=args.timeout)
        except subprocess.TimeoutExpired:
            diffs.append("runner timed out after %.1f s" % args.timeout)
        except OSError as e:
            diffs.append("runner failed to start: %s" % e)
        else:
            if proc.returncode != 0:
                tail = (proc.stdout + proc.stderr).strip()
                diffs.append("runner exited %d: %s" % (proc.returncode, tail[-400:]))
            else:
                state, mem = parse_runner_output(proc.stdout)
                diffs = compare_case(case, state, mem)
        results.append({
            "name": name,
            "category": case["category"],
            "cpu": case["cpu"],
            "source": case["source"],
            "ok": not diffs,
            "diffs": diffs,
            "actual": state,
            "mem": {"0x%04X" % addr: value for addr, value in sorted(mem.items())},
        })
        if diffs:
            print("DIFF %s: %s" % (name, "; ".join(diffs)), file=sys.stderr)
    fx68k_info = None
    if args.fx68k:
        fx68k_info = run_fx68k(args.fx68k, build_dir, timeout=args.timeout)
    total = len(cases)
    differing = sum(1 for r in results if not r["ok"])
    print("audit: %d of %d cases match the ISA expectations" % (total - differing, total), file=sys.stderr)
    if args.out:
        out_dir = os.path.abspath(args.out)
        try:
            os.makedirs(out_dir, exist_ok=True)
            summary = {
                "schema": 1,
                "case_count": total,
                "differing": differing,
                "passed": total - differing,
                "runner": "machine/m68k.cpp, machine/m68k_020.cpp",
                "fx68k": fx68k_info,
                "cases": results,
            }
            with open(os.path.join(out_dir, "forms_results.json"), "w", encoding="utf-8", newline="\n") as f:
                json.dump(summary, f, indent=2)
                f.write("\n")
        except OSError as e:
            print("audit: cannot write results to %s: %s" % (out_dir, e), file=sys.stderr)
            print("forms: %d cases, %d differing" % (total, differing))
            return 2
    print("forms: %d cases, %d differing" % (total, differing))
    fx_failed = fx68k_info is not None and fx68k_info.get("status") == "failed"
    return 0 if (differing == 0 and total >= 20 and not fx_failed) else 1


def main(argv=None):
    args = build_arg_parser().parse_args(argv)
    ephemeral = not args.build_dir
    build_dir = os.path.abspath(args.build_dir) if args.build_dir else tempfile.mkdtemp(prefix="fx68kbench-audit-")
    try:
        os.makedirs(build_dir, exist_ok=True)
    except OSError as e:
        print("audit: cannot create build dir %s: %s" % (build_dir, e), file=sys.stderr)
        return 2
    try:
        return run_audit(args, build_dir)
    finally:
        if ephemeral:
            shutil.rmtree(build_dir, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
