#!/usr/bin/env python3
"""Check that #include "X/..." in Source/MemoryRoom only points to earlier modules.

Module order comes from docs/design/one-system/ARCHITECTURE.md (Module map).
Known violations live in Tools/module_deps_baseline.txt ("from_file -> included_header").
Exit 1 on any violation not in the baseline; stale baseline lines are printed.
Run `python Tools/check_module_deps.py --write-baseline` to regenerate the baseline.
"""
import os
import re
import sys

ORDER = ["Shared", "Input", "Feedback", "Photos", "Layout", "Interaction", "Prints", "Rig",
         "Viewer", "Gallery", "Spaces", "Locomotion", "Menu", "Flow", "App"]
TESTS = "Tests"

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "Source", "MemoryRoom")
BASELINE = os.path.join(HERE, "module_deps_baseline.txt")
INCLUDE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)


def find_violations():
    found = set()
    for dirpath, _, names in os.walk(SRC):
        for name in names:
            if not name.endswith((".h", ".cpp")):
                continue
            path = os.path.join(dirpath, name)
            rel = os.path.relpath(path, SRC).replace("\\", "/")
            src_mod = rel.split("/")[0]
            if src_mod == TESTS or src_mod not in ORDER:
                continue
            with open(path, encoding="utf-8", errors="replace") as f:
                text = f.read()
            for inc in INCLUDE.findall(text):
                if "/" not in inc:
                    continue
                dst_mod = inc.split("/")[0]
                if dst_mod not in ORDER or dst_mod == src_mod:
                    continue
                if ORDER.index(dst_mod) >= ORDER.index(src_mod):
                    found.add(f"{rel} -> {inc}")
    return found


def main():
    found = find_violations()
    if "--write-baseline" in sys.argv:
        with open(BASELINE, "w", newline="\n") as f:
            f.write("".join(line + "\n" for line in sorted(found)))
        print(f"wrote {len(found)} baseline lines")
        return 0
    baseline = set()
    if os.path.exists(BASELINE):
        with open(BASELINE, encoding="utf-8") as f:
            baseline = {l.strip() for l in f if l.strip()}
    new = sorted(found - baseline)
    stale = sorted(baseline - found)
    for line in stale:
        print(f"stale baseline line (remove it): {line}")
    for line in new:
        print(f"NEW violation: {line}")
    if new:
        return 1
    print(f"ok: {len(found)} known violations, {len(stale)} stale")
    return 0


if __name__ == "__main__":
    sys.exit(main())
