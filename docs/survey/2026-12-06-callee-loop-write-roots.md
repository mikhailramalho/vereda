# Callee destinations in loop summaries

#948 follows the scalar-root loop summaries in #955. A loop calling
`step(p)` could not map the helper's formal pointer into the loop frame.
Reading that formal's binding from another frame would be unsound.

Collect every direct call-site edge while scanning each function once.
Resolve formal roots through the union of actual roots, iteratively and
with memoization. Reject recursive call graphs before resolution and
foreign instruction roots rather than reading their bindings. Newly
mapped writes keep strict validation even when they resolve to globals or
allocas. Private callee storage is ignored only after capture validation.
Validate every runtime candidate before changing any object.

Four LP64/ILP32 configurations change UNKNOWN to TRUE at bounds 1 and 3;
two rebound-pointer controls remain UNKNOWN. Six native controls pass
(64-bit UBSan and plain 32-bit). Focused tests cover aliases, repeated
frames, nullable guards, private/captured storage, address spaces,
foreign/frozen roots, recursion, initialization and a 100000-call chain.
Null, undef and integer-address actuals reject; a constant GEP into a
global remains supported. The two nonterminating review examples remain
UNKNOWN in both widths. Their four configurations are registered in CTest.
The own suite has 2257 passes and four existing skips; 80 active imported
loop controls pass. The review tests also pass in [PR CI][ci].

The 379 mixed termination tasks reuse the pin from [the nightly run][run].
All inputs, metadata, the termination property and 65 sibling headers
match that pin. The old 831-file inventory also included seven unused
properties; no runtime dependency was omitted.

The structural audit accepts five additional constant-maximum loops in
two MTD driver tasks, with no lost previous acceptances. Three production
transition probes reach neither selected header at prefix 3 on either
version. These results establish no runtime transition or answer gain.

The paired outcome screen uses one shared compiled input per task, matched
models, 60 CPU seconds, 90 wall seconds, 4 GiB address space and a 256 MiB
output limit. Twelve workers run on CPUs 12--23, with memory and disk
admission guards. All 758 attempts finish; no false-labelled task gives
TRUE, and no unclassified error or affinity violation occurs.

| Outcome | Base | Head |
| --- | ---: | ---: |
| TRUE | 220 | 221 |
| CPU limit | 138 | 133 |
| Wall limit | 1 | 4 |
| Output limit | 11 | 11 |
| Out of memory | 9 | 10 |

Output-limited logs can later terminate at the CPU limit; both facts are
retained. Capped CPU and RSS are excluded from comparisons. All completed
WALK and SOLVE records are retained by bound; two truncated phase lines
remain incomplete rather than becoming zero-duration solves.

Four cases were repeated in reverse order on their original CPU 18.
SFH_test10-3 first changes TRUE to a CPU limit, then both versions finish
TRUE (39.47 versus 41.42 CPU seconds). The observed 4.94% increase remains
reported. OAT_test7-2 and OAT_test9-2 first appear to gain answers, then both
versions finish TRUE. All three have identical check counts at 501 common
completed bounds through 1001. The cyttsp_spi task changes CPU limit to an
explicit allocation failure, then both versions report out of memory
under the 4 GiB address-space limit. No speedup or corpus gain is claimed.

Three other LDV tasks (leds-pca9633, cp210x and cxd2099) change CPU limits
to wall limits in the original screen. They remain censored; their cause
is unresolved. Two wall-margin flags concern jobs using only 0.01--0.03
CPU seconds, with no CPU increase. Development-host timings do not support
a performance claim or an attribution of these resource changes.

Follow-up issues: pointer phis and pointer-containing havoc remain #376
and #377.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
[ci]: https://github.com/mikhailramalho/vereda/actions/runs/47606911693
