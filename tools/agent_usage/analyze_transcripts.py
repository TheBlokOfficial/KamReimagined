#!/usr/bin/env python3
"""Cost and context-attribution analysis of Claude Code session transcripts.

Usage: python analyze_transcripts.py --projects <dir> --out <dir> [--session <uuid>] [--pricing <json>]

Streams every `<uuid>.jsonl` and `<uuid>/subagents/agent-*.jsonl` once, de-duplicates API responses by
`message.id`, prices each request (fresh input, cache write, cache read, output) and attributes the input-side cost to
the content blocks that were carried in the context. See the approximations in `APPROXIMATIONS` (also written to
summary.md). Python stdlib only.
"""
import argparse
import collections
import csv
import json
import os
import re
import sys

CHARS_PER_TOKEN_THINKING = 3.5   # only to weigh redacted thinking blocks against visible text
IMAGE_CHARS = 4000               # rough weight of an image block
EDIT_TOOLS = {"Edit", "Write", "MultiEdit", "NotebookEdit"}
AGENT_TOOLS = {"Agent", "Task"}
BUILD_RE = re.compile(r"\b(cmake|ninja|ctest|msbuild|make|g\+\+|gcc|clang\+*|kr_tests|kamreimagined\.exe)\b|build[/\\]", re.I)
GIT_RE = re.compile(r"(^|[;&|(\s])git\s", re.I)
WORKTREE_RE = re.compile(r"\.claude/worktrees/[^/]+/")
ROOT_PREFIX = "d:/projekty/kamreimagined/"

APPROXIMATIONS = """\
- Dedup: one API response is split over several lines sharing message.id with the same usage; the last line's usage is
  used. A message.id already seen in an earlier-started file (resumed/forked sessions replay history) is not priced
  again and is dropped from that agent's request chain; the first counted request of such an agent is then labelled
  `inherited_history` instead of `start_overhead`.
- Context of a request = input + cache_creation + cache_read tokens. Growth between consecutive counted requests is
  split over the blocks added in between (assistant blocks of the previous request, tool results, user text,
  attachments/reminders) proportionally to character length. Redacted thinking blocks (empty text) are weighed by
  thinking_tokens * 3.5 chars. Images weigh 4000 chars. Zero-weight gaps go to `unattributed`.
- Block input cost = tokens * cache-write price once (effective 5m/1h mix of the request that wrote it) + tokens *
  cache-read price for every later request of the same agent. The first request is priced as measured. When the
  context shrinks (compaction, dropped thinking) no block is added and all live blocks are scaled by the ratio.
- Cache misses/TTL expiries make the measured input-side cost differ from this model; the difference is reported per
  agent as category `cache_miss_residual` (measured minus attributed) so category tables add up to the measured cost.
- Block sizes are estimates from characters, not tokenizer counts; tool results are measured by the text sent to the
  model (toolUseResult, a UI duplicate, is ignored).
- Duplicate reads are path-level (offset/limit ignored; `exact` columns also match offset and limit). Order across
  agents of one session is by line timestamp.
"""


def load_pricing(path):
    with open(path, encoding="utf-8-sig") as f:
        p = json.load(f)
    return p


class Pricing:
    def __init__(self, p):
        self.models = p["models"]
        m = p["cache_multipliers"]
        self.w5, self.w1, self.rd = m["write_5m"], m["write_1h"], m["read"]
        self.unknown = collections.Counter()

    def family(self, model):
        ml = (model or "").lower()
        for e in self.models:
            if e["match"] in ml:
                return e
        self.unknown[model] += 1
        for e in self.models:
            if e["match"] == "sonnet":
                return e
        return self.models[0]


def text_len(c):
    """Characters of a tool_result content (str or list of blocks) as sent to the model."""
    if isinstance(c, str):
        return len(c)
    n = 0
    if isinstance(c, list):
        for b in c:
            if isinstance(b, dict):
                if b.get("type") == "text":
                    n += len(b.get("text", ""))
                elif b.get("type") == "image":
                    n += IMAGE_CHARS
                else:
                    n += len(json.dumps(b, ensure_ascii=False))
            elif isinstance(b, str):
                n += len(b)
    return n


def count_lines(s):
    return (s.count("\n") + 1) if s else 0


def norm_path(p):
    p = (p or "").replace("\\", "/").lower()
    return WORKTREE_RE.sub("", p)


def path_class(np):
    if np.startswith("d:/projekty/kam_remake_ref"):
        return "read_remake_ref"
    if np.startswith("d:/gry"):
        return "read_game_install"
    if "/.claude/" in np or np.startswith(".claude/"):
        return "read_claude_cfg"
    rel = np[len(ROOT_PREFIX):] if np.startswith(ROOT_PREFIX) else np
    if rel.startswith("src/"):
        parts = rel.split("/")
        return "read_src_headers" if len(parts) > 2 and parts[2] == "include" else "read_src_other"
    if rel.startswith("tests/"):
        return "read_tests"
    if rel.startswith("docs/"):
        return "read_docs"
    return "read_other"


def classify_user_text(text, is_meta):
    t = text.lstrip()
    if t.startswith("Base directory for this skill"):
        return "skill_load"
    if "[Subagent hand-back]" in t[:600] or t.startswith("<task-notification"):
        return "subagent_return"
    if t.startswith("<system-reminder>") or is_meta:
        return "system_reminders_hooks"
    return "user_message"


def classify_tool_result(name, inp):
    """Category and optional read info for a tool_result of tool `name` with input summary `inp`."""
    if name == "Read":
        np = norm_path(inp.get("file_path", ""))
        return path_class(np), {"path": np, "off": inp.get("offset"), "lim": inp.get("limit")}
    if name in ("Grep", "Glob"):
        return "grep_glob", None
    if name in ("Bash", "PowerShell"):
        cmd = inp.get("command", "") or ""
        if BUILD_RE.search(cmd):
            return "shell_build_test", None
        if GIT_RE.search(cmd):
            return "shell_git", None
        return "shell_other", None
    if name in EDIT_TOOLS:
        return "edit_write_result", None
    if name in AGENT_TOOLS:
        return "subagent_return", None
    if name == "Skill":
        return "skill_load", None
    return "tool_other", None


class Req:
    __slots__ = ("id", "ts", "model", "usage", "asst", "pre", "edit", "think_tokens", "dup", "line")

    def __init__(self, mid, ts, model):
        self.id, self.ts, self.model = mid, ts, model
        self.usage = None
        self.asst = []     # (cat, chars, think_empty)
        self.pre = []      # (cat, chars, readinfo or None, ts)
        self.edit = None   # {"calls": n, "lines": n}
        self.think_tokens = 0
        self.dup = False


class Agent:
    def __init__(self, session, agent_id, atype, descr, meta_model, path):
        self.session, self.id, self.type, self.descr, self.meta_model = session, agent_id, atype, descr, meta_model
        self.path = path
        self.reqs = []
        self.first_ts = None
        self.tail_pre = []   # blocks after the last request (tool results never answered)
        self.brief_chars = 0


def parse_agent(ag):
    ids = {}
    tools = {}       # tool_use id -> (name, input summary)
    pending = []
    cur = None
    first_user_done = False
    with open(ag.path, encoding="utf-8") as f:
        for line in f:
            if line.startswith('{"type":"api-request'):
                continue
            try:
                d = json.loads(line)
            except ValueError:
                continue
            t = d.get("type")
            ts = d.get("timestamp")
            if ts and ag.first_ts is None:
                ag.first_ts = ts
            if t == "assistant":
                m = d.get("message") or {}
                mid = m.get("id")
                if not mid:
                    continue
                r = ids.get(mid)
                if r is None:
                    r = Req(mid, ts, m.get("model"))
                    r.pre = pending
                    pending = []
                    ids[mid] = r
                    ag.reqs.append(r)
                u = m.get("usage")
                if u:
                    r.usage = u
                    r.think_tokens = (u.get("output_tokens_details") or {}).get("thinking_tokens", 0) or 0
                c = m.get("content")
                if isinstance(c, list):
                    for b in c:
                        bt = b.get("type")
                        if bt == "text":
                            r.asst.append(("assistant_text_thinking", len(b.get("text", "")), False))
                        elif bt == "thinking":
                            n = len(b.get("thinking", ""))
                            r.asst.append(("assistant_text_thinking", n, n == 0))
                        elif bt == "tool_use":
                            inp = b.get("input") or {}
                            name = b.get("name")
                            summ = {k: inp[k] for k in ("file_path", "offset", "limit", "command") if k in inp}
                            tools[b.get("id")] = (name, summ)
                            cat = "assistant_edit_write_input" if name in EDIT_TOOLS else "assistant_tool_use_input"
                            r.asst.append((cat, len(json.dumps(inp, ensure_ascii=False)), False))
                            if name in EDIT_TOOLS:
                                if r.edit is None:
                                    r.edit = {"calls": 0, "lines": 0}
                                r.edit["calls"] += 1
                                if name == "Write":
                                    r.edit["lines"] += count_lines(inp.get("content", ""))
                                elif name == "Edit":
                                    r.edit["lines"] += count_lines(inp.get("new_string", ""))
                                elif name == "MultiEdit":
                                    r.edit["lines"] += sum(count_lines(e.get("new_string", "")) for e in inp.get("edits", []) if isinstance(e, dict))
                                elif name == "NotebookEdit":
                                    r.edit["lines"] += count_lines(inp.get("new_source", ""))
            elif t == "user":
                m = d.get("message") or {}
                c = m.get("content")
                is_meta = bool(d.get("isMeta"))
                if isinstance(c, str):
                    if not first_user_done:
                        first_user_done = True
                        ag.brief_chars = len(c)
                    pending.append((classify_user_text(c, is_meta), len(c), None, ts))
                elif isinstance(c, list):
                    for b in c:
                        bt = b.get("type")
                        if bt == "tool_result":
                            name, inp = tools.get(b.get("tool_use_id"), (None, {}))
                            cat, rinfo = classify_tool_result(name, inp)
                            pending.append((cat, text_len(b.get("content")), rinfo, ts))
                        elif bt == "text":
                            tx = b.get("text", "")
                            if not first_user_done:
                                first_user_done = True
                                ag.brief_chars = len(tx)
                            pending.append((classify_user_text(tx, is_meta), len(tx), None, ts))
                        elif bt == "image":
                            pending.append(("user_message", IMAGE_CHARS, None, ts))
            elif t == "attachment":
                rend = d.get("rendered")
                if isinstance(rend, list):
                    n = sum(len(x.get("content", "")) for x in rend if isinstance(x, dict) and isinstance(x.get("content"), str))
                    if n:
                        pending.append(("system_reminders_hooks", n, None, ts))
    ag.tail_pre = pending


def usage_tokens(u):
    cc = u.get("cache_creation") or {}
    cw = u.get("cache_creation_input_tokens", 0) or 0
    w1 = cc.get("ephemeral_1h_input_tokens", 0) or 0
    w5 = cc.get("ephemeral_5m_input_tokens", 0) or 0
    if w1 + w5 < cw:
        w5 += cw - w1 - w5
    return (u.get("input_tokens", 0) or 0, w5, w1, u.get("cache_read_input_tokens", 0) or 0, u.get("output_tokens", 0) or 0)


def price_req(r, pr):
    fam = pr.family(r.model)
    pin = fam["input"] / 1e6
    pout = fam["output"] / 1e6
    # Some models price cache reads below the generic multiplier (Opus 5.5: 0.05x), so an entry may override it.
    prd = fam["cache_read"] / 1e6 if "cache_read" in fam else pin * pr.rd
    fresh, w5, w1, cr, out = usage_tokens(r.usage)
    k = {
        "fresh": fresh * pin,
        "cache_write": w5 * pin * pr.w5 + w1 * pin * pr.w1,
        "cache_read": cr * prd,
        "output": out * pout,
    }
    wtot = w5 + w1
    pw = (w5 * pin * pr.w5 + w1 * pin * pr.w1) / wtot if wtot else pin * pr.w5
    return k, prd, pw, pin


def analyse_agent(ag, pr, seen_ids):
    """Fill ag.* result fields. Requests whose id was seen earlier are dropped from the chain."""
    reqs = [r for r in ag.reqs if r.usage and r.model != "<synthetic>"]
    for r in reqs:
        if r.id in seen_ids:
            r.dup = True
    for r in reqs:
        seen_ids.add(r.id)
    chain_idx = [i for i, r in enumerate(reqs) if not r.dup]
    ag.n_dup = len(reqs) - len(chain_idx)
    ag.kinds = collections.Counter()
    ag.model_costs = collections.defaultdict(lambda: collections.Counter())
    ag.cat_cost = collections.Counter()
    ag.cat_tok = collections.Counter()
    ag.reads = []
    ag.n_req = len(chain_idx)
    ag.peak_ctx = 0
    ag.start_tokens = 0
    ag.edit_calls = ag.edit_lines = 0
    ag.pre_edit_cost = None
    ag.pre_edit_reqs = None
    ag.total_cost = 0.0
    ag.input_cost = 0.0
    ag.attributed = 0.0
    ag.models = collections.Counter()
    if not chain_idx:
        return
    # per-request price and context
    ctx, prc, G = [], [], []
    req_total = []
    g = 0.0
    f = 1.0
    fs = []
    for n, i in enumerate(chain_idx):
        r = reqs[i]
        k, pr_read, pw, pin = price_req(r, pr)
        fresh, w5, w1, cr, out = usage_tokens(r.usage)
        c = fresh + w5 + w1 + cr
        ctx.append(c)
        prc.append((pr_read, pw, k))
        for kk, v in k.items():
            ag.kinds[kk] += v
            ag.model_costs[r.model][kk] += v
        ag.model_costs[r.model]["requests"] += 1
        ag.models[r.model] += 1
        req_total.append(sum(k.values()))
        if r.edit:
            ag.edit_calls += r.edit["calls"]
            ag.edit_lines += r.edit["lines"]
        if n > 0 and ctx[n - 1] > 0 and c < ctx[n - 1]:
            f *= c / ctx[n - 1]
        fs.append(f)
        g += f * pr_read
        G.append(g)
    ag.total_cost = sum(req_total)
    ag.input_cost = sum(v for kk, v in ag.kinds.items() if kk != "output")
    ag.peak_ctx = max(ctx)
    ag.start_tokens = ctx[0]
    # first edit
    for n, i in enumerate(chain_idx):
        if reqs[i].edit:
            ag.pre_edit_reqs = n
            ag.pre_edit_cost = sum(req_total[:n])
            break
    # start overhead
    k0 = prc[0][2]
    start_cat = "inherited_history" if chain_idx[0] > 0 else "start_overhead"
    blocks = []  # (cat, tokens, f_intro, intro_n, write_cost, readinfo, ts)
    pre0 = reqs[chain_idx[0]].pre
    ag.start_cat = start_cat
    start_write = k0["fresh"] + k0["cache_write"] + k0["cache_read"]
    blocks.append((start_cat, float(ctx[0]), fs[0], 0, start_write, None, None))
    # gaps
    for n in range(1, len(chain_idx)):
        a, b = chain_idx[n - 1], chain_idx[n]
        gap = []
        for m in range(a + 1, b + 1):
            prev = reqs[m - 1]
            gap.extend((cat, ch, None, prev.ts, empty) for cat, ch, empty in prev.asst)
            gap.extend((cat, ch, ri, ts, False) for cat, ch, ri, ts in reqs[m].pre)
        # thinking weights
        thinkers = [x for x in gap if x[4]]
        if thinkers:
            tt = reqs[a].think_tokens
            w = tt * CHARS_PER_TOKEN_THINKING / len(thinkers)
            gap = [(c_, w if e else ch, ri, ts) for c_, ch, ri, ts, e in gap]
        else:
            gap = [(c_, ch, ri, ts) for c_, ch, ri, ts, e in gap]
        growth = ctx[n] - ctx[n - 1]
        tot = sum(x[1] for x in gap)
        if growth > 0:
            pw = prc[n][1]
            if tot <= 0:
                blocks.append(("unattributed", float(growth), fs[n], n, growth * pw, None, None))
            else:
                for cat, ch, ri, ts in gap:
                    if ch <= 0:
                        continue
                    tok = growth * ch / tot
                    blocks.append((cat, tok, fs[n], n, tok * pw, ri, ts))
    nlast = len(chain_idx) - 1
    attributed = 0.0
    for cat, tok, fi, n0, wcost, ri, ts in blocks:
        rcost = tok / fi * (G[nlast] - G[n0]) if fi > 0 else 0.0
        cost = wcost + rcost
        attributed += cost
        ag.cat_cost[cat] += cost
        ag.cat_tok[cat] += tok
        if ri is not None:
            ag.reads.append({"path": ri["path"], "off": ri["off"], "lim": ri["lim"], "tokens": tok, "cost": cost, "ts": ts or "", "cat": cat})
    ag.attributed = attributed
    resid = ag.input_cost - attributed
    ag.cat_cost["cache_miss_residual"] += resid
    # brief estimate: characters of the first user message
    ag.brief_tokens_est = ag.brief_chars / 4.0


def first_ts_of(path):
    with open(path, encoding="utf-8") as f:
        for line in f:
            if line.startswith('{"type":"api-request'):
                continue
            i = line.find('"timestamp":"')
            if i >= 0:
                return line[i + 13:i + 37]
    return ""


def session_title(root, sid, mainpath):
    p = os.path.join(root, sid, "custom-title.json")
    if os.path.exists(p):
        try:
            with open(p, encoding="utf-8-sig") as f:
                d = json.load(f)
            if isinstance(d, dict):
                for k in ("customTitle", "title", "name"):
                    if d.get(k):
                        return d[k]
            elif isinstance(d, str):
                return d
        except ValueError:
            pass
    title = ""
    if mainpath and os.path.exists(mainpath):
        with open(mainpath, encoding="utf-8") as f:
            for line in f:
                if line.startswith('{"type":"custom-title"'):
                    try:
                        title = json.loads(line).get("customTitle", title)
                    except ValueError:
                        pass
    return title


def fmt(x, nd=4):
    return f"{x:.{nd}f}"


def write_csv(path, header, rows):
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(header)
        w.writerows(rows)


def md_table(header, rows):
    out = ["| " + " | ".join(header) + " |", "|" + "|".join("---" for _ in header) + "|"]
    for r in rows:
        out.append("| " + " | ".join(str(x) for x in r) + " |")
    return "\n".join(out)


def pct(a, b):
    return f"{100.0 * a / b:.1f}%" if b else "-"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--projects", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--session")
    ap.add_argument("--pricing", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "pricing.json"))
    a = ap.parse_args()
    pr = Pricing(load_pricing(a.pricing))
    root = a.projects
    os.makedirs(a.out, exist_ok=True)

    sids = set()
    for n in os.listdir(root):
        if n.endswith(".jsonl"):
            sids.add(n[:-6])
        elif os.path.isdir(os.path.join(root, n)) and os.path.isdir(os.path.join(root, n, "subagents")):
            sids.add(n)
    if a.session:
        sids = {s for s in sids if s == a.session}
    sessions = []
    for sid in sids:
        mp = os.path.join(root, sid + ".jsonl")
        mp = mp if os.path.exists(mp) else None
        agents = []
        if mp:
            agents.append(Agent(sid, "main", "main", "main session", "", mp))
        sd = os.path.join(root, sid, "subagents")
        if os.path.isdir(sd):
            for fn in sorted(os.listdir(sd)):
                if fn.endswith(".jsonl"):
                    aid = fn[len("agent-"):-6] if fn.startswith("agent-") else fn[:-6]
                    meta = {}
                    mpth = os.path.join(sd, fn[:-6] + ".meta.json")
                    if os.path.exists(mpth):
                        try:
                            with open(mpth, encoding="utf-8-sig") as f:
                                meta = json.load(f)
                        except ValueError:
                            pass
                    agents.append(Agent(sid, aid, meta.get("agentType", "unknown"), meta.get("description", ""), meta.get("model", ""), os.path.join(sd, fn)))
        if not agents:
            continue
        for ag in agents:
            parse_agent(ag)
        t0 = agents[0].first_ts if agents[0].id == "main" else min((x.first_ts for x in agents if x.first_ts), default="")
        sessions.append({"id": sid, "start": t0 or "", "agents": agents, "title": session_title(root, sid, mp)})
        print(f"parsed {sid} ({len(agents)} agents)", file=sys.stderr)
    sessions.sort(key=lambda s: s["start"])

    seen_ids = set()
    for s in sessions:
        s["agents"].sort(key=lambda x: (x.id != "main", x.first_ts or ""))
        for ag in s["agents"]:
            analyse_agent(ag, pr, seen_ids)

    # --- per session duplicate reads
    file_stats = collections.defaultdict(lambda: {"reads": 0, "tokens": 0.0, "cost": 0.0, "agents": set(), "sessions": set(), "dup_tokens": 0.0, "dup_cost": 0.0})
    for s in sessions:
        reads = []
        for ai, ag in enumerate(s["agents"]):
            for r in ag.reads:
                reads.append((r["ts"], ai, r))
        reads.sort(key=lambda x: (x[0], x[1]))
        by_agent = collections.defaultdict(set)    # path -> agents
        exact = set()                              # (agent, path, off, lim)
        st = collections.Counter()
        for ts, ai, r in reads:
            p = r["path"]
            key = (ai, p, r["off"], r["lim"])
            kind = "first"
            if ai in by_agent[p]:
                kind = "same"
            elif by_agent[p]:
                kind = "other"
            st["read_tokens"] += r["tokens"]
            st["read_cost"] += r["cost"]
            if kind != "first":
                st["dup_" + kind + "_tokens"] += r["tokens"]
                st["dup_" + kind + "_cost"] += r["cost"]
            if key in exact:
                st["exact_tokens"] += r["tokens"]
                st["exact_cost"] += r["cost"]
            exact.add(key)
            by_agent[p].add(ai)
            fs_ = file_stats[p]
            fs_["reads"] += 1
            fs_["tokens"] += r["tokens"]
            fs_["cost"] += r["cost"]
            fs_["agents"].add((s["id"], ai))
            fs_["sessions"].add(s["id"])
            if kind != "first":
                fs_["dup_tokens"] += r["tokens"]
                fs_["dup_cost"] += r["cost"]
        s["dup"] = st

    # --- aggregation
    tot_kinds = collections.Counter()
    by_type = collections.defaultdict(lambda: collections.Counter())
    by_model = collections.defaultdict(lambda: collections.Counter())
    cat_total = collections.Counter()
    type_cat = collections.defaultdict(collections.Counter)
    cat_tok = collections.Counter()
    srow, arow, crow = [], [], []
    sum_meas = sum_attr = 0.0
    worst = []
    for s in sessions:
        sk = collections.Counter()
        scat = collections.Counter()
        stok = collections.Counter()
        nreq = 0
        last_ts = ""
        for ag in s["agents"]:
            for kk, v in ag.kinds.items():
                sk[kk] += v
                tot_kinds[kk] += v
                by_type[ag.type][kk] += v
            by_type[ag.type]["requests"] += ag.n_req
            by_type[ag.type]["agents"] += 1
            for m, cc in ag.model_costs.items():
                for kk, v in cc.items():
                    by_model[m][kk] += v
            for c, v in ag.cat_cost.items():
                scat[c] += v
                cat_total[c] += v
                type_cat[ag.type][c] += v
            type_cat[ag.type]["output (work)"] += ag.kinds["output"]
            for c, v in ag.cat_tok.items():
                stok[c] += v
                cat_tok[c] += v
            nreq += ag.n_req
            sum_meas += ag.input_cost
            sum_attr += ag.attributed
            if ag.input_cost > 0.05:
                worst.append((abs(ag.input_cost - ag.attributed) / ag.input_cost, ag.session, ag.id, ag.type, ag.input_cost, ag.attributed))
            top_model = ag.models.most_common(1)[0][0] if ag.models else ag.meta_model
            arow.append([ag.session, ag.id, ag.type, top_model, ag.descr, ag.n_req, ag.n_dup, int(ag.peak_ctx), int(ag.start_tokens), ag.brief_chars,
                         fmt(ag.total_cost), fmt(ag.kinds["fresh"]), fmt(ag.kinds["cache_write"]), fmt(ag.kinds["cache_read"]), fmt(ag.kinds["output"]),
                         fmt(ag.input_cost), fmt(ag.attributed), ag.edit_calls, ag.edit_lines,
                         "" if ag.pre_edit_reqs is None else ag.pre_edit_reqs,
                         "" if ag.pre_edit_cost is None else fmt(ag.pre_edit_cost),
                         "" if ag.pre_edit_cost is None or not ag.total_cost else fmt(ag.pre_edit_cost / ag.total_cost, 3)])
        total = sum(sk.values())
        s["kinds"], s["cat"], s["total"], s["nreq"] = sk, scat, total, nreq
        dp = s["dup"]
        inp = total - sk["output"]
        srow.append([s["id"], s["title"], s["start"], len(s["agents"]), nreq, fmt(total), fmt(sk["fresh"]), fmt(sk["cache_write"]), fmt(sk["cache_read"]), fmt(sk["output"]),
                     fmt(scat.get("start_overhead", 0)), fmt(dp["read_cost"]), fmt(dp["dup_same_cost"]), fmt(dp["dup_other_cost"]),
                     fmt(dp["exact_cost"]), fmt(dp["read_tokens"], 0), fmt(dp["dup_same_tokens"], 0), fmt(dp["dup_other_tokens"], 0),
                     sum(ag.edit_calls for ag in s["agents"]), sum(ag.edit_lines for ag in s["agents"])])
        for c in sorted(scat, key=lambda x: -scat[x]):
            crow.append([s["id"], c, fmt(stok.get(c, 0), 0), fmt(scat[c]), pct(scat[c], inp)])
        crow.append([s["id"], "output (work)", "", fmt(sk["output"]), pct(sk["output"], total)])

    write_csv(os.path.join(a.out, "sessions.csv"),
              ["session", "title", "first_ts", "agents", "requests", "cost_total", "fresh", "cache_write", "cache_read", "output", "start_overhead_cost",
               "read_cost", "dup_same_agent_cost", "dup_other_agent_cost", "dup_exact_range_cost", "read_tokens", "dup_same_tokens", "dup_other_tokens",
               "edit_write_calls", "lines_written"], srow)
    write_csv(os.path.join(a.out, "agents.csv"),
              ["session", "agent", "type", "model", "description", "requests", "dup_requests_skipped", "peak_context", "start_overhead_tokens", "brief_chars",
               "cost_total", "fresh", "cache_write", "cache_read", "output", "input_cost_measured", "input_cost_attributed", "edit_write_calls", "lines_written",
               "requests_before_first_edit", "cost_before_first_edit", "share_before_first_edit"], arow)
    write_csv(os.path.join(a.out, "categories.csv"), ["session", "category", "tokens_introduced", "input_cost", "share_of_input_cost"], crow)
    tcrow = []
    for t, cats in sorted(type_cat.items(), key=lambda kv: -sum(kv[1].values())):
        tt = sum(cats.values())
        for c in sorted(cats, key=lambda x: -cats[x]):
            tcrow.append([t, c, fmt(cats[c]), pct(cats[c], tt)])
    write_csv(os.path.join(a.out, "type_categories.csv"), ["type", "category", "cost", "share_of_type_total"], tcrow)
    tf = sorted(file_stats.items(), key=lambda kv: -kv[1]["cost"])[:300]
    write_csv(os.path.join(a.out, "top_files.csv"),
              ["path", "reads", "distinct_agents", "distinct_sessions", "tokens", "cost", "dup_tokens", "dup_cost"],
              [[p, v["reads"], len(v["agents"]), len(v["sessions"]), fmt(v["tokens"], 0), fmt(v["cost"]), fmt(v["dup_tokens"], 0), fmt(v["dup_cost"])] for p, v in tf])

    # --- summary
    grand = sum(tot_kinds.values())
    ginput = grand - tot_kinds["output"]
    disc = (sum_attr - sum_meas) / sum_meas if sum_meas else 0.0
    gdup = collections.Counter()
    for s in sessions:
        gdup.update(s["dup"])
    # pre-edit
    pe = collections.defaultdict(lambda: [0, 0.0, 0.0, 0])  # type -> [agents, pre cost, total cost, pre reqs]
    for s in sessions:
        for ag in s["agents"]:
            if ag.pre_edit_cost is not None:
                e = pe[ag.type]
                e[0] += 1
                e[1] += ag.pre_edit_cost
                e[2] += ag.total_cost
                e[3] += ag.pre_edit_reqs
    summary = {
        "sessions": len(sessions), "agents": sum(len(s["agents"]) for s in sessions),
        "requests": sum(s["nreq"] for s in sessions),
        "cost_total": grand, "cost_by_kind": dict(tot_kinds),
        "input_side_cost": ginput,
        "cost_by_category": {c: v for c, v in cat_total.most_common()},
        "sum_check": {"measured_input_cost": sum_meas, "attributed_input_cost": sum_attr, "relative_discrepancy": disc},
        "duplicate_reads": {k: v for k, v in gdup.items()},
        "pre_edit": {t: {"agents": v[0], "pre_edit_cost": v[1], "total_cost": v[2], "share": (v[1] / v[2] if v[2] else 0), "avg_requests_before": (v[3] / v[0] if v[0] else 0)} for t, v in pe.items()},
        "unknown_models": dict(pr.unknown),
    }
    with open(os.path.join(a.out, "summary.json"), "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=2)

    L = []
    L.append("# Agent usage summary\n")
    L.append(f"Sessions {len(sessions)}, agents {summary['agents']}, counted requests {summary['requests']}. Total cost ${grand:,.2f} at the prices in pricing.json.\n")
    if pr.unknown:
        L.append(f"WARNING: unmatched models priced as sonnet: {dict(pr.unknown)}\n")
    L.append("## Cost by token kind\n")
    L.append(md_table(["kind", "cost $", "share"], [[k, f"{tot_kinds[k]:,.2f}", pct(tot_kinds[k], grand)] for k in ("fresh", "cache_write", "cache_read", "output")]))
    L.append(f"\nInput side (carried context) {pct(ginput, grand)}, output (work) {pct(tot_kinds['output'], grand)}.\n")
    L.append("## Sum check\n")
    L.append(f"Measured input-side cost ${sum_meas:,.2f}, attributed by the block model ${sum_attr:,.2f}, discrepancy {100 * disc:+.2f}% "
             f"(the difference is booked as `cache_miss_residual`).\n")
    worst.sort(reverse=True)
    if worst:
        L.append("Largest per-agent discrepancies (agents above $0.05 input cost):\n")
        L.append(md_table(["rel", "session", "agent", "type", "measured $", "attributed $"], [[f"{w[0]*100:.1f}%", w[1][:8], w[2][:10], w[3], f"{w[4]:.2f}", f"{w[5]:.2f}"] for w in worst[:5]]))
        L.append("")
    L.append("## Cost by category (input side attributed, plus output)\n")
    rows = [[c, f"{cat_tok.get(c, 0):,.0f}", f"{v:,.2f}", pct(v, grand)] for c, v in cat_total.most_common()]
    rows.append(["output (work)", "", f"{tot_kinds['output']:,.2f}", pct(tot_kinds["output"], grand)])
    L.append(md_table(["category", "tokens introduced", "cost $", "share of total"], rows))
    L.append("\n## Cost by agent type\n")
    rows = []
    for t, v in sorted(by_type.items(), key=lambda kv: -sum(kv[1][k] for k in ("fresh", "cache_write", "cache_read", "output"))):
        tc = sum(v[k] for k in ("fresh", "cache_write", "cache_read", "output"))
        rows.append([t, v["agents"], v["requests"], f"{tc:,.2f}", pct(tc, grand), pct(v["output"], tc)])
    L.append(md_table(["type", "agents", "requests", "cost $", "share", "output share"], rows))
    L.append("\n## Cost by model\n")
    rows = []
    for m, v in sorted(by_model.items(), key=lambda kv: -sum(kv[1][k] for k in ("fresh", "cache_write", "cache_read", "output"))):
        tc = sum(v[k] for k in ("fresh", "cache_write", "cache_read", "output"))
        rows.append([m, v["requests"], f"{tc:,.2f}", pct(tc, grand), pct(v["output"], tc)])
    L.append(md_table(["model", "requests", "cost $", "share", "output share"], rows))
    L.append("\n## Duplicate reads\n")
    L.append(md_table(["", "tokens", "attributed cost $", "share of Read cost"], [
        ["all Read results", f"{gdup['read_tokens']:,.0f}", f"{gdup['read_cost']:,.2f}", pct(gdup["read_cost"], gdup["read_cost"])],
        ["re-read, same agent", f"{gdup['dup_same_tokens']:,.0f}", f"{gdup['dup_same_cost']:,.2f}", pct(gdup["dup_same_cost"], gdup["read_cost"])],
        ["re-read, path read earlier by another agent", f"{gdup['dup_other_tokens']:,.0f}", f"{gdup['dup_other_cost']:,.2f}", pct(gdup["dup_other_cost"], gdup["read_cost"])],
        ["of which exact repeat (same offset/limit, same agent)", f"{gdup['exact_tokens']:,.0f}", f"{gdup['exact_cost']:,.2f}", pct(gdup["exact_cost"], gdup["read_cost"])],
    ]))
    dupc = gdup["dup_same_cost"] + gdup["dup_other_cost"]
    L.append(f"\nDuplicate reads (either kind) are {pct(dupc, gdup['read_cost'])} of Read cost and {pct(dupc, grand)} of total cost.\n")
    L.append("## Share of cost before the first Edit/Write\n")
    rows = [[t, v[0], pct(v[1], v[2]), f"{v[3] / v[0]:.1f}"] for t, v in sorted(pe.items(), key=lambda kv: -kv[1][2])]
    L.append(md_table(["agent type (with edits)", "agents", "cost share before first edit", "avg requests before"], rows))
    allpe = [sum(v[0] for v in pe.values()), sum(v[1] for v in pe.values()), sum(v[2] for v in pe.values())]
    nonmain = [v for t, v in pe.items() if t != "main"]
    nm = [sum(v[0] for v in nonmain), sum(v[1] for v in nonmain), sum(v[2] for v in nonmain)]
    L.append(f"\nAll agents with edits: {pct(allpe[1], allpe[2])}. Subagents only: {pct(nm[1], nm[2])}.\n")
    L.append("## Top files by attributed read cost\n")
    rows = [[p, v["reads"], len(v["agents"]), len(v["sessions"]), f"{v['tokens']:,.0f}", f"{v['cost']:.2f}"] for p, v in tf[:20]]
    L.append(md_table(["path", "reads", "agents", "sessions", "tokens", "cost $"], rows))
    L.append("\n## Per-session trend\n")
    rows = []
    for s in sessions:
        t, sk, dp = s["total"], s["kinds"], s["dup"]
        rows.append([s["start"][:10], s["id"][:8], (s["title"] or "")[:40], len(s["agents"]), s["nreq"], f"{t:.2f}", pct(sk["output"], t),
                     pct(s["cat"].get("start_overhead", 0), t), pct(dp["read_cost"], t), pct(dp["dup_same_cost"] + dp["dup_other_cost"], t)])
    L.append(md_table(["date", "session", "title", "agents", "requests", "cost $", "output", "start overhead", "reads", "dup reads"], rows))
    L.append("\n## Approximations\n")
    L.append(APPROXIMATIONS)
    with open(os.path.join(a.out, "summary.md"), "w", encoding="utf-8") as f:
        f.write("\n".join(L))
    print(f"total ${grand:,.2f}; input share {pct(ginput, grand)}; sum-check discrepancy {100 * disc:+.2f}%")


if __name__ == "__main__":
    main()
