# Session 155: where the orchestrator context goes

Subject: main orchestrator session `5746d45d`, 2026-12-05 12:18-13:52 (transcript `5746d45d-8f7a-4116-bcd2-38b8ca1f465d.jsonl`, 1,870,538 bytes), model claude-opus-5-5, 47 API calls, 13 subagents launched (one is this measurement run, one `SendMessage` continuation). Snapshot taken with 3 agents (S1b-1, S1b-2, this one) still running.

## Method

- **Exact numbers** come from `usage` on each assistant API call: context of a call = `input_tokens + cache_read + cache_creation`; output = `output_tokens` (thinking part from `output_tokens_details.thinking_tokens`). Calls are the unique `message.id` values (47); a call that emits several tool_use blocks is one call.
- **Estimated numbers** (category split) use chars/4 of the transcript content that enters context: tool_result text, user/meta text, hand-back frames (`<agent-message>`), `task-notification` rendered text, Agent/SendMessage `prompt` inputs, assistant text and tool_use inputs. Items are placed at the first API call after their transcript position.
- **Residual.** Raw chars/4 explains 128,975 of 157,999 end-of-session tokens; the 29,024 remainder is shown as its own row. By per-call delta it splits into 13,273 at two calls that added tool schemas / system reminders (call 2 at line 59, 11.1k; call 11 at line 223 after `ToolSearch`, 2.2k) and about 15,751 that is chars/4 underestimating (implied 2.42 chars per token for non-baseline items, calibration factor 1.65). The calibrated column multiplies raw non-baseline item estimates by that factor; it is an inference, not a measurement.
- **Baseline** (everything present at call 1) is exact in total (72,597 tokens); its parts are chars/4 of the attachments recorded before call 1.
- **End context** = context of the last call plus its own output (what the next call would re-send). Cumulative input = sum of per-call context. Weighted cost uses assumed multipliers (cache write 1h = 2.0x, cache read = 0.1x, fresh = 1.0x); transcript shows `ephemeral_1h` writes.
- Subagent hand-back section split: top-level labels (2-space indent) `Status`/`Result`/`Check`/`File` = status/result, `Files` = file lists, `Attention`/`Open decisions` = attention/decisions, anything else (`Findings`, `Proposed split`) = other. Sizes are report text only; the harness frame is counted separately.
- Restated text: the brief is whitespace-normalised and every 40-char window is tested against the normalised text of all hand-back reports delivered before the brief; covered chars are the union. Shared identifiers = distinct backticked strings in the brief that occur in an earlier report. Sentence-level restatement = sentences with at least 2 shared backticked identifiers.

## 1. Context composition

**Totals.** Call 1 context 72,597; last call context 157,597 + output 402 = **157,999 tokens at end**. Growth after baseline: 85,402 tokens over 46 calls (mean 1,857 per call).

| Category | Est. tokens (chars/4) | Share of end context | Calibrated tokens | Method |
|---|---:|---:|---:|---|
| Baseline at call 1 (system prompt, tools, rules, CLAUDE.md, listings, first user prompt) | 72,597 | 45.9% | 72,597 | exact (usage of call 1) |
| File reads (Read results) | 8,272 | 5.2% | 13,662 | chars/4 |
| Tool outputs: shell (git, check logs) | 4,030 | 2.6% | 6,655 | chars/4 |
| Tool outputs: Glob/Grep | 988 | 0.6% | 1,632 | chars/4 |
| Tool outputs: other (plan, ToolSearch, ...) | 128 | 0.1% | 212 | chars/4 |
| Subagent reports: hand-back body | 5,807 | 3.7% | 9,590 | chars/4 |
| Subagent reports: hand-back harness frame | 3,070 | 1.9% | 5,069 | chars/4 |
| Subagent reports: task notifications | 3,977 | 2.5% | 6,568 | chars/4 |
| Subagent plumbing: Agent launch acks | 3,471 | 2.2% | 5,732 | chars/4 |
| My briefs (Agent + SendMessage inputs) | 6,747 | 4.3% | 6,747 | chars/4 |
| My messages to the user (text blocks) | 1,521 | 1.0% | 1,521 | chars/4 |
| My other tool calls (commands, paths) | 1,588 | 1.0% | 1,588 | chars/4 |
| Thinking + unattributed output | 16,189 | 10.2% | 16,189 | output_tokens minus visible; exact thinking_tokens sum = 4,999 |
| User messages (after the first) | 539 | 0.3% | 890 | chars/4 |
| Harness meta (tools-used reminders) | 51 | 0.0% | 85 | chars/4 |
| Residual: tool schema additions / reminders (calls 2 and 11) | 13,273 | 8.4% | 13,273 | delta method |
| Residual: chars/4 underestimate on non-baseline items | 15,751 | 10.0% | 0 | delta method (folded into calibrated column) |
| **Total** | 157,999 | 100% | 162,010 | calibrated column sums to the exact total within 4,011 |

**Subagent-related total (reports + frames + notifications + acks + my briefs):** 23,072 est. tokens = 14.6% of end context; of the non-baseline growth (85,402) that is 27.0%. Hand-back body alone (the report text) is 6.8% of growth; harness wrapping around it (frame + notification + ack) is 10,518 tokens, 1.8x the report text.

### Baseline parts (chars before call 1)

| Part | Chars | Est. tokens |
|---|---:|---:|
| system prompt (3 blocks) | 33,055 | 8,264 |
| tool schemas (shape JSON, 1st request) | 128,511 | 32,128 |
| session-start hook rules (hook stdout) | 22,428 | 5,607 |
| hook additional context | 2,269 | 567 |
| CLAUDE.md + memory (instructions) | 8,446 | 2,112 |
| skill_listing | 20,414 | 5,104 |
| deferred_tools_delta | 9,000 | 2,250 |
| agent_listing_delta | 7,468 | 1,867 |
| mcp_instructions_delta | 5,276 | 1,319 |
| environment, model, session_context, date, credential_org | 1,790 | 448 |
| first user prompt | 855 | 214 |
| sum | 239,512 | 59,878 |

Call 1 usage: cache_read 45,457 (prefix reused from cache, consistent with system prompt + tool schemas = 161,566 chars, 3.55 chars/token), cache_creation 27,138 (the rest: rules, CLAUDE.md, listings, prompt = 77,946 chars, 2.87 chars/token). The measured baseline is 45.9% of the end context.

## 2. Subagent reports (hand-backs)

| Agent (task) | Report chars | Frame chars | Status/result | File lists | Attention/decisions | Other | Est. tokens body+frame |
|---|---:|---:|---:|---:|---:|---:|---:|
| a4820c E4 mapping slice | 1,934 | 1,206 | 457 | 0 | 929 | 549 | 785 |
| acc55f E3 steps 4-6 implementation | 2,335 | 1,206 | 688 | 1,106 | 542 | 0 | 885 |
| a36eed S1a mapping slice | 2,049 | 1,206 | 119 | 0 | 583 | 1,348 | 814 |
| a678dc S1a-1 AiSetup and controller shell | 2,678 | 1,206 | 492 | 1,526 | 661 | 0 | 971 |
| a028eb E4a sim+data implementation | 2,596 | 1,206 | 1,567 | 0 | 1,030 | 0 | 950 |
| a984c2 S1a-2 AI script import | 2,836 | 1,206 | 535 | 1,211 | 1,091 | 0 | 1,010 |
| a5e55e E4b content and scenarios | 2,359 | 1,424 | 580 | 1,075 | 705 | 0 | 946 |
| ac6518 E4c importer P7/P8 | 2,335 | 1,206 | 413 | 948 | 975 | 0 | 885 |
| afe9fc S1a-3 AI groups walk to positions | 2,905 | 1,206 | 1,727 | 0 | 1,179 | 0 | 1,028 |
| a65442 S1b mapping slice | 1,201 | 1,206 | 182 | 0 | 517 | 503 | 602 |
| **Total (10 reports)** | 23,228 | 12,278 | 6,760 | 5,866 | 8,212 | 2,400 | 8,876 |
| share of report text | | | 29.1% | 25.2% | 35.3% | 10.3% | |

Mean report 2,323 chars (~581 tokens); the harness adds a frame of 1,228 chars per report plus a task-notification of about 1,591 chars and a launch ack of 1,068 chars. Mapping reports (researcher: a4820c, a36eed, a65442) carry Proposed split / Open decisions; implementer reports carry Files + Attention.

## 3. Briefs: restatement of earlier reports vs pointers to files

| Line | Target | Brief chars | Earlier reports available | Chars covered by 40+ char overlap | Shared backticked ids / brief ids | Sentences with >=2 shared ids (chars) | .md pointers (map/handover) |
|---:|---|---:|---:|---:|---:|---:|---|
| 93 | Agent E3 steps 4-6 implementation | 1,686 | 0 | 0 (0.0%) | 0/20 | 0 (0.0%) | 1 of 2: e3b-handover.md |
| 94 | Agent E4 mapping slice | 1,856 | 0 | 0 (0.0%) | 0/11 | 0 (0.0%) | 1 of 2: e4-map.md |
| 151 | Agent E4a sim+data implementation | 2,279 | 1 | 108 (4.7%) | 12/20 | 316 (13.9%) | 2 of 3: e4-map.md, e4a-handover.md |
| 223 | SendMessage (continue E4a) | 286 | 2 | 68 (23.8%) | 1/2 | 0 (0.0%) | 2 of 2: e4-map.md, e4-map.md |
| 224 | Agent S1a mapping slice | 2,162 | 2 | 0 (0.0%) | 3/15 | 108 (5.0%) | 1 of 2: s1a-map.md |
| 272 | Agent S1a-1 AiSetup and controller shell | 1,952 | 3 | 0 (0.0%) | 10/15 | 274 (14.0%) | 2 of 2: s1a-map.md, s1a1-handover.md |
| 354 | Agent S1a-2 AI script import | 2,437 | 4 | 168 (6.9%) | 21/31 | 818 (33.6%) | 2 of 2: s1a-map.md, s1a2-handover.md |
| 399 | Agent E4b content and scenarios | 2,266 | 5 | 198 (8.7%) | 20/28 | 1150 (50.8%) | 2 of 3: e4-map.md, e4b-handover.md |
| 557 | Agent E4c importer P7/P8 | 2,353 | 7 | 140 (5.9%) | 7/16 | 279 (11.9%) | 2 of 3: e4-map.md, e4c-handover.md |
| 558 | Agent S1a-3 AI groups walk to positions | 2,592 | 7 | 42 (1.6%) | 18/28 | 860 (33.2%) | 2 of 2: s1a-map.md, s1a3-handover.md |
| 704 | Agent S1b mapping slice | 2,005 | 9 | 44 (2.2%) | 9/19 | 210 (10.5%) | 1 of 2: s1b-map.md |
| 752 | Agent S1b-1 scenario AI harness | 1,341 | 10 | 52 (3.9%) | 11/20 | 513 (38.3%) | 2 of 2: s1b-map.md, s1b1-handover.md |
| 753 | Agent S1b-2 AI fill rule | 1,388 | 10 | 135 (9.7%) | 5/13 | 0 (0.0%) | 2 of 3: s1b-map.md, s1b2-handover.md |
| **Total** | | 24,603 | | 955 (3.9%) | | 4528 (18.4%) | |

All 13 briefs (excluding this measurement brief) total 24,603 chars, ~6,151 tokens. Verbatim 40+ char restatement is 3.9% of brief text; sentences built around identifiers taken from earlier reports are 18.4%. Every implementer brief names its map and/or handover file; no implementer brief lacked a file pointer. The 3 mapping briefs name only the file they are to write.

## 4. Subagent token use

Reads = tool_result chars/4 inside the subagent transcript, split by what was read: map/handover = path contains `-recon`; doc = other `.md`, `docs\`, `.claude\heliotrop`; code = everything else read or searched. Shell = Bash/PowerShell output. Cum input = sum of per-call context (everything re-sent); New = input + cache_write; Final ctx = `subagent_tokens` from the task notification (total at stop); first call ctx = system + protocol skill + brief.

| Agent | Type / model | Calls | Final ctx | Cum input (re-sent) | New (in+cache write) | Output | First call ctx | Map/handover reads | Doc reads | Code reads/search | Shell | Doc+map share of read tokens |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| a36eed S1a mapping slice | researcher / sonnet | 12 | 75,170 | 567,435 | 69,130 | 14,103 | 11,213 | 0 | 8,570 | 21,657 | 0 | 28% |
| a5e55e E4b content and scenarios | implementer / opus | 47 | 86,972 | 2,949,189 | 78,166 | 22,280 | 14,305 | 3,777 | 0 | 18,567 | 5,990 | 17% |
| a028eb E4a sim+data implementation | implementer / opus | 58 | 113,118 | 4,364,251 | 104,120 | 29,188 | 14,237 | 3,560 | 3,572 | 24,554 | 4,980 | 23% |
| a4820c E4 mapping slice | researcher / sonnet | 16 | 112,744 | 1,132,658 | 111,919 | 15,066 | 11,068 | 6,537 | 10,155 | 31,864 | 0 | 34% |
| aa98f4 S1b-2 AI fill rule (running at snapshot) | implementer / opus | 11 | 53,748* | 398,475 | 45,883 | 13,893 | 13,985 | 5,988 | 0 | 8,462 | 1,868 | 41% |
| a678dc S1a-1 AiSetup and controller shell | implementer / opus | 25 | 61,687 | 1,189,492 | 52,627 | 13,397 | 13,843 | 4,780 | 3,572 | 5,733 | 3,128 | 59% |
| acc55f E3 steps 4-6 implementation | implementer / opus | 23 | 64,682 | 1,121,734 | 63,697 | 10,456 | 13,714 | 586 | 3,576 | 17,867 | 1,524 | 19% |
| a984c2 S1a-2 AI script import | implementer / opus | 43 | 94,875 | 2,746,028 | 85,708 | 23,662 | 14,073 | 4,809 | 3,572 | 10,195 | 12,996 | 45% |
| ad94b8 S1b-1 scenario AI harness (running at snapshot) | implementer / opus | 31 | 101,683* | 2,127,552 | 93,818 | 15,750 | 13,624 | 4,921 | 6,990 | 31,540 | 166 | 27% |
| ac6518 E4c importer P7/P8 | implementer / sonnet | 28 | 73,684 | 1,407,692 | 72,667 | 17,170 | 14,346 | 2,349 | 0 | 3,895 | 15,968 | 38% |
| a65442 S1b mapping slice | researcher / sonnet | 16 | 84,831 | 838,556 | 84,312 | 17,405 | 11,190 | 0 | 13,507 | 19,933 | 0 | 40% |
| afe9fc S1a-3 AI groups walk to positions | implementer / opus | 49 | 95,634 | 3,150,521 | 86,590 | 24,804 | 14,068 | 4,808 | 3,572 | 16,332 | 6,186 | 34% |

`*` peak context seen so far (agent still running).

**Totals over the 10 finished agents.** Cum input 19,467,556, output 187,531, final-context sum 863,397. For comparison the main session used cum input 5,902,330 over 47 calls.

### Briefs pointing to a mapping file vs not

| Group | Agents | Mean calls | Mean final ctx | Mean cum input | Mean doc+map reads (tok) | Mean code reads+search (tok) |
|---|---:|---:|---:|---:|---:|---:|
| implementer, brief points to map + handover | 6 | 42 | 87,662 | 2,634,529 | 6,395 | 13,213 |
| implementer, brief points to handover only (E3) | 1 | 23 | 64,682 | 1,121,734 | 4,163 | 17,867 |
| researcher mapping slices (no input map; they write it) | 3 | 15 | 90,915 | 846,216 | 12,923 | 24,485 |

No implementer brief lacked a map or handover pointer, and the only handover-only implementer (E3) is a single agent on a different task, so the data cannot separate the effect of a pointer from task size. Within implementers, cost tracks the number of edit/check cycles (calls 11-58, shell output 0.5k-64k chars), not the pointer.

Implementer reads of docs/maps vs code, per agent (tokens, chars/4): see table above; across finished implementers doc+map reads are 42,536 vs code reads+search 97,142 (30% docs). Across researchers: doc+map 38,769 vs code 73,454 (35% docs).

## 5. Re-sent cost of the main session

Cumulative input (sum of context over 47 calls): **5,902,330 tokens**; cache_read 5,790,070 (98.1%), cache_write 112,138 (1.9%), fresh input 122; output 26,045. Mean context per call 125,581. Weighted input-equivalent (write 2.0x, read 0.1x): 803,405, of which cache_write is 27.9%.

| Category | Tokens x calls re-sent (raw est.) | Share of cumulative input | Weighted cost share |
|---|---:|---:|---:|
| baseline (system+tools+rules+first prompt) | 3,412,059 | 57.8% | 48.9% |
| thinking + overhead (output_tokens - visible) | 391,728 | 6.6% | 8.7% |
| file reads | 370,840 | 6.3% | 6.6% |
| my briefs (Agent/SendMessage inputs) | 150,854 | 2.6% | 3.5% |
| subagent reports: report body | 140,756 | 2.4% | 3.1% |
| task notifications | 93,099 | 1.6% | 2.1% |
| shell output (git, check logs) | 82,591 | 1.4% | 2.0% |
| Agent launch ack | 74,493 | 1.3% | 1.7% |
| subagent reports: harness frame | 73,203 | 1.2% | 1.6% |
| my other tool calls (commands, read args) | 39,120 | 0.7% | 0.9% |
| code search (Glob/Grep) | 44,005 | 0.7% | 0.8% |
| my messages to user (text) | 24,439 | 0.4% | 0.6% |
| user messages | 4,209 | 0.1% | 0.2% |
| other tool results | 4,171 | 0.1% | 0.1% |
| harness meta (tools-used etc.) | 2,047 | 0.0% | 0.0% |
| Unattributed (residual tokens x calls) | 994,716 | 16.9% | 19.3% |
| **Total** | 5,902,330 | 100% | 100% |

**Subagent-related share (briefs + report bodies + frames + notifications + acks):** raw 532,405 of 5,902,330 = 9.0%; calibrated by x1.65 on the non-brief items = 13.2%; weighted cost share 12.1%. Report bodies alone: 2.4% of cumulative input. Baseline alone: 57.8%.

### Per-agent re-send cost in the main session

Brief enters context after the call that wrote it; report, frame, notification and ack at the next call. Calls re-sending = calls remaining at that point. Cost = est. tokens x calls re-sent.

| Agent | Brief tok | Report+frame tok | Notification+ack tok | Calls re-sending report | Re-sent tokens: brief | Re-sent: report+frame | Re-sent: notification+ack | Total re-sent |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| a028eb E4a sim+data implementation | 570 | 950 | 664 | 28 | 22,790 | 26,614 | 21,386 | 70,790 |
| a36eed S1a mapping slice | 540 | 814 | 615 | 34 | 19,458 | 27,668 | 21,096 | 68,222 |
| a4820c E4 mapping slice | 464 | 785 | 642 | 41 | 19,488 | 32,185 | 26,224 | 77,897 |
| a5e55e E4b content and scenarios | 566 | 946 | 663 | 21 | 13,596 | 19,861 | 14,719 | 48,176 |
| a65442 S1b mapping slice | 501 | 602 | 615 | 3 | 2,005 | 1,805 | 1,764 | 5,574 |
| a678dc S1a-1 AiSetup and controller shell | 488 | 971 | 605 | 31 | 16,104 | 30,101 | 18,944 | 65,148 |
| a984c2 S1a-2 AI script import | 609 | 1,010 | 616 | 23 | 17,668 | 23,242 | 15,426 | 56,336 |
| ac6518 E4c importer P7/P8 | 588 | 885 | 661 | 11 | 7,647 | 9,738 | 7,411 | 24,796 |
| acc55f E3 steps 4-6 implementation | 422 | 885 | 618 | 39 | 17,703 | 34,525 | 24,533 | 76,761 |
| afe9fc S1a-3 AI groups walk to positions | 648 | 1,028 | 619 | 8 | 8,424 | 8,222 | 5,935 | 22,581 |
| **Total** | 5,397 | 8,876 | 6,317 | | 144,884 | 213,960 | 157,437 | 516,280 |

Per finished subagent the main session re-sends on average 51,628 raw-estimated tokens (8.7% of cumulative input in total); the same agent consumed on average 1,946,756 cum input on its own.

## What the numbers show

- The context is 157,999 tokens at the end, of which 72,597 (45.9%) was already there at call 1 (system prompt, tool schemas, hook rules, CLAUDE.md, listings); the 85,402 tokens of growth over 46 calls are the part the session itself added.
- Of the growth, subagent traffic (briefs, report bodies, frames, notifications, launch acks) is about 23k estimated tokens (27%); file reads are 8.3k raw (about 14k calibrated), thinking and unattributed output 16.2k (thinking_tokens alone: 5.0k), shell output 4.0k, my messages to the user 1.5k.
- The report text itself is only 5.8k of that; the harness wrapping around the 10 reports (frame, notification, launch ack) is 10.5k, 1.8x the report text. Report text splits 29% status/result, 25% file lists, 35% attention/decisions, 10% other.
- Briefs total about 6.2k tokens; 3.9% of their characters repeat 40+ chars of an earlier report verbatim and 18.4% sit in sentences built on identifiers from earlier reports (up to 51% for E4b); every implementer brief names a map and/or handover file.
- Re-sending: cumulative input is 5.90M tokens over 47 calls (98.1% cache read); the call-1 baseline is 57.8% of it, subagent traffic 9.0% raw to 13.2% calibrated (12.1% of weighted cost), report bodies alone 2.4%.
- Subagents used 19.5M cumulative input across the 10 finished runs (mean 1.9M, 11-58 calls); doc and map reads are 30% of implementer read tokens (35% for researchers). No implementer brief lacked a file pointer, so pointer versus no pointer cannot be compared from this data.

