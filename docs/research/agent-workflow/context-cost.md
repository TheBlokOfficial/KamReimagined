# Agent context cost: investigation

Date 2026-11-08, data up to commit `068fbb8`. Question from the user: is ~90% of a session's cost subagents reading the
same context (documents and existing code) and only ~10% real work, can it be cut sharply, and is the code built from
blocks that let an agent work without knowing its neighbours?

**Verdict.** The 90/10 split holds for token *volume*, not for *cost*. Weighted by price, about half of the money buys
the agents' own work (generation and carrying their own output). About a third buys reading project material and a
sixth buys the fixed start-up context of each agent. Existing code (sources, tests, grep) is about 18% of the total.
Duplicate reading, the same file read again by the same or another agent in one session, is 14.6% of the total and is the
most cuttable item. A realistic saving from all measures below is 15–20% of the cost, not a factor of several. The code
is modular between modules but not inside `sim`: one `World` aggregate (`world.hpp` 962 lines, included by 82 files)
makes every simulation change read about 6000 lines of headers and the bodies of neighbouring `World` methods.

## Data and method

**Data.** All 61 surviving session transcripts in the Claude Code project store, 2026-10-21 to 2026-11-08 (sessions
16–69; older ones were purged by the client), with their 514 subagents and 13,524 API requests. Costs are list API
prices from [pricing.json](../../../tools/agent_usage/pricing.json) (Opus 5.5 $4/$20 per MTok, cache read $0.20; Sonnet
5.5 $2/$10; Haiku 5.5 $0.10/$0.50). The total is $561. That is a relative measure of usage, whatever the plan
that pays for it. A typical implementation session costs $9–17.

**Tools.** [analyze_transcripts.py](../../../tools/agent_usage/analyze_transcripts.py) prices every request and
attributes the input side to the blocks that entered the context. Each block (a file read, a grep result, the agent's
own message) is charged one cache write plus a cache read for every later request it is carried through. The attributed
sum matches the measured input cost within 0.34%.
[code_metrics.py](../../../tools/agent_usage/code_metrics.py) measures sizes, include closures, doc-comment coverage,
function lengths and git co-change. Their summaries are in [data/](data/). The qualitative look at why implementers read
is in [read-reasons.md](read-reasons.md) (6 G2 implementers).

**Approximations.** Block sizes are estimated from characters, thinking blocks (redacted in transcripts) from their token counts. Duplicate reads
are matched by path, not line range. See the end of [transcripts-summary.md](data/transcripts-summary.md).

## Where the money goes

**By token kind.** Cache reads are 35.9%, cache writes 32.7%, output 31.4% and uncached input ~0%. In tokens, the input
side is about 99% of the volume: roughly a billion cache-read tokens against about ten million output tokens. That
is where the 90% impression comes from. A cache read of Opus 5.5 costs 1/100 of an output token, so carrying context
is cheap per token and expensive only through volume. Writing new content into the cache (the first time a file is
read) costs 1.25–2× the input price and makes up a third of the bill.

**By what the money buys** (share of total cost):

| group | items | share |
|---|---|---|
| Own work | output 31.4, carried own text/thinking 7.4, tool-call inputs 3.5, edit/write inputs 3.2, subagent returns 2.1 | 47.6% |
| Fixed start-up | per-agent system prompt, tools, CLAUDE.md, skills, brief 13.9, reminders and hooks 2.0 | 16.0% |
| Reading the project | docs 7.6, grep/glob 6.6, `src/` non-header 5.3, `.claude/` config 5.2, `src/` headers 3.5, tests 2.4, git 1.9, Remake reference 1.5, build output, other 1.6 | 35.6% |

Existing code is the `src/` and test reads plus most of grep: about 18%. Documents and engine configuration: about 13%.

**By agent type.** The main session (orchestrator) costs 30.8%, implementers 47.7%, researchers 11.3%, reviewers 6.8%,
the rest 3.4%. In the main session, start-up context is 23% of its cost. Its hook rules, tool lists and
CLAUDE.md are carried through ~47 turns. In implementers the split is: output 34%, code reads and grep 28%,
start-up 9–11%, docs 4–6%.

**Duplicate reads.** Of all Read cost, 14.2% re-reads a file the same agent already read and 42.6% reads a file
another agent of the same session already read. That is 56.8% of Read cost and 14.6% of the total. The share stays at 13–17%
per implementation session through the whole period. The rule from session 59 (a mapping slice before each `sim`
implementation slice) did not lower it. The six analysed briefs with a map read as much as those without (87–142k vs
79–142k chars before the first edit), and briefs carrying both an extract and a pointer led to the source being read
anyway. The most read files:

| file | reads | sessions | cost |
|---|---|---|---|
| `.claude/project.md` (old engine notes, removed in `9ec5af7`) | 312 | 39 | $19.61 |
| `src/sim/include/kr/sim/world.hpp` | 226 | 45 | $4.58 |
| `src/sim/src/world.cpp` | 333 | 32 | $3.93 |
| `src/sim/include/kr/sim/unit.hpp` | 194 | 40 | $3.87 |
| `docs/roadmap.md` | 88 | 56 | $3.86 |
| `src/sim/src/group_order.cpp` | 205 | 22 | $3.12 |
| `.claude/heliotrop/contract.md` | 81 | 14 | $2.85 |

**Before the first edit.** Implementers spend 42–44% of their cost before their first Edit/Write, ~14 requests. In the
six analysed G2 implementers, that pre-edit reading splits into: neighbour behaviour 33%, conventions and tests to
imitate 21%, state and types 18%, locating the place 10%, contract and git 8%, the mandated spec 7%, and re-reading what
the brief already gave 4%. Locating, which maps answer, is the small part. Understanding neighbours and conventions is
the large part.

## Is the code built from blocks

**Between modules: yes.** Module boundaries are enforced by CMake, `core`/`platform`/`data` `.cpp` files pull 220–650
header lines, functions are short (1887 functions, 11 over 100 lines, none over 200), and a feature commit touches a
median of 4 source files (p90 9). 68 of 312 cross a module boundary.

**Inside `sim`: no.** The simulation is one `World` aggregate: its state is in `world.hpp` (962 lines, 101 changes,
included by 82 files) and its behaviour is `World::` methods spread over many files (`World::updateLogistics` in
`logistics.cpp`, house lifecycle in `world.cpp`). A median `sim` `.cpp` pulls 5932 header lines, a `game` `.cpp` 7092
(`application.cpp` 11,249). `world.hpp`/`world.cpp` co-change in 57 commits and were read by 5–6 of the 6 analysed
implementers. Guards such as `buildState != Done` are repeated in `logistics.cpp`, `delivery_target.cpp` and
`deliver.cpp` instead of one accessor, and there is no free-neighbour query in `occupancy.hpp`. Each new movement rule
re-reads ~50k chars of `unit_interaction.cpp`, `unit_walk.cpp` and `pathfinder.cpp`. Doc comments cover 72% of `sim`
public declarations, 40–51% in `core`, `data`, `platform`, `ui`. No module has an interface document; the documents that
name headers are code maps pinned to old commits.

## Recommendations

Ranked by expected saving of total cost. The estimates are inferences from the shares above, not measurements.

**1. Briefs that end duplicate reading (≈5–8%).** The implementer brief carries the exact excerpts it needs, with line
ranges, and says these are current and need not be re-read. A pointer is given only where no extract is pasted, never
both. The separate mapping slice is dropped for slices within one subsystem, because it adds a reader without removing
reads. A mapper is kept only where it returns extracts that replace reads. Parallel slices in one session share one
mapping return instead of each re-reading the same files.

**2. Subsystem interface cards (≈3–5%).** One short current document per `sim` subsystem (logistics, construction,
movement, combat, houses) and for `game`, ~1–2k tokens each. Each card gives the state it owns and where it lives, the
functions to call and their guarantees, the guards and invariants, the place to hook new behaviour, and the test recipe
(scenario vocabulary, which test file to extend). [read-reasons.md](read-reasons.md) estimates that such cards would
replace about a third of pre-edit reading: locating, state and types, and most conventions. They do not replace reading
the bodies being edited. Cards need upkeep: `doc-writer` already runs when an API changes.

**3. Splitting the `World` aggregate (≈2–4% directly, more as `sim` grows).** Move state groups out of `world.hpp` into
subsystem headers with `World` as a thin owner, and split `world.cpp` by concern (house lifecycle, load invariants, save
visitation). Add one slot/build-state accessor for the repeated guards and a free-neighbour query in `occupancy.hpp`.
This shrinks the closure of every `sim` file and the neighbour reading in the "state and types" and "neighbour
behaviour" classes. It is also what makes recommendation 2 stable, because a card then describes one header. It is an
architecture change: design note, review and ADR first, then refactoring slices.

**4. Cheaper start-up (≈2–3%).** Each agent starts with ~16.5k tokens. Fewer, well-filled slices per session save
whole start-ups: 514 agents × ~$0.15. In the main session, the start-up block carried through every turn is worth
trimming: rules already in CLAUDE.md, long tool lists. Briefs should not ask subagents to read files that are already
injected.

**5. Smaller search and test reads (≈1–2%).** Grep is 6.6% of the total. Briefs and the protocol should prefer
`files_with_matches` and `head_limit` over content dumps. The test recipe in the card replaces reading whole test files
for imitation (one analysed agent read ~40k chars of tests to add 3–4 cases).

**What stays.** About half the cost is the agents' own generation and its carry-through, and the edited code must be read
in any case. Even with all five measures, the per-session cost falls by about a sixth to a fifth. Below that, the levers are
model choice and slice count, not context.

**Outcome (2026-11-08).** The user asked for only what is safe. Recommendation 1 and the search part of 5 are adopted
as brief rules in the workflow contract. The mapping slice is kept but returns excerpts that replace reads. Recommendations 2–4
are in the [backlog](../../backlog.md) until a re-measurement shows whether they are still worth their risk.

**Re-measuring.** Run `python tools/agent_usage/analyze_transcripts.py --projects
C:\Users\TheBlok\.claude\projects\D--Projekty-KamReimagined --out <dir>` after a few sessions and compare the duplicate
share, the pre-edit share and the reading group with this report. The client purges old transcripts, so keep a copy of
`summary.md` per checkpoint in [data/](data/).
