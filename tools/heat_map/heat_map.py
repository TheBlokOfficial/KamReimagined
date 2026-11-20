#!/usr/bin/env python3
"""Code heat map for KaM Reimagined: input for ordering a behaviour-preserving refactor.

Dev-only, never part of the game build. Needs Python 3.10+ and `lizard` (see requirements.txt):
    python -m pip install -r tools/heat_map/requirements.txt
    python tools/heat_map/heat_map.py --repo . --out build/heat-map

Computes over `src/` (third_party and tests excluded):
  1. Per function NLOC, cyclomatic complexity (CCN) and parameter count from lizard; top lists and per-file totals.
  2. Duplicate blocks from `lizard -Eduplicate`, with file:line locations.
  3. State-access matrix: for the data members of kr::sim::World, House and Unit, which .cpp files read and which
     write each member.
  4. Git churn per file (commits, changed lines; full history), co-change pairs (commits touching more than 30
     src files are ignored) and hotspot score = churn (commit count) x total CCN of the file.

State-access heuristic (a regex scan, not a parser; comments, strings and preprocessor lines are blanked first):
  - Members are the depth-1 data declarations of the struct/class body (functions, nested types, using/typedef/
    friend, static and constexpr members are skipped).
  - World members (`m_x`) are searched as the bare token in src/sim .cpp files; House and Unit members (`name`) as
    `.name` or `->name` in every src .cpp file that mentions the type name `House` / `Unit`.
  - Write = the access (after any `[..]`, `.field`, `->field` chain) is followed by `=` (not `==`), a compound
    assignment, `++`/`--`, or a mutating call (push_back, pop_back, emplace*, insert, erase, clear, resize, assign,
    swap, fill, reserve, remove*, add, set*, reset, release, merge, sort, ...); or it is preceded by `++`/`--`; or a
    non-const reference is bound to it (`T& r = x.member`). Everything else is a read.
  - Limits: matching is by name only, so a same-named member of another type (`.id`, `.type`, `.pos`, `m_tick` of
    another class) counts as an access; calls to a mutating method through a function (`foo(x.member)` taking a
    non-const reference parameter), member access inside headers (inline code), unqualified access inside the
    struct's own methods (House/Unit) and writes through aliases are not seen or are misclassified. Treat counts as
    an order-of-magnitude indicator.
Other limits: lizard parses C++ with its own tokenizer (templates, macros and lambdas can be mis-split); git churn
uses `--no-renames` (via code_metrics.git_log), so a rename counts as delete plus add and only files that still exist
are reported.
"""
from __future__ import annotations

import argparse
import csv
import re
import subprocess
import sys
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "agent_usage"))
from code_metrics import MAX_PAIR_FILES, git_log, md_table, strip_source, write_csv  # noqa: E402

TOP = 20
SRC_EXT = {".cpp", ".cc", ".hpp", ".h"}
TYPES = (("World", "world.hpp"), ("House", "house.hpp"), ("Unit", "unit.hpp"))
MUTATORS = ("push_back", "pop_back", "push_front", "pop_front", "emplace", "emplace_back", "emplace_front", "insert",
            "erase", "clear", "resize", "assign", "swap", "fill", "reserve", "remove", "remove_if", "add", "reset",
            "release", "merge", "sort", "append", "shrink_to_fit", "try_emplace", "insert_or_assign")
CHAIN_RE = re.compile(r"(?:\s*\[[^\[\]]*(?:\[[^\[\]]*\][^\[\]]*)*\]|\s*(?:\.|->)\s*\w+(?!\s*\())*")
WRITE_AFTER_RE = re.compile(r"\s*(?:=(?!=)|[-+*/%&|^]=|<<=|>>=|\+\+|--)")
MUTCALL_RE = re.compile(r"\s*(?:\.|->)\s*(?:" + "|".join(MUTATORS) + r")\s*\(")
REF_BIND_RE = re.compile(r"(?<![\w:])(\w[\w:<>,\s*]*?)\s*&\s*\w+\s*=\s*[\w.\->\[\]()*&:\s]*$")


# ---------------------------------------------------------------- source helpers

def read_clean(path: Path):
    return strip_source(path.read_text(encoding="utf-8", errors="replace"))[0]


def struct_members(clean: str, type_name: str):
    """Names of the depth-1 data members of `struct|class <type_name>`."""
    m = re.search(r"\b(?:struct|class)\s+" + type_name + r"\b[^;{]*\{", clean)
    if not m:
        return []
    start = m.end() - 1
    end = _match(clean, start)
    body = clean[start + 1:end]
    names, cur, i = [], "", 0
    while i < len(body):
        ch = body[i]
        if ch == "{" and cur.count("(") <= cur.count(")"):
            j = _match(body, i)
            if "(" in cur or re.match(r"\s*(template\s*<.*>\s*)?(struct|class|enum|union)\b", cur, re.S):
                cur = ""  # function body or nested type
            else:
                cur += "{}"  # brace initialiser
            i = j + 1
            continue
        if ch == ";":
            n = _decl_name(cur)
            if n:
                names.append(n)
            cur = ""
        else:
            cur += ch
        i += 1
    seen, out = set(), []
    for n in names:
        if n not in seen:
            seen.add(n)
            out.append(n)
    return out


def _match(text: str, i: int):
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return j
    return len(text) - 1


def _decl_name(stmt: str):
    s = re.sub(r"^\s*(?:(?:public|private|protected)\s*:\s*)+", "", stmt).strip()
    if not s or re.match(r"(using|typedef|friend|static_assert|template|enum|struct|class|union)\b", s):
        return None
    if re.search(r"\b(static|constexpr)\b", s):
        return None
    head = re.split(r"=|\{", s, maxsplit=1)[0]
    if "(" in head:  # function declaration
        return None
    head = re.sub(r"\[[^\]]*\]", " ", head).strip()
    m = re.search(r"(\w+)\s*$", head)
    return m.group(1) if m else None


def classify(clean: str, pos: int, end: int):
    """'W' or 'R' for the identifier occupying clean[pos:end]."""
    before = clean[max(0, pos - 3):pos].rstrip()
    line_start = clean.rfind("\n", 0, pos) + 1
    prefix = clean[line_start:pos]
    if before.endswith("++") or before.endswith("--"):
        return "W"
    m = CHAIN_RE.match(clean, end)
    tail = m.end() if m else end
    if WRITE_AFTER_RE.match(clean, tail) or MUTCALL_RE.match(clean, tail):
        return "W"
    # `->field` after a non-matching chain element, e.g. a call: not a write
    r = REF_BIND_RE.search(prefix)
    if r and "const" not in r.group(1):
        return "W"
    return "R"


# ---------------------------------------------------------------- lizard

def run_lizard(repo: Path, extra):
    cmd = [sys.executable, "-m", "lizard", "src", "-x", "*/third_party/*", *extra]
    res = subprocess.run(cmd, cwd=repo, capture_output=True, check=False)
    if res.returncode not in (0, 1) or not res.stdout:  # 1 = warnings present
        sys.exit(f"lizard failed ({res.returncode}): {res.stderr.decode(errors='replace')[:500]}")
    return res.stdout.decode("utf-8", errors="replace")


def lizard_functions(repo: Path):
    rows = []
    for rec in csv.reader(run_lizard(repo, ["--csv"]).splitlines()):
        if len(rec) < 11:
            continue
        nloc, ccn, _tok, param, length, _loc, path, name, _long, start, end = rec[:11]
        rows.append([path.replace("\\", "/"), name, int(start), int(end), int(nloc), int(ccn), int(param)])
    return rows


def lizard_duplicates(repo: Path):
    text = run_lizard(repo, ["-Eduplicate"])
    blocks, cur, inblock = [], None, False
    for line in text.splitlines():
        s = line.strip()
        if s.startswith("Duplicate block"):
            cur, inblock = [], True
        elif inblock and s.startswith("^^^"):
            if cur:
                blocks.append(cur)
            cur, inblock = None, False
        elif inblock:
            m = re.match(r"(.+):(\d+) ~ (\d+)$", s)
            if m:
                cur.append((m.group(1).replace("\\", "/"), int(m.group(2)), int(m.group(3))))
    rate = re.search(r"Total duplicate rate:\s*([\d.]+)%", text)
    return blocks, rate.group(1) if rate else "?"


# ---------------------------------------------------------------- sections

def section_functions(repo: Path, out: Path, md):
    rows = lizard_functions(repo)
    write_csv(out / "functions.csv", ["path", "function", "start", "end", "nloc", "ccn", "params"], rows)
    per_file = defaultdict(lambda: [0, 0, 0, 0])
    for p, _n, _s, _e, nloc, ccn, par in rows:
        a = per_file[p]
        a[0] += 1
        a[1] += nloc
        a[2] += ccn
        a[3] = max(a[3], ccn)
    frows = sorted(([p, *a] for p, a in per_file.items()), key=lambda r: -r[2])
    write_csv(out / "file_totals.csv", ["path", "functions", "nloc", "total_ccn", "max_ccn"], frows)
    md.append("## 1. Functions (lizard)\n")
    md.append(f"{len(rows)} functions in {len(per_file)} files; NLOC > 100: {sum(r[4] > 100 for r in rows)}, "
              f"CCN > 15: {sum(r[5] > 15 for r in rows)}, params > 5: {sum(r[6] > 5 for r in rows)}.\n")
    md.append(f"Top {TOP} functions by NLOC:\n")
    md.append(md_table(["function", "file:line", "NLOC", "CCN", "params"],
                       [[r[1], f"{r[0]}:{r[2]}", r[4], r[5], r[6]] for r in sorted(rows, key=lambda r: -r[4])[:TOP]]))
    md.append(f"\nTop {TOP} functions by CCN:\n")
    md.append(md_table(["function", "file:line", "CCN", "NLOC", "params"],
                       [[r[1], f"{r[0]}:{r[2]}", r[5], r[4], r[6]] for r in sorted(rows, key=lambda r: -r[5])[:TOP]]))
    md.append(f"\nTop {TOP} files by total NLOC:\n")
    md.append(md_table(["file", "functions", "NLOC", "total CCN", "max CCN"],
                       [[r[0], r[1], r[2], r[3], r[4]] for r in sorted(frows, key=lambda r: -r[2])[:TOP]]))
    md.append(f"\nTop {TOP} files by total CCN:\n")
    md.append(md_table(["file", "functions", "NLOC", "total CCN", "max CCN"], [r for r in frows[:TOP]]))
    return {r[0]: r[3] for r in frows}


def section_duplicates(repo: Path, out: Path, md):
    blocks, rate = lizard_duplicates(repo)
    rows = []
    for k, b in enumerate(blocks, 1):
        for p, s, e in b:
            rows.append([k, len(b), e - s + 1, p, s, e])
    write_csv(out / "duplicates.csv", ["block", "copies", "lines", "path", "start", "end"], rows)
    md.append("\n## 2. Duplicates (lizard -Eduplicate)\n")
    md.append(f"{len(blocks)} duplicate blocks; total duplicate rate {rate}%. Largest {TOP} by lines x copies:\n")
    top = sorted(blocks, key=lambda b: -(len(b) * (b[0][2] - b[0][1] + 1)))[:TOP]
    md.append(md_table(["lines", "copies", "locations"],
                       [[b[0][2] - b[0][1] + 1, len(b), "<br>".join(f"{p}:{s}-{e}" for p, s, e in b[:6])
                         + ("<br>..." if len(b) > 6 else "")] for b in top]))


def section_state(repo: Path, out: Path, md):
    inc = repo / "src" / "sim" / "include" / "kr" / "sim"
    cpps = sorted(p for p in (repo / "src").rglob("*") if p.suffix in (".cpp", ".cc") and "third_party" not in p.parts)
    cleans = {p.relative_to(repo).as_posix(): read_clean(p) for p in cpps}
    members = {}
    for tname, hdr in TYPES:
        members[tname] = struct_members(read_clean(inc / hdr), tname)
    access = defaultdict(lambda: defaultdict(lambda: [0, 0]))  # (type, member) -> file -> [reads, writes]
    for tname, names in members.items():
        for rel, clean in cleans.items():
            if tname == "World":
                if not rel.startswith("src/sim/"):
                    continue
                rx = {n: re.compile(r"(?<![\w.])" + re.escape(n) + r"\b|(?<=\.)" + re.escape(n) + r"\b")
                      for n in names}
            else:
                if not re.search(r"\b" + tname + r"\b", clean):
                    continue
                rx = {n: re.compile(r"(?:\.|->)\s*" + re.escape(n) + r"\b(?!\s*\()") for n in names}
            for n, r in rx.items():
                for m in r.finditer(clean):
                    start = m.start() if tname == "World" else m.end() - len(n)
                    kind = classify(clean, start, m.end())
                    access[(tname, n)][rel][1 if kind == "W" else 0] += 1
    files = sorted({f for d in access.values() for f in d})
    wide = []
    summ = []
    for tname, names in members.items():
        for n in names:
            d = access.get((tname, n), {})
            wide.append([tname, n] + [("R" if d[f][0] else "") + ("W" if d[f][1] else "") if f in d else ""
                                      for f in files])
            summ.append([tname, n, sum(1 for v in d.values() if v[0]), sum(1 for v in d.values() if v[1]),
                         len(d), sum(v[1] for v in d.values())])
    write_csv(out / "state_access_matrix.csv", ["type", "member"] + files, wide)
    write_csv(out / "state_access_members.csv",
              ["type", "member", "files_reading", "files_writing", "files_touching", "write_sites"], summ)
    per_file = defaultdict(lambda: defaultdict(set))
    for (tname, n), d in access.items():
        for f in d:
            per_file[f][tname].add(n)
    frows = sorted(([f, *(len(per_file[f][t]) for t, _ in TYPES), sum(len(s) for s in per_file[f].values()),
                     sum(1 for (t, n), d in access.items() if f in d and d[f][1])] for f in per_file),
                   key=lambda r: -r[4])
    write_csv(out / "state_access_files.csv", ["path", "world_members", "house_members", "unit_members",
                                               "members_touched", "members_written"], frows)
    md.append("\n## 3. State access (kr::sim World, House, Unit)\n")
    md.append("Heuristic regex scan (see script docstring); matrix in `state_access_matrix.csv`.\n")
    md.append(md_table(["type", "members", "touched by any .cpp", "written by any .cpp"],
                       [[t, len(members[t]), sum(1 for (tt, _n), d in access.items() if tt == t and d),
                         sum(1 for (tt, _n), d in access.items() if tt == t and any(v[1] for v in d.values()))]
                        for t, _ in TYPES]))
    md.append(f"\nTop {TOP} members written by the most files:\n")
    md.append(md_table(["member", "files writing", "files reading", "write sites"],
                       [[f"{r[0]}::{r[1]}", r[3], r[2], r[5]] for r in sorted(summ, key=lambda r: (-r[3], -r[5]))[:TOP]]))
    md.append(f"\nTop {TOP} files touching the most members:\n")
    md.append(md_table(["file", "World", "House", "Unit", "touched", "written"], [r for r in frows[:TOP]]))


def section_git(repo: Path, out: Path, md, ccn_by_file):
    md.append("\n## 4. Git (full history of src/)\n")
    churn = defaultdict(lambda: [0, 0])
    pairs = Counter()
    ncommits = 0
    for c in git_log(repo):
        fs = [x for x in c["files"] if x[0].startswith("src/") and Path(x[0]).suffix in SRC_EXT]
        if not fs:
            continue
        ncommits += 1
        for p, a, d in fs:
            churn[p][0] += 1
            churn[p][1] += a + d
        paths = sorted({x[0] for x in fs})
        if len(paths) <= MAX_PAIR_FILES:
            pairs.update(combinations(paths, 2))
    existing = {p for p in churn if (repo / p).is_file()}
    hrows = sorted(([p, churn[p][0], churn[p][1], ccn_by_file.get(p, 0), churn[p][0] * ccn_by_file.get(p, 0)]
                    for p in existing), key=lambda r: -r[4])
    write_csv(out / "churn_hotspots.csv", ["path", "commits", "lines_changed", "total_ccn", "hotspot_score"], hrows)
    prow = [[a, b, n] for (a, b), n in pairs.most_common() if a in existing and b in existing]
    write_csv(out / "cochange_pairs.csv", ["file_a", "file_b", "commits"], prow[:500])
    md.append(f"{ncommits} commits touch src/ code files; co-change ignores commits touching more than "
              f"{MAX_PAIR_FILES} files. Hotspot score = commits x total CCN (lizard).\n")
    md.append(f"Top {TOP} hotspots:\n")
    md.append(md_table(["file", "commits", "lines changed", "total CCN", "score"], hrows[:TOP]))
    md.append(f"\nTop {TOP} files by churn (commits):\n")
    md.append(md_table(["file", "commits", "lines changed"],
                       [[r[0], r[1], r[2]] for r in sorted(hrows, key=lambda r: (-r[1], -r[2]))[:TOP]]))
    md.append(f"\nTop {TOP} co-change pairs:\n")
    md.append(md_table(["file a", "file b", "commits"], prow[:TOP]))


def run(repo: Path, out: Path):
    out.mkdir(parents=True, exist_ok=True)
    md = [f"# Code heat map\n\nRepo `{repo.resolve()}`, `src/` only (no third_party, no tests). "
          "Heuristics and limits: see the docstring of `tools/heat_map/heat_map.py`.\n"]
    ccn = section_functions(repo, out, md)
    section_duplicates(repo, out, md)
    section_state(repo, out, md)
    section_git(repo, out, md, ccn)
    (out / "summary.md").write_text("\n".join(md) + "\n", encoding="utf-8")
    print(f"wrote {out}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=".")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    run(Path(a.repo), Path(a.out))


if __name__ == "__main__":
    sys.exit(main())
