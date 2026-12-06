# Stream model review

PR #977 keeps writes to buffers reachable from FILE, including buffers
attached through fmemopen or setvbuf. Its stream hook must not be treated
as writing nothing in loop summaries: that would lose those writes and
errno effects.

The proposed old-main loop regression could not be reproduced. Exact
PR base b86aa7fd and main 2cb2818a already reject the fputs model's volatile
first-byte load in loopWrites. The new nested-loop control stays UNKNOWN
in both widths on the base and old PR. A direct analysis test rejects the
stream hook. Supporting these summaries is new capability, tracked in
#1004; this review does not claim to restore a supported shortcut.

The comments now distinguish descriptor seeks, narrow stream effects and
the wider fflush fallback. The shared fixture identifies the OP 4/5 runs
in lib_flush_wide_effects.c and explains the C-locale conversion failure
before %n. New locked fflush tests cover a specific stream and NULL in
32/64 bits, after overwriting the attached buffer to isolate flush writes.
All four native controls reach the expected assertion failure.

After normally merging current main, all targets and models build. The
own suite has 2299 passes and four existing skips; 23 focused configurations
and 17 active imported controls pass. Model bitcodes are unchanged by the
comment edits. fileno's errno change on success remains a sound, loose
choice permitted by POSIX.

The original coreutils screen had 13 memory-task OOM-to-timeout changes
and seven in the opposite direction: 127 to 133 timeouts was a net count,
not six lost answers. All 17 completed answers matched. Its collector
had discarded verifier output, so it supplied no per-phase explanation.
The tasks originated from [the nightly run][run].

A bounded rerun of exactly those 20 tasks retained full output. It reused
the original b86aa7fd/8e5c47e8 artifacts, model hashes, flags and paired
performance-core policy: 60 CPU seconds, 6 GiB and at most three pairs.
All 40 endpoints are capped: base has eight timeouts and 12 OOMs; head has
13 timeouts and seven OOMs. No capped CPU/RSS ratios or answer gain apply.

Seventeen pairs share completed bounds 1, 3 and 7 with the same check
counts, about 0.001--0.002 seconds of WALK and rounded-zero SOLVE; they then
stop during WALK at bound 11. Those trivial prefixes establish no neutral
cost. Nohup's completed WALK at bound 1 rises from 9.245 to 31.738 seconds,
with 169 versus 179 checks. The two tail tasks complete base WALK 1 in
23.950/26.641 seconds, while head WALK 1 is unfinished. Their cost remains
a concern; unequal checks and unfinished phases prevent equal-work claims.

A single user-cycle profile was denied by perf_event_paranoid=4. No host
configuration changed. One diagnostic copy of exact old-head walker then
timed named hook spans without changing state, guards or solver calls.
Only that copied object/archive was rebuilt; original source, ELF, archive
and models stayed hash-identical. The one nohup run finishes WALK 1 in
27.151 seconds with 179 checks, then runs out of memory in SOLVE.

All 74 hook spans complete. Combined process CPU is 2.271059 seconds:
fputs four calls total 0.001000, fseeko 14 total 0.463946, and fflush 56
total 1.806113; the largest span is 0.111980. This includes encoding,
havocCall and errno, not exclusively pointer-graph construction. CPU spans
and WALK wall time use different clocks. These spans do not isolate
downstream formula/provenance costs; the WALK concern remains unresolved.
No speculative fast path was adopted.

Follow-up issues: #1004 tracks safe stream summaries; #971 retains the
remaining libc-model scope and measured cost question.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
