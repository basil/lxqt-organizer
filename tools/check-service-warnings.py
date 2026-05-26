#!/usr/bin/env python3
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SERVICES = ROOT / "src" / "services"
WARNING_RE = re.compile(r"\bqWarning\s*\(\s*\)")


def main():
    failures = []
    for path in sorted(SERVICES.rglob("*")):
        if path.suffix not in {".h", ".hpp", ".cpp", ".cc"}:
            continue
        for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            if WARNING_RE.search(line):
                failures.append(f"{path.relative_to(ROOT).as_posix()}:{line_number}: use qWarning(storageLog)")

    if failures:
        print("Service warning category check failed:", file=sys.stderr)
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1
    print("Service warning category check passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
