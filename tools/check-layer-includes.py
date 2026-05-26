#!/usr/bin/env python3
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"')

RULES = {
    "domain": ["storage", "services", "coordinators", "panes", "shell", "ui"],
    "storage": ["services", "coordinators", "panes", "shell", "ui"],
    "services": ["panes", "shell", "ui/dialogs", "ui/widgets", "ui/messages"],
}


def source_files(layer):
    base = SRC / layer
    return sorted(
        path for path in base.rglob("*") if path.suffix in {".h", ".cpp", ".hpp", ".cc"}
    )


def include_map():
    result = {}
    for path in SRC.rglob("*"):
        if path.suffix not in {".h", ".hpp"}:
            continue
        rel = path.relative_to(SRC).as_posix()
        result.setdefault(path.name, set()).add(rel)
        result.setdefault(rel, set()).add(rel)
    return result


def forbidden_matches(include, forbidden_roots, known_includes):
    candidates = known_includes.get(include, set())
    candidates.add(include)
    return sorted(
        candidate
        for candidate in candidates
        for root in forbidden_roots
        if candidate == root or candidate.startswith(root + "/")
    )


def main():
    known_includes = include_map()
    failures = []
    for layer, forbidden_roots in RULES.items():
        for path in source_files(layer):
            rel_file = path.relative_to(ROOT).as_posix()
            for line_number, line in enumerate(
                path.read_text(encoding="utf-8").splitlines(), 1
            ):
                match = INCLUDE_RE.match(line)
                if not match:
                    continue
                include = match.group(1)
                matches = forbidden_matches(include, forbidden_roots, known_includes)
                if matches:
                    failures.append(
                        f"{rel_file}:{line_number}: forbidden include {include!r} resolves to {matches[0]!r}"
                    )

    if failures:
        print("Layer include check failed:", file=sys.stderr)
        for failure in failures:
            print(failure, file=sys.stderr)
        return 1
    print("Layer include check passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
