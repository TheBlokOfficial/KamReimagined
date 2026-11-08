#!/usr/bin/env python3
"""Code modularity and agent-context-cost metrics for the KaM Reimagined repo.

Python stdlib only. Usage:
    python tools/agent_usage/code_metrics.py --repo . --out <dir>
    python tools/agent_usage/code_metrics.py --self-check

Everything here is heuristic (no real C++ parser); see the limits listed in summary.md.
"""
from __future__ import annotations

import argparse
import bisect
import csv
import re
import statistics
import subprocess
import sys
import time
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path

CODE_EXT = {".cpp", ".cc", ".hpp", ".h"}
CONTROL_KW = {"if", "for", "while", "switch", "catch", "else", "do", "try", "return", "sizeof", "alignas",
              "static_assert", "using", "typedef", "friend", "delete", "throw", "co_return", "decltype"}
MAX_PAIR_FILES = 30  # commits touching more src files are skipped for co-change pairs (bulk edits)


# ---------------------------------------------------------------- lexing

def strip_source(text: str):
    """Return (clean_text, has_code[], has_comment[]) per line.

    Comments and string/char contents become spaces (newlines kept); preprocessor lines are blanked.
    """
    n = len(text)
    out = []
    nlines = text.count("\n") + 1
    has_code = [False] * nlines
    has_comment = [False] * nlines
    line = 0
    i = 0
    while i < n:
        c = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if c == "\n":
            out.append("\n")
            line += 1
            i += 1
        elif c == "/" and nxt == "/":
            while i < n and text[i] != "\n":
                if not text[i].isspace():
                    has_comment[line] = True
                out.append(" ")
                i += 1
        elif c == "/" and nxt == "*":
            out.append("  ")
            has_comment[line] = True
            i += 2
            while i < n and not (text[i] == "*" and i + 1 < n and text[i + 1] == "/"):
                if text[i] == "\n":
                    out.append("\n")
                    line += 1
                else:
                    if not text[i].isspace():
                        has_comment[line] = True
                    out.append(" ")
                i += 1
            out.append("  ")
            i += 2
        elif c == '"' and i > 0 and text[i - 1] == "R" and not (i > 1 and text[i - 2].isalnum()):
            m = re.match(r'"([^(\s]{0,16})\(', text[i:])
            has_code[line] = True
            if not m:
                out.append(c)
                i += 1
                continue
            end = text.find(")" + m.group(1) + '"', i)
            end = n if end < 0 else end + len(m.group(1)) + 2
            out.append('"')
            for ch in text[i + 1:end - 1]:
                if ch == "\n":
                    out.append("\n")
                    line += 1
                else:
                    out.append(" ")
            out.append('"')
            i = end
        elif c == '"' or (c == "'" and not (i > 0 and text[i - 1].isalnum())):
            has_code[line] = True
            out.append(c)
            i += 1
            while i < n and text[i] != c and text[i] != "\n":
                if text[i] == "\\" and i + 1 < n and text[i + 1] != "\n":
                    out.append("  ")
                    i += 2
                    continue
                out.append(" ")
                i += 1
            if i < n and text[i] == c:
                out.append(c)
                i += 1
        else:
            if not c.isspace():
                has_code[line] = True
            out.append(c)
            i += 1
    clean_lines = "".join(out).split("\n")
    cont = False
    for k, ln in enumerate(clean_lines):
        if cont or ln.lstrip().startswith("#"):
            cont = ln.rstrip().endswith("\\")
            clean_lines[k] = " " * len(ln)
    return "\n".join(clean_lines), has_code, has_comment


def count_lines(has_code, has_comment, text):
    """(code, comment, blank, total)."""
    total = text.count("\n") + (1 if text and not text.endswith("\n") else 0)
    code = comment = 0
    for k in range(total):
        if has_code[k]:
            code += 1
        elif has_comment[k]:
            comment += 1
    return code, comment, total - code - comment, total


# ---------------------------------------------------------------- declaration scanner

@dataclass
class Decl:
    kind: str       # class | struct | enum | function
    name: str
    start: int      # 0-based first line of the declaration (incl. template line)
    end: int        # 0-based last line
    visible: bool   # public API position (public section, not detail/anonymous namespace)
    body: bool
    head: str = ""


@dataclass
class Cont:
    kind: str       # ns | class | struct
    vis: bool
    access_public: bool


LABEL_RE = re.compile(r"^\s*(public|private|protected)\s*:(?!:)")
TAIL_RE = re.compile(
    r"\)\s*(?:(?:const|noexcept(?:\s*\([^)]*\))?|override|final|volatile|mutable|constexpr|&&?|->[^;{}]*|"
    r"requires[^;{}]*|\[\[[^\]]*\]\])\s*)*$")
CTOR_INIT_RE = re.compile(r"\)\s*(?:noexcept\s*)?:(?!:)")
NAME_RE = re.compile(r"(operator\s*(?:\(\s*\)|[^\s\w(]+)|~?[\w:]+)\s*$")


def match_brace(buf, i):
    depth = 0
    for j in range(i, len(buf)):
        ch = buf[j]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return j
    return len(buf) - 1


def func_name(rest: str):
    """Name of a function-like head, or None."""
    r = rest.strip()
    if "(" not in r:
        return None
    first = re.match(r"[\w~]+", r)
    if first and first.group(0) in CONTROL_KW:
        return None
    depth = 0
    idx = -1
    for k, ch in enumerate(r):
        if ch == "<":
            depth += 1
        elif ch == ">" and not (k and r[k - 1] == "-"):
            depth = max(0, depth - 1)
        elif ch == "(" and depth == 0:
            idx = k
            break
    if idx < 0:
        return None
    prefix = r[:idx]
    if prefix.rstrip().endswith("operator") and r[idx:idx + 2].replace(" ", "") == "()":
        prefix = prefix.rstrip() + "()"
    if "=" in prefix and "operator" not in prefix:
        return None
    m = NAME_RE.search(prefix)
    if not m or m.group(1) in CONTROL_KW:
        return None
    return m.group(1)


def scan_decls(clean: str):
    nl = [k for k, ch in enumerate(clean) if ch == "\n"]
    line_of = lambda p: bisect.bisect_left(nl, p)  # noqa: E731
    buf = list(clean)
    n = len(buf)
    stack = [Cont("ns", True, True)]
    decls: list[Decl] = []
    head_start = 0
    i = 0

    def visible():
        top = stack[-1]
        return top.vis and (top.kind == "ns" or top.access_public)

    def take_head(end_pos):
        text = "".join(buf[head_start:end_pos])
        off = 0
        while True:
            m = LABEL_RE.match(text[off:])
            if not m:
                break
            if stack[-1].kind != "ns":
                stack[-1].access_public = m.group(1) == "public"
            off += m.end()
        rest = text[off:]
        lead = len(rest) - len(rest.lstrip())
        return rest, line_of(head_start + off + lead)

    while i < n:
        ch = buf[i]
        if ch == ";":
            rest, sline = take_head(i)
            if rest.strip() and not re.search(r"=\s*(default|delete)\s*$", rest):
                name = func_name(rest)
                if name:
                    decls.append(Decl("function", name, sline, line_of(i), visible(), False, rest.strip()))
            head_start = i + 1
        elif ch == "{":
            rest, sline = take_head(i)
            r = rest.strip()
            if re.match(r"(inline\s+)?namespace\b", r):
                nm = r.split("namespace", 1)[1].strip()
                stack.append(Cont("ns", visible() and bool(nm) and nm.split("::")[-1] not in ("detail", "internal"),
                                  True))
                head_start = i + 1
            elif "(" not in r and re.match(r"(template\s*<.*>\s*)?(class|struct|union)\b", r, re.S):
                kw = re.search(r"\b(class|struct|union)\b\s*(?:\[\[[^\]]*\]\]\s*)?(\w+)?", r)
                decls.append(Decl("struct" if kw.group(1) != "class" else "class", kw.group(2) or "",
                                  sline, line_of(match_brace(buf, i)), visible(), True, r))
                stack.append(Cont("class" if kw.group(1) == "class" else "struct", visible(),
                                  kw.group(1) != "class"))
                head_start = i + 1
            elif "(" not in r and re.match(r"(template\s*<.*>\s*)?enum\b", r, re.S):
                j = match_brace(buf, i)
                nm = re.search(r"enum\s+(?:class\s+|struct\s+)?(\w+)", r)
                decls.append(Decl("enum", nm.group(1) if nm else "", sline, line_of(j), visible(), True, r))
                i = j
                head_start = j + 1
            else:
                name = func_name(r)
                is_fn = name is not None and (TAIL_RE.search(r) or (CTOR_INIT_RE.search(r) and r.endswith(")")))
                j = match_brace(buf, i)
                if is_fn:
                    decls.append(Decl("function", name, sline, line_of(j), visible(), True, r))
                    i = j
                    head_start = j + 1
                else:
                    for k in range(i + 1, j):
                        if buf[k] != "\n":
                            buf[k] = " "
                    i = j
        elif ch == "}":
            if len(stack) > 1:
                stack.pop()
            head_start = i + 1
        i += 1
    return decls


def doc_coverage(decls, has_comment, has_code):
    """(documented, total) over public declarations of a header."""
    doc = tot = 0
    for d in decls:
        if not d.visible or d.kind == "function" and d.name in ("", None):
            continue
        tot += 1
        prev = d.start - 1
        ok = prev >= 0 and has_comment[prev] and not has_code[prev]
        ok = ok or has_comment[d.start] or has_comment[min(d.end, d.start + 3)] and d.kind == "function" and not d.body
        doc += 1 if ok else 0
    return doc, tot


# ---------------------------------------------------------------- repo model

@dataclass
class SrcFile:
    path: str            # posix, relative to repo
    module: str
    cat: str             # public | impl | test
    is_header: bool
    code: int = 0
    comment: int = 0
    blank: int = 0
    total: int = 0
    includes_raw: tuple = ()
    includes: tuple = ()  # resolved project files
    decls: tuple = ()
    doc_documented: int = 0
    doc_total: int = 0


def load_repo(repo: Path):
    src = repo / "src"
    modules = sorted(p.name for p in src.iterdir() if p.is_dir())
    files: dict[str, SrcFile] = {}
    for base in ("src", "tests"):
        root = repo / base
        if not root.is_dir():
            continue
        for p in sorted(root.rglob("*")):
            if not p.is_file() or p.suffix not in CODE_EXT:
                continue
            rel = p.relative_to(repo).as_posix()
            parts = rel.split("/")
            module = parts[1] if parts[1] in modules else "(other)"
            if base == "tests":
                cat = "test"
            elif len(parts) > 3 and parts[2] == "include":
                cat = "public"
            else:
                cat = "impl"
            text = p.read_text(encoding="utf-8", errors="replace")
            clean, hc, hm = strip_source(text)
            f = SrcFile(rel, module, cat, p.suffix in (".hpp", ".h"))
            f.code, f.comment, f.blank, f.total = count_lines(hc, hm, text)
            raw_lines = text.split("\n")
            incs = []
            for k, rl in enumerate(raw_lines):
                m = re.match(r'\s*#\s*include\s*[<"]([^>"]+)[>"]', rl)
                if m and not hc_is_comment(hc, hm, k):
                    incs.append(m.group(1))
            f.includes_raw = tuple(incs)
            if f.is_header or p.suffix in (".cpp", ".cc"):
                f.decls = tuple(scan_decls(clean))
            if f.cat == "public":
                f.doc_documented, f.doc_total = doc_coverage(f.decls, hm, hc)
            files[rel] = f
    for f in files.values():
        res = []
        for inc in f.includes_raw:
            r = resolve_include(f, inc, files)
            if r and r != f.path and r not in res:
                res.append(r)
        f.includes = tuple(res)
    return modules, files


def hc_is_comment(hc, hm, k):
    return not hc[k] and hm[k]


def resolve_include(f: SrcFile, inc: str, files):
    parts = f.path.split("/")
    cands = []
    if inc.startswith("kr/"):
        mod = inc.split("/")[1]
        cands.append(f"src/{mod}/include/{inc}")
    cands.append("/".join(parts[:-1] + [inc]))
    if parts[0] == "src":
        cands.append(f"src/{parts[1]}/src/{inc}")
        cands.append(f"src/{parts[1]}/include/{inc}")
    else:
        cands.append(f"tests/{inc}")
    for c in cands:
        c = normalize(c)
        if c in files:
            return c
    return None


def normalize(path: str):
    out = []
    for seg in path.split("/"):
        if seg == "..":
            if out:
                out.pop()
        elif seg and seg != ".":
            out.append(seg)
    return "/".join(out)


# ---------------------------------------------------------------- helpers

def pct(vals, q):
    if not vals:
        return 0
    s = sorted(vals)
    return s[min(len(s) - 1, int(round(q * (len(s) - 1))))]


def write_csv(path: Path, header, rows):
    with path.open("w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        w.writerow(header)
        w.writerows(rows)


def md_table(header, rows):
    out = ["| " + " | ".join(header) + " |", "|" + "|".join("---" for _ in header) + "|"]
    for r in rows:
        out.append("| " + " | ".join(str(x) for x in r) + " |")
    return "\n".join(out)


# ---------------------------------------------------------------- metrics

def m_sizes(modules, files, out: Path, md):
    rows = []
    agg = defaultdict(lambda: defaultdict(int))
    for f in files.values():
        a = agg[(f.module, f.cat)]
        a["files"] += 1
        a["code"] += f.code
        a["comment"] += f.comment
        a["blank"] += f.blank
        a["total"] += f.total
    for (mod, cat), a in sorted(agg.items()):
        rows.append([mod, cat, a["files"], a["code"], a["comment"], a["blank"], a["total"]])
    write_csv(out / "module_sizes.csv", ["module", "category", "files", "code", "comment", "blank", "total"], rows)
    md.append("## 1. Module sizes (files / total lines; code/comment/blank in CSV)\n")
    trows = []
    for mod in modules + ["(other)"]:
        cells = []
        for cat in ("public", "impl", "test"):
            a = agg.get((mod, cat))
            cells.append(f"{a['files']} / {a['total']}" if a else "-")
        if any(c != "-" for c in cells):
            trows.append([mod] + cells)
    md.append(md_table(["module", "public headers", "impl", "tests"], trows))
    md.append("\nLargest files per module (src only, total lines):\n")
    lrows = []
    for mod in modules:
        top = sorted((f for f in files.values() if f.module == mod and f.cat != "test"),
                     key=lambda f: -f.total)[:3]
        lrows.append([mod, ", ".join(f"{Path(f.path).name} {f.total}" for f in top)])
    md.append(md_table(["module", "top 3"], lrows))


def m_files(modules, files, out: Path, md):
    fan_in = Counter()
    fan_in_t = Counter()
    for f in files.values():
        for i in f.includes:
            fan_in[i] += 1
            if f.cat == "test":
                fan_in_t[i] += 1
    rows = []
    for f in sorted(files.values(), key=lambda f: f.path):
        cr = f.comment / (f.code + f.comment) if f.code + f.comment else 0
        docr = f.doc_documented / f.doc_total if f.doc_total else ""
        rows.append([f.path, f.module, f.cat, f.code, f.comment, f.blank, f.total, f"{cr:.3f}", len(f.includes),
                     fan_in[f.path], fan_in_t[f.path], f.doc_documented if f.cat == "public" else "",
                     f.doc_total if f.cat == "public" else "", f"{docr:.3f}" if docr != "" else ""])
    write_csv(out / "files.csv",
              ["path", "module", "category", "code", "comment", "blank", "total", "comment_ratio", "fan_out",
               "fan_in", "fan_in_tests", "decls_documented", "decls_total", "doc_ratio"], rows)
    md.append("\n## 2. Fan-in / fan-out\n")
    hdr = sorted((f for f in files.values() if f.is_header and f.cat != "test"), key=lambda f: -fan_in[f.path])[:10]
    md.append("Top 10 headers by fan-in (files including them, incl. tests):\n")
    md.append(md_table(["header", "fan-in", "fan-out", "lines"],
                       [[f.path, fan_in[f.path], len(f.includes), f.total] for f in hdr]))
    mrows = []
    for mod in modules:
        fs = [f for f in files.values() if f.module == mod and f.cat != "test"]
        fo = [len(f.includes) for f in fs]
        mrows.append([mod, len(fs), f"{statistics.mean(fo):.1f}" if fo else 0, max(fo) if fo else 0])
    md.append("\nFan-out per module (project includes per src file):\n")
    md.append(md_table(["module", "files", "mean", "max"], mrows))
    return fan_in


def closure(files, start):
    seen = set()
    stack = list(files[start].includes)
    while stack:
        p = stack.pop()
        if p in seen or p == start:
            continue
        seen.add(p)
        stack.extend(files[p].includes)
    return seen


def m_context(modules, files, out: Path, md):
    rows = []
    for f in files.values():
        if f.cat == "test" or f.is_header:
            continue
        cl = closure(files, f.path)
        lines = sum(files[p].total for p in cl)
        own = [p for p in cl if files[p].module == f.module]
        rows.append([f.path, f.module, f.total, len(cl), lines, len(own), sum(files[p].total for p in own),
                     len(cl) - len(own), lines - sum(files[p].total for p in own), f.total + lines])
    rows.sort(key=lambda r: -r[9])
    write_csv(out / "context_cost.csv",
              ["cpp", "module", "own_lines", "closure_files", "closure_lines", "same_module_files",
               "same_module_lines", "other_module_files", "other_module_lines", "own_plus_closure_lines"], rows)
    md.append("\n## 3. Context cost (transitive project-header closure of each src .cpp)\n")
    drows = []
    for mod in modules:
        rs = [r for r in rows if r[1] == mod]
        if not rs:
            continue
        cf = [r[3] for r in rs]
        cl = [r[4] for r in rs]
        drows.append([mod, len(rs), f"{statistics.mean(cf):.1f}", int(statistics.median(cl)),
                      int(statistics.mean(cl)), pct(cl, 0.9), max(cl),
                      f"{statistics.mean(r[8] for r in rs):.0f}"])
    write_csv(out / "context_cost_by_module.csv",
              ["module", "cpp_files", "mean_closure_files", "median_closure_lines", "mean_closure_lines",
               "p90_closure_lines", "max_closure_lines", "mean_other_module_lines"], drows)
    md.append(md_table(["module", ".cpp", "mean files", "median lines", "mean lines", "p90 lines", "max lines",
                        "mean lines from other modules"], drows))
    md.append("\nTop 20 .cpp by closure lines (own file lines excluded):\n")
    md.append(md_table(["cpp", "own", "closure files", "closure lines", "other-module lines"],
                       [[r[0], r[2], r[3], r[4], r[8]] for r in rows[:20]]))
    allc = [r[4] for r in rows]
    md.append(f"\nAll {len(rows)} src .cpp: median closure {int(statistics.median(allc))} lines, "
              f"p90 {pct(allc, 0.9)}, max {max(allc)}.")


def m_distribution(modules, files, out: Path, md):
    md.append("\n## 4. Size distribution\n")
    srcs = [f for f in files.values() if f.cat != "test"]
    trows = [[f"> {t} lines", sum(1 for f in srcs if f.total > t), sum(1 for f in files.values() if f.cat == "test" and f.total > t)]
             for t in (300, 600, 1000)]
    md.append(md_table(["files", "src", "tests"], trows))
    frows = []
    for f in files.values():
        for d in f.decls:
            if d.kind == "function" and d.body:
                frows.append([f.path, f.module, f.cat, d.name, d.start + 1, d.end - d.start + 1])
    frows.sort(key=lambda r: -r[5])
    write_csv(out / "functions.csv", ["path", "module", "category", "name", "start_line", "lines"], frows)
    md.append("\nFunctions (brace-matched, src only, signature through closing brace):\n")
    srows = [r for r in frows if r[2] != "test"]
    md.append(f"{len(srows)} functions; over 50 lines: {sum(1 for r in srows if r[5] > 50)}, "
              f"over 100: {sum(1 for r in srows if r[5] > 100)}, over 200: {sum(1 for r in srows if r[5] > 200)}.\n")
    mrows = []
    for mod in modules:
        rs = [r for r in srows if r[1] == mod]
        if rs:
            mrows.append([mod, len(rs), sum(1 for r in rs if r[5] > 50), sum(1 for r in rs if r[5] > 100),
                          sum(1 for r in rs if r[5] > 200), max(r[5] for r in rs)])
    md.append(md_table(["module", "functions", ">50", ">100", ">200", "longest"], mrows))
    md.append("\nTop 20 longest functions:\n")
    md.append(md_table(["function", "file:line", "lines"],
                       [[r[3], f"{r[0]}:{r[4]}", r[5]] for r in srows[:20]]))
    md.append("\nTop 10 largest src files:\n")
    md.append(md_table(["file", "lines"], [[f.path, f.total] for f in sorted(srcs, key=lambda f: -f.total)[:10]]))


def git_log(repo: Path):
    res = subprocess.run(["git", "-C", str(repo), "log", "--no-renames", "--numstat", "--date=short",
                          "--format=%x01%H%x09%at%x09%s", "--", "src", "tests"],
                         capture_output=True, check=True)
    commits = []
    cur = None
    for line in res.stdout.decode("utf-8", errors="replace").split("\n"):
        if line.startswith("\x01"):
            h, at, subj = line[1:].split("\t", 2)
            cur = {"hash": h, "time": int(at), "subject": subj, "files": []}
            commits.append(cur)
        elif line.strip() and cur is not None:
            a, d, path = line.split("\t", 2)
            cur["files"].append((path, int(a) if a.isdigit() else 0, int(d) if d.isdigit() else 0))
    return commits


def path_module(path, modules):
    p = path.split("/")
    return p[1] if len(p) > 2 and p[1] in modules else "(other)"


def m_git(repo, modules, files, out: Path, md, now):
    md.append("\n## 5. Git history of src/ and tests/\n")
    commits = git_log(repo)
    rows = []
    recs = []
    for c in commits:
        sf = [x for x in c["files"] if x[0].startswith("src/")]
        tf = [x for x in c["files"] if x[0].startswith("tests/")]
        if not sf:
            continue
        m = re.match(r"(\w+)(?:\([^)]*\))?!?:", c["subject"])
        typ = m.group(1) if m else "other"
        mods = sorted({path_module(x[0], modules) for x in sf})
        c.update(type=typ, sf=sf, tf=tf)
        recs.append(c)
        rows.append([c["hash"][:10], time.strftime("%Y-%m-%d", time.gmtime(c["time"])), typ, c["subject"],
                     len(sf), len(tf), len(mods), "+".join(mods), sum(x[1] for x in sf), sum(x[2] for x in sf),
                     sum(x[1] + x[2] for x in tf)])
    write_csv(out / "commits.csv", ["hash", "date", "type", "subject", "src_files", "test_files", "modules_n",
                                    "modules", "src_added", "src_deleted", "test_lines_changed"], rows)
    md.append(f"{len(recs)} commits touch src/ (of {len(commits)} touching src/ or tests/).\n")
    fix_feat = [c for c in recs if c["type"] in ("feat", "fix")]
    buckets = [("1", 1, 1), ("2", 2, 2), ("3", 3, 3), ("4-5", 4, 5), ("6-10", 6, 10), ("11-20", 11, 20),
               ("21+", 21, 10**9)]
    drows = []
    for name, lo, hi in buckets:
        drows.append([name, sum(lo <= len(c["sf"]) <= hi for c in fix_feat),
                      sum(lo <= len(c["sf"]) + len(c["tf"]) <= hi for c in fix_feat)])
    write_csv(out / "files_per_commit_feat_fix.csv", ["files", "commits_src_files", "commits_src_plus_test_files"],
              drows)
    sfc = [len(c["sf"]) for c in fix_feat]
    stc = [len(c["sf"]) + len(c["tf"]) for c in fix_feat]
    md.append(f"feat/fix commits touching src/: {len(fix_feat)}. Files per commit (src only): median "
              f"{statistics.median(sfc):g}, mean {statistics.mean(sfc):.1f}, p90 {pct(sfc, .9)}, max {max(sfc)}; "
              f"src+tests: median {statistics.median(stc):g}, mean {statistics.mean(stc):.1f}, p90 {pct(stc, .9)}.\n")
    md.append(md_table(["files per commit", "src files", "src+test files"], drows))
    per_mod = defaultdict(list)
    for c in fix_feat:
        for mod in {path_module(x[0], modules) for x in c["sf"]}:
            per_mod[mod].append(len(c["sf"]))
    cross = sum(1 for c in fix_feat if len({path_module(x[0], modules) for x in c["sf"]}) > 1)
    md.append(f"\nfeat/fix commits spanning more than one src module: {cross} of {len(fix_feat)}.\n")
    md.append(md_table(["module", "feat/fix commits touching it", "median src files in them"],
                       [[m, len(v), f"{statistics.median(v):g}"] for m, v in sorted(per_mod.items())]))
    # co-change
    pairs = Counter()
    for c in recs:
        ps = sorted({x[0] for x in c["sf"] if x[0] in files})
        if len(ps) <= MAX_PAIR_FILES:
            pairs.update(combinations(ps, 2))
    top = pairs.most_common(30)
    write_csv(out / "cochange_pairs.csv", ["file_a", "file_b", "commits"], [[a, b, n] for (a, b), n in top])
    md.append(f"\nTop 30 co-changed src file pairs (only files still existing; commits with more than "
              f"{MAX_PAIR_FILES} src files skipped):\n")
    md.append(md_table(["file a", "file b", "commits"], [[a, b, n] for (a, b), n in top]))
    # hotspots
    changes = Counter()
    for c in recs:
        for x in c["sf"]:
            changes[x[0]] += 1
    hrows = sorted(([p, files[p].module, n, files[p].total, n * files[p].total] for p, n in changes.items()
                    if p in files), key=lambda r: -r[4])
    write_csv(out / "hotspots.csv", ["path", "module", "changes", "lines", "score"], hrows)
    md.append("\nTop 20 hotspots (commits touching the file x current lines):\n")
    md.append(md_table(["file", "changes", "lines", "score"], [[r[0], r[2], r[3], r[4]] for r in hrows[:20]]))
    # recent
    cut = now - 30 * 86400
    rrows = []
    for label, sel in (("last 30 days", lambda c: c["time"] >= cut), ("earlier", lambda c: c["time"] < cut)):
        cs = [c for c in recs if sel(c)]
        rrows.append([label, len(cs), sum(1 for c in cs if c["type"] in ("feat", "fix")),
                      f"{statistics.mean(len(c['sf']) for c in cs):.1f}" if cs else "-",
                      sum(x[1] + x[2] for c in cs for x in c["sf"])])
    write_csv(out / "recent_vs_earlier.csv", ["period", "commits_touching_src", "feat_fix", "mean_src_files",
                                              "src_lines_changed"], rrows)
    md.append("\nCommits touching src/, last 30 days vs earlier:\n")
    md.append(md_table(["period", "commits", "feat/fix", "mean src files", "src lines changed"], rrows))


def m_docs(repo, modules, files, out: Path, md):
    md.append("\n## 6. Interface documentation\n")
    docs = {}
    for p in sorted((repo / "docs").rglob("*.md")):
        docs[p.relative_to(repo).as_posix()] = p.read_text(encoding="utf-8", errors="replace")
    rows = []
    for mod in modules:
        pubs = [f for f in files.values() if f.module == mod and f.cat == "public"]
        if not pubs:
            continue
        per_doc = defaultdict(set)
        any_doc = set()
        for f in pubs:
            base = Path(f.path).name
            rx = re.compile(r"(?<![\w.-])" + re.escape(base) + r"(?!\w)")
            for dp, text in docs.items():
                if rx.search(text):
                    per_doc[dp].add(base)
                    any_doc.add(base)
        outside = {b for dp, s in per_doc.items() if "/sessions/" not in dp for b in s}
        best = max(((dp, len(s)) for dp, s in per_doc.items() if "/sessions/" not in dp), key=lambda x: x[1],
                   default=("-", 0))
        dd = sum(f.doc_documented for f in pubs)
        dt = sum(f.doc_total for f in pubs)
        cm = sum(f.comment for f in pubs)
        cd = sum(f.code for f in pubs)
        rows.append([mod, len(pubs), len(any_doc), len(outside), best[0], best[1], dd, dt,
                     f"{dd / dt:.2f}" if dt else "-", f"{cm / (cm + cd):.2f}" if cm + cd else "-"])
    hdr = ["module", "public_headers", "headers_named_in_docs", "named_outside_sessions", "best_doc",
           "best_doc_headers", "decls_documented", "decls_total", "doc_comment_coverage", "comment_ratio"]
    write_csv(out / "interface_docs.csv", hdr, rows)
    md.append(md_table(["module", "headers", "named in docs", "named outside sessions", "best doc (headers named)",
                        "decls doc-commented", "comment ratio"],
                       [[r[0], r[1], r[2], r[3], f"{r[4]} ({r[5]})", f"{r[6]}/{r[7]} = {r[8]}", r[9]] for r in rows]))


LIMITS = """
## Heuristic limits

- Lines: code = any non-comment character on the line; comment = comment only; blank = rest. Raw strings and digit
  separators are handled approximately.
- Include resolution: quoted/angle includes that resolve to a file under `src/` or `tests/` (`kr/<m>/...`, relative to
  the including file, or to the module's `src/` or `include/`); anything else (std, third party) is ignored. Closure
  ignores `#if` conditions, so conditional includes count. Closure is headers only, the `.cpp` itself is excluded
  (`own_plus_closure_lines` adds it).
- Declarations/functions come from a brace-matching scanner over comment- and string-stripped text, not a parser.
  Constructors with brace-init lists, macros that look like functions, and lambdas at namespace scope can be
  misclassified. Function length runs from the first signature line (incl. `template<...>`) to the closing brace.
- Doc coverage counts public classes/structs/enums and public functions/methods (private/protected sections and
  `detail`/anonymous namespaces skipped; `= default`/`= delete` skipped). A declaration is documented when the line
  right above it is comment-only, or it has a trailing comment. Trivial one-line accessors count as undocumented, so the
  ratio understates documentation of the non-trivial API.
- Git: `--no-renames`, so a rename shows as delete plus add; hotspots use only files that still exist. Co-change pairs
  cover src files only. "Last 30 days" is relative to the wall clock at run time.
- Docs coverage: a header counts as described when its file name appears as a word in some `docs/**/*.md`; a generic
  name (e.g. `types.hpp`) can match unrelated text, and a mention is not proof of a real description.
"""


def run(repo: Path, out: Path):
    out.mkdir(parents=True, exist_ok=True)
    modules, files = load_repo(repo)
    md = [f"# Code metrics\n\nRepo `{repo.resolve()}`; {len(files)} C++ files under src/ and tests/.\n"]
    m_sizes(modules, files, out, md)
    m_files(modules, files, out, md)
    m_context(modules, files, out, md)
    m_distribution(modules, files, out, md)
    m_git(repo, modules, files, out, md, int(time.time()))
    m_docs(repo, modules, files, out, md)
    md.append(LIMITS)
    (out / "summary.md").write_text("\n".join(md) + "\n", encoding="utf-8")
    print(f"wrote {out}")


def self_check():
    src = ('// doc\nstruct A {\n  // m\n  int f(int x) const;\n  int g();\n private:\n  int h();\n};\n'
           '/* c */ void free(int a) {\n  if (a) { a++; }\n  /* x\n y */\n}\n\nint z; // t\n'
           '#define M(x) { x\n  \n')
    clean, hc, hm = strip_source(src)
    code, comment, blank, total = count_lines(hc, hm, src)
    assert (code, comment, blank) == (11, 4, 2), (code, comment, blank)
    ds = {d.name: d for d in scan_decls(clean)}
    assert set(ds) == {"A", "f", "g", "h", "free"}, set(ds)
    assert ds["free"].body and ds["free"].end - ds["free"].start + 1 == 5
    assert not ds["h"].visible and ds["f"].visible
    doc, tot = doc_coverage(list(ds.values()), hm, hc)
    assert (doc, tot) == (3, 4), (doc, tot)  # A, f, free documented; g not
    print("self-check ok")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--repo", default=".")
    ap.add_argument("--out")
    ap.add_argument("--self-check", action="store_true")
    a = ap.parse_args()
    if a.self_check:
        self_check()
        return
    if not a.out:
        ap.error("--out is required")
    run(Path(a.repo), Path(a.out))


if __name__ == "__main__":
    sys.exit(main())
