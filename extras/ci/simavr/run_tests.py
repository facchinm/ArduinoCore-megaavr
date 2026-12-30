#!/usr/bin/env python3
"""Build the simavr test sketches with arduino-cli and run them in simavr.

Every directory in tests/ is a sketch using the ArduinoSimTest library
(libraries/ArduinoSimTest). Its output follows the Arduino_CoreTesting
conventions:

    using Arduino_Testing library
    Test "name" terminated: Success|Fail
    ARESULT "key" = "value"
    Execution Terminated

An optional tests/<name>/sim.json adds runner arguments:

    {
      "args":    ["-I", "200", "-i", "text\\n"],    # for every board
      "boards":  {"every": ["-p", "F5:A0"]},       # extra args per board id
      "skip":    ["every"],                        # board ids to skip
      "only":    ["every"],                        # or the only ones to run
      "timeout": 5                                 # simulated seconds
    }

Board ids and their simulated MCU are listed in BOARDS below; the FQBN is
"<vendor>:megaavr:<board>" so the core can be installed under any vendor name
(e.g. a sketchbook hardware/<vendor>/megaavr symlink pointing at this repo).

The simulator must support the ATmega4809: see runner/Makefile.

Exit status is non-zero if any build or test fails.
"""

import argparse
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent

# board id -> (fqbn suffix, simavr mcu, frequency, runner arguments)
BOARDS = {
    # Nano Every: Serial is USART3 (to the USB bridge)
    "every":    ("nona4809", "atmega4809", 16000000, ["-u", "3"]),
}
DEFAULT_BOARDS = ["every"]

TEST_RE = re.compile(r'^Test "(.*)" terminated: (Success|Fail)\s*$')
RESULT_RE = re.compile(r'^ARESULT "(.*)" = "(.*)"\s*$')
EXIT_NAMES = {0: "done", 1: "runner error", 2: "time limit", 3: "crashed"}


def build(cli, fqbn, sketch, build_path, extra):
    cmd = [cli, "compile", "--fqbn", fqbn, "--warnings", "all",
           "--libraries", str(HERE / "libraries"),
           "--build-path", str(build_path), str(sketch)] + extra
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       text=True)
    elf = build_path / (sketch.name + ".ino.elf")
    return p.returncode == 0 and elf.exists(), p.stdout, elf


def parse(output):
    tests, results = [], {}
    for line in output.splitlines():
        m = TEST_RE.match(line)
        if m:
            tests.append((m.group(1), m.group(2) == "Success"))
            continue
        m = RESULT_RE.match(line)
        if m:
            results[m.group(1)] = m.group(2)
    return {
        "started": "using Arduino_Testing library" in output,
        "finished": "Execution Terminated" in output,
        "tests": tests,
        "results": results,
    }


def run_one(args, board, sketch, cfg):
    suffix, mcu, freq, board_args = BOARDS[board]
    fqbn = f"{args.vendor}:megaavr:{suffix}"
    bdir = Path(args.build_root) / f"{board}-{sketch.name}"
    rec = {"board": board, "sketch": sketch.name, "ok": False}

    t0 = time.time()
    if args.prebuilt:
        elf = bdir / (sketch.name + ".ino.elf")
        ok, log = elf.exists(), f"{elf} not found (--prebuilt)"
    else:
        ok, log, elf = build(args.cli, fqbn, sketch, bdir, args.cli_arg)
    rec["build_time"] = round(time.time() - t0, 1)
    if not ok:
        rec.update(status="build failed", log=log)
        return rec
    if args.build_only:
        rec.update(ok=True, status="built")
        return rec

    cmd = [args.runner, "-m", mcu, "-f", str(freq),
                  "-t", str(cfg.get("timeout", args.timeout))]
    cmd += board_args
    cmd += cfg.get("args", []) + cfg.get("boards", {}).get(board, [])
    cmd.append(str(elf))
    t0 = time.time()
    p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        out, err = p.communicate(timeout=args.wall_timeout)
        out, err = out.decode("latin-1"), err.decode("latin-1")
        code = p.returncode
    except subprocess.TimeoutExpired:
        p.kill()
        out, err = p.communicate()
        out = out.decode("latin-1")
        err = err.decode("latin-1") + "wall clock timeout\n"
        code = -1
    rec["run_time"] = round(time.time() - t0, 1)

    res = parse(out)
    rec.update(res, output=out, stderr=err, exit=code)
    failed = [n for n, passed in res["tests"] if not passed]
    if code != 0:
        rec["status"] = f"simulator: {EXIT_NAMES.get(code, code)}"
    elif not res["started"]:
        rec["status"] = "no test output"
    elif not res["finished"]:
        rec["status"] = "did not finish"
    elif not res["tests"]:
        rec["status"] = "no tests ran"
    elif failed:
        rec["status"] = "failed: " + ", ".join(failed)
    else:
        rec["status"] = "passed"
        rec["ok"] = True
    return rec


def details(r):
    return r.get("log") or (r.get("output", "") + r.get("stderr", ""))


def summary_md(records):
    lines = ["## simavr hardware tests", "",
             "| Board | Sketch | Tests | Status |",
             "|---|---|---:|---|"]
    for r in records:
        tests = r.get("tests", [])
        passed = sum(1 for _, ok in tests if ok)
        icon = (":fast_forward:" if r.get("skipped") else
                ":white_check_mark:" if r["ok"] else ":x:")
        lines.append(f"| {r['board']} | {r['sketch']} | {passed}/{len(tests)} "
                     f"| {icon} {r['status']} |")
    for r in records:
        if r["ok"]:
            continue
        body = details(r)
        lines += ["", f"<details><summary>{r['board']} / {r['sketch']}: "
                  f"{r['status']}</summary>", "", "```",
                  body.strip()[-6000:], "```", "</details>"]
    return "\n".join(lines) + "\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--cli", default="arduino-cli")
    ap.add_argument("--cli-arg", action="append", default=[],
                    help="extra argument for 'arduino-cli compile'")
    ap.add_argument("--vendor", default="arduino",
                    help="vendor part of the FQBN (default: %(default)s)")
    ap.add_argument("--runner", default=str(HERE / "runner" / "arduino_sim"))
    ap.add_argument("--board", action="append", choices=sorted(BOARDS),
                    help="board id to test (repeatable, default: every)")
    ap.add_argument("--test", action="append",
                    help="test sketch name (repeatable, default: all)")
    ap.add_argument("--build-root", default="build-simavr")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--build-only", action="store_true",
                      help="only build the sketches into --build-root")
    mode.add_argument("--prebuilt", action="store_true",
                      help="run the ELFs already in --build-root (e.g. made with "
                      "--build-only on another machine or with another toolchain) "
                      "instead of building them")
    ap.add_argument("--timeout", type=float, default=10,
                    help="default simulated seconds per test")
    ap.add_argument("--wall-timeout", type=float, default=300)
    ap.add_argument("--json", help="write detailed results here")
    ap.add_argument("--summary", default=os.environ.get("GITHUB_STEP_SUMMARY"),
                    help="append a markdown summary here")
    ap.add_argument("-v", "--verbose", action="store_true",
                    help="print the simulated serial output of every test")
    args = ap.parse_args()

    sketches = sorted(p for p in (HERE / "tests").iterdir()
                      if (p / (p.name + ".ino")).exists())
    if args.test:
        sketches = [s for s in sketches if s.name in args.test]
        if len(sketches) != len(set(args.test)):
            ap.error("unknown test in --test")

    records = []
    for board in args.board or DEFAULT_BOARDS:
        for sketch in sketches:
            cfg_file = sketch / "sim.json"
            cfg = json.loads(cfg_file.read_text()) if cfg_file.exists() else {}
            if board in cfg.get("skip", []):
                continue
            if "only" in cfg and board not in cfg["only"]:
                continue
            r = run_one(args, board, sketch, cfg)
            records.append(r)
            tag = "SKIP" if r.get("skipped") else "PASS" if r["ok"] else "FAIL"
            print(f"[{tag}] {board:8} {sketch.name:24} {r['status']}", flush=True)
            if (args.verbose or not r["ok"]) and not r.get("skipped"):
                text = details(r)
                print("    " + text.strip().replace("\n", "\n    "), flush=True)

    if args.json:
        Path(args.json).write_text(json.dumps(records, indent=2))
    if args.summary:
        with open(args.summary, "a", encoding="utf-8") as f:
            f.write(summary_md(records))

    failed = [r for r in records if not r["ok"]]
    skipped = [r for r in records if r.get("skipped")]
    print(f"\n{len(records) - len(failed) - len(skipped)}/{len(records)} passed"
          + (f", {len(skipped)} skipped" if skipped else ""))
    return 1 if failed or not records else 0


if __name__ == "__main__":
    sys.exit(main())
