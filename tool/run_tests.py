#!/usr/bin/env python3
"""Python port of tool/bin/test.dart for clox (no Dart needed).

Reads the annotations in each .lox test file:
  // expect: <stdout line>
  // expect runtime error: <message>      -> exit 70, stderr line 1 + "[line N]"
  // Error ...  /  // [line N] Error ...   -> exit 65, stderr "[line N] Error ..."

Usage:
  tool/run_tests.py                         # all tests in test/
  tool/run_tests.py test/variable test/assignment/undefined.lox
  tool/run_tests.py --split                 # run each test as `clox -c` then `clox -r`
  tool/run_tests.py --clox ./build/clox -v  # pick binary, show passes too
"""
import argparse
import os
import re
import subprocess
import sys

EXPECT_OUT = re.compile(r"// expect: ?(.*)")
EXPECT_ERR = re.compile(r"// (Error.*)")
ERR_LINE = re.compile(r"// \[((java|c) )?line (\d+)\] (Error.*)")
EXPECT_RT = re.compile(r"// expect runtime error: (.+)")
SYNTAX_ERR = re.compile(r"\[.*line (\d+)\] (Error.+)")
STACK = re.compile(r"\[line (\d+)\]")
NONTEST = re.compile(r"// nontest")

# Same skips as the "clox" suite in tool/bin/test.dart.
SKIP_DIRS = ("test/scanning", "test/expressions", "test/benchmark")


def parse(path):
    exp = {"out": [], "errors": set(), "rt": None, "rt_line": None, "code": 0}
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            if NONTEST.search(line):
                return None
            m = EXPECT_OUT.search(line)
            if m:
                exp["out"].append((n, m.group(1)))
                continue
            m = ERR_LINE.search(line)
            if m:
                if m.group(2) in (None, "c"):
                    exp["errors"].add(f"[{m.group(3)}] {m.group(4)}")
                    exp["code"] = 65
                continue
            m = EXPECT_ERR.search(line)
            if m:
                exp["errors"].add(f"[{n}] {m.group(1)}")
                exp["code"] = 65
                continue
            m = EXPECT_RT.search(line)
            if m:
                exp["rt"], exp["rt_line"], exp["code"] = m.group(1), n, 70
    return exp


def run(clox, path, split, timeout):
    if not split:
        return subprocess.run([clox, path], capture_output=True, text=True,
                              timeout=timeout)
    c = subprocess.run([clox, "-c", path], capture_output=True, text=True,
                       timeout=timeout)
    if c.returncode != 0:  # compile errors are reported by the -c stage
        return c
    r = subprocess.run([clox, "-r", path], capture_output=True, text=True,
                       timeout=timeout)
    r.stdout = c.stdout + r.stdout
    return r


def check(exp, res):
    fails = []
    out = res.stdout.splitlines()
    err = res.stderr.splitlines()

    if exp["rt"] is not None:
        if len(err) < 2:
            fails.append(f"Expected runtime error '{exp['rt']}' and got none.")
        else:
            if err[0] != exp["rt"]:
                fails.append(f"Expected runtime error '{exp['rt']}', got '{err[0]}'.")
            lines = [STACK.search(l) for l in err[1:]]
            lines = [m for m in lines if m]
            if not lines:
                fails.append("Expected stack trace, got: " + " | ".join(err[1:]))
            elif int(lines[0].group(1)) != exp["rt_line"]:
                fails.append(f"Runtime error on line {lines[0].group(1)}, "
                             f"expected line {exp['rt_line']}.")
    else:
        found = set()
        for l in err:
            m = SYNTAX_ERR.search(l)
            if m:
                e = f"[{m.group(1)}] {m.group(2)}"
                if e in exp["errors"]:
                    found.add(e)
                else:
                    fails.append(f"Unexpected error: {l}")
            elif l:
                fails.append(f"Unexpected stderr: {l}")
        for e in sorted(exp["errors"] - found):
            fails.append(f"Missing expected error: {e}")

    if res.returncode != exp["code"]:
        fails.append(f"Expected exit code {exp['code']}, got {res.returncode}.")

    for i, line in enumerate(out):
        if i >= len(exp["out"]):
            fails.append(f"Unexpected output '{line}'.")
        elif exp["out"][i][1] != line:
            n, want = exp["out"][i]
            fails.append(f"Expected '{want}' (line {n}), got '{line}'.")
    for n, want in exp["out"][len(out):]:
        fails.append(f"Missing expected output '{want}' (line {n}).")
    return fails


def collect(paths):
    for p in paths:
        if os.path.isfile(p):
            yield p
            continue
        for root, dirs, files in os.walk(p):
            dirs.sort()
            for f in sorted(files):
                full = os.path.join(root, f)
                if f.endswith(".lox") and not full.startswith(SKIP_DIRS):
                    yield full


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("paths", nargs="*", default=["test"])
    ap.add_argument("--clox", default="./clox")
    ap.add_argument("--split", action="store_true",
                    help="run as `clox -c file` then `clox -r file`")
    ap.add_argument("--timeout", type=float, default=10)
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()

    passed = failed = 0
    for path in collect(args.paths):
        exp = parse(path)
        if exp is None:
            continue
        try:
            fails = check(exp, run(args.clox, path, args.split, args.timeout))
        except subprocess.TimeoutExpired:
            fails = [f"Timed out after {args.timeout}s."]
        if fails:
            failed += 1
            print(f"FAIL {path}")
            for f in fails[:10]:
                print(f"     {f}")
            if len(fails) > 10:
                print(f"     ({len(fails) - 10} more...)")
        else:
            passed += 1
            if args.verbose:
                print(f"PASS {path}")
    print(f"\n{passed} passed, {failed} failed.")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
