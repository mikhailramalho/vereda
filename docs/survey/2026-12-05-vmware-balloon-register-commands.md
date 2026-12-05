# VMware balloon register commands

This partial #912 change handles only the legacy VMware balloon GET_TARGET
and GUEST_ID register exchanges. It does not implement ordinary port I/O in
general, START, LOCK, UNLOCK or arbitrary hypervisor commands. The two original
LDV tasks still stop at START; no whole-task gain or closure of #912 is claimed.

## Contract and implementation

The old revision is `25febe36d7aedef77d4ed599212eefa073e4e3b8`.
[Linux v3.4 vmw_balloon.c][linux] documents GUEST_ID as scalar guest-type
notification and GET_TARGET as a scalar limit/desired-size exchange. Neither
command supplies a guest address or page-frame number. LOCK does lend a page
to the host, while UNLOCK releases it. START resets the connection and page
ownership; its synchronous guest-memory preservation is not established here,
so it deliberately remains unsupported.

The IR rule requires x86_64, AT&T dialect, side effects, the exact raw GNU-as
`inl (%dx)` spelling and the original four-output/four-tied-input constraints.
The return tuple and all four inputs must be i64. AX magic must be constant
0x456c6d6f, DX port constant 0x5670, and CX constant 1 or 4. Labels, prefixes,
modifiers, extra instructions, different types, other ports/magic values and
unproved commands do not qualify. Matching uses the raw asm, avoiding the
shared normalizer's removal of LOCK prefixes.

Only `~{memory}` is removed. Volatility, stack alignment, throwing status and
all other clobbers are retained. The existing walker gives every execution a
fresh full register tuple. It does not reuse tied input values or promise a
status, target, success result or physical-register upper-bit refinement.
There are no new memory objects, external-state registries or walker rules.

[linux]: https://github.com/torvalds/linux/blob/v3.4/drivers/misc/vmw_balloon.c

## Native and regression evidence

Native validation here means assembly and disassembly, not privileged I/O
execution. GCC and Clang with GNU as accept the exact historical template and
emit opcode ED, `inl %dx,%eax`. Clang's integrated assembler rejects this old
parenthesized spelling. The Intel-dialect version, INQ and REP variants reject
assembly. GNU as emits LOCK-prefixed bytes, but the ISA makes LOCK IN invalid;
the new rule rejects that raw form rather than trusting assembler acceptance.

Fifteen focused configurations pass, covering preserved local/global contents,
initialized output fields, fresh tuples across repeated executions, and the
refusal controls. START, LOCK, UNLOCK, unknown/dynamic commands, wrong magic or
port, LOCK/REP prefixes, width changes, extra instructions, Intel dialect and
i386 types remain UNKNOWN. On the exact old build the two feature expectations
fail with UNKNOWN; all thirteen refusal controls pass.

The final own suite selects 1979 tests: 1978 pass, the existing
path_facts_late_branch case skips, and none fail, in 101.40 seconds. The
imported asm/atomic sample selects 43: 12 pass and 31 existing cases skip,
in 2.04 seconds.

## Original corpus and structural audit

The preserved PR #903 manual sweep selected 725 LP64 unreach-call tasks, with
30-second wall and 4-GiB address-space limits. Its timing results are historical
provenance, not new measurements of this change. Separately, Actions run
47245510813 at ebbd4b6d recorded fixture revision
`55691fcec091b80732d047a59aca1a37ac2453c8`. The current workflow uses that pin.
Official GitLab HEAD was `033f2a20c9384f79225e98d060a7b3719d5a66e7`.
All 1450 source/metadata blobs in the 725-task manifest match both revisions;
all tasks remain LP64, and the unreach-call property blob is unchanged.

The new audit compares complete actual post-loader modules from both builds,
after model linking and IR passes, not frontend-kept bitcode. Only the temporary
ModuleID line is excluded from comparison. Of all 725 modules, 723 have equal
SHA256 hashes. Exactly the two vmw_balloon sources differ. Their asm excerpts
show four memory-clobber removals in total, for commands 1 and 4. START, LOCK
and
UNLOCK retain the clobber. All 18 historical guardrail modules also match.

One hisax module is 87,205,191 bytes. The first file-based attempt hit the
64-MiB per-file cap, and a line-based streaming attempt hit a self-imposed
60-second controller cap; incomplete captures were excluded. The final audit
uses chunked hashing, immediate per-item journals and bounded error records,
reusing accepted complete records. Its retry ceiling is 200 seconds and 1 GiB
of streamed bytes, without retaining large IR files. Actual files remain capped
at 64 MiB and child address space at 4 GiB. All 725 final captures completed.

## Paired measurements

The affected originals and historical 18 guardrails are measured after the
final correctness checks, with no overlapping own build or test work. Each
pair uses one recorded CPU in 20-22, with build order alternating. Original
pairs have a 30-second cap; guardrail pairs have a 200-second cap, 6,000,000,000
bytes address space and 64-MiB files. Timed-out or erroneous rows retain their
classification and do not contribute CPU/RSS comparisons. This is not a full
725-task paired runtime sweep.

The first screen completes all 18 pairs with matching verdicts and no censored
rows. Aggregate CPU is 1335.98 seconds old and 1324.21 seconds new (-0.88%);
this is not a speedup claim. The two positive CPU outliers are cases 5 and 18,
which receive reverse-order repeats on their actual recorded cores 21 and 20.

| ID | CPU old/new s | RSS old/new MiB |
| -- | ------------- | --------------- |
| 1 | 98.35/99.32 | 760.7/778.9 |
| 2 | 89.22/89.90 | 772.0/776.9 |
| 3 | 91.88/92.80 | 763.8/773.5 |
| 4 | 109.82/100.74 | 784.5/807.1 |
| 5 | 109.38/116.59 | 293.6/290.4 |
| 6 | 114.22/105.91 | 312.4/301.1 |
| 7 | 103.62/101.05 | 236.4/233.1 |
| 8 | 103.86/102.48 | 869.5/872.1 |
| 9 | 1.38/1.28 | 138.4/138.4 |
| 10 | 0.95/0.94 | 128.7/128.6 |
| 11 | 112.75/116.92 | 254.7/252.9 |
| 12 | 12.61/12.62 | 222.8/228.2 |
| 13 | 111.22/106.44 | 679.2/683.8 |
| 14 | 10.40/10.37 | 169.6/171.6 |
| 15 | 86.46/85.52 | 311.5/309.1 |
| 16 | 7.88/7.93 | 132.4/128.8 |
| 17 | 85.18/81.22 | 724.1/735.5 |
| 18 | 86.80/92.18 | 517.4/547.5 |

IDs identify these exact inputs:

1. `combinations/Problem05_label40+token_ring.02.cil-1.c`
2. `combinations/Problem05_label41+token_ring.01.cil-1.c`
3. `combinations/Problem05_label44+token_ring.02.cil-1.c`
4. `combinations/Problem05_label47+token_ring.01.cil-1.c`
5. `combinations/gcd_1+newton_2_5.i`
6. `combinations/gcd_1+newton_3_5.i`
7. `combinations/gcd_2+newton_3_7.i`
8. `floats-nonlinear/coral-benchmark20.c`
9. `hardness/hardness_kloop_100_1loop_file-46.i`
10. `hardness/hardness_kloop_50_1loop_file-76.i`
11. `hardware-verification-bv/btor2c-lazyMod.brp2.4.prop1-func-interl.c`
12. `neural-networks/log_5_unsafe.c-amalgamation.i`
13. `neural-networks/poly_8_8_8_thresh_3_unsafe.c-amalgamation.i`
14. `neural-networks/softmax_7_unsafe.c-amalgamation.i`
15. `seq-pthread/cs_fib_longer-1.i`
16. `hardness/hardness_kloop_100_1loop_file-172.i`
17. `nla-digbench-scaling/fermat1-ll_valuebound20.c`
18. `uthash-2.0.2/uthash_SFH_test9-2.i`

Inputs 1-17 use the pinned unreach-call property and incremental BMC; all are
ILP32 except input 11, which is LP64. Input 18 keeps its regression's default
64-bit compilation and `--unlimited-k-steps`, without a property-file override.

Both original task pairs remain UNKNOWN at START on both builds. The initial
old-build repro also stops there immediately; no I/O was executed natively.

Reverse repeats use the original recorded core and opposite build order:

| ID | Core | CPU old/new s | RSS old/new MiB |
| -- | ---- | ------------- | --------------- |
| 5 | 21 | 105.57/108.28 | 296.3/286.0 |
| 18 | 20 | 91.07/89.79 | 511.2/515.9 |

Both repeat pairs complete SUCCESSFUL without censoring. Case 5 changes from
+6.59% to +2.57% CPU, retaining a smaller positive difference; case 18 changes
from +6.20% to -1.41%. The initial increases above 5% do not reproduce. This
bounded screen does not prove timing equality or identify the source of the
variation. No speedup or universal performance neutrality is claimed; #894
tracks the remaining attribution problem. Product source, binaries and models
remain unchanged throughout the screen and repeats. A test-header Stage comment
was added between the screen and repeats, followed by all 15 focused tests;
it changes no executable or model.



Follow-up issues: #912, #894.
