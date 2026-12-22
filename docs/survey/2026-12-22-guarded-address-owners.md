# Exclude absent allocations before decoding an integer address

The full scan in `Memory::fromAddress` compares an address against
every exposed allocation. Both the range match and the preference for
an observed start require that allocation to exist. When the current
guard or the encoder's facts prove the allocation absent, skip both
tests. This requires no assumptions about the integer's origin, width
or arithmetic.

Keep `ensureLayout` and the observed count in scan order. A possible
free alone says nothing about whether the allocation ever existed.
Still search every undecided allocation, including its endpoint, in
the original order. This preserves the latest owner after reuse and
the preference for an observed start at a shared endpoint.

An ordinary decode uses only the current guard and encoder facts. The
encoder invalidates its answers when the facts change. Do not apply
the extra decision to a typed-slot conversion saved for reuse on other
paths, since its recorded read set does not include the encoder's
Boolean answers. Deferred concurrent conversions use their own
event-clock visibility and keep the old search as well.

## Scope after the bench run

The original implementation at 81a3f4a17 applied this proof to all
ordinary conversions. Bench found a regression in both 32_floppy runs.
The first case went from 22.95 to 63.47 seconds on CI, and the second
from 35.84 to 90.02 seconds. Both continued to find the violation.

On the first run a diagnostic recorded 128 skipped visits. Implicit
loads contributed 80 and other implicit decodes 39. The remaining
nine were explicit casts. On the second run the explicit casts that
dropped owners were constants. Specializing only explicit casts
recovered the first run locally, but the second still took 137.77 s
vs 79.78 s on main. Sharing the same selectors for recurring inputs
matters as much as making individual selectors small.

Apply the extra guard decision only to symbolic explicit casts. Keep
the existing general search for implicit loads, outside addresses
and constants. Scope the distinction to the conversion and restore
it on return. The 32- and 64-bit tests check both the shared decoders
and the path-specific cast on the same allocation.

On vmwgfx main3 the revised proof skips 99,210 of 666,725 candidate
visits, including 91,134 stack and 8,076 heap visits. In the first
query the count of reachable 64-bit unsigned less-than-or-equal
nodes falls from 537,439 to 425,173 and 64-bit choices from 294,266
to 224,682. With 03686d331 and 79e7848ea included on both sides,
the corresponding counts fall from 216,575 to 127,364 and from
139,700 to 79,461. The diagnostic stops before solving.

On the 32-bit heap control below, the revised branch proves SUCCESSFUL
in 28.53 seconds and 562,124 KiB, compared with 67.06 seconds and
925,396 KiB on main. The first 32_floppy case returns the expected
FAILED in 52.76 seconds compared with 53.67 seconds on main and
142.46 seconds with the original change. The second walk returns
to 396 checks in 14.84 seconds, compared with 396 in 16.60 seconds
on main and 384 in 120.37 seconds with the original change.

## Original measurements at 81a3f4a17

The following vmwgfx runs and controls describe the initial broader
implementation before the scope change.

### vmwgfx

Release, LLVM 23.1.6, Camada 0.27, Bitwuzla 0.11.1 on a shared host.
Compare 6096ce806 against the change. The separate integration pair
also includes 03686d331 and 79e7848ea in both binaries. Run the LP64
wrapper with explicit binaries, incremental BMC, k-induction and
unreach-call.prp. Use 300 seconds external wall and 5,859,375 KiB
per-process address space. RSS at failure depends on the allocation
that failed.

On ldv-linux-3.4-simple main3, the baseline visited 738,823 candidate
slots. With pruning the walk visited 666,725 and skipped 171,126
before containment, including 157,323 stack and 13,803 heap visits.
These are visits, including repeated decodes. The walk itself changed
from 740 symbols and 727 objects to 711 symbols and 720 objects. Both
generated 79 checks.

A local diagnostic stopped at the first actual Bitwuzla check-sat
call with no assumptions. It counted distinct nodes reachable from
all assertions before solver rewrites. The standalone formula printed
at that call shrank from 102,021,472 to 70,779,430 bytes.

| First query | Main | Change | Integration | Integration plus change |
| --- | ---: | ---: | ---: | ---: |
| Assertions | 36,489 | 31,279 | 36,708 | 31,279 |
| Unsigned <= at 64 bits | 537,439 | 362,059 | 216,575 | 98,705 |
| 64-bit choices | 294,266 | 184,911 | 139,700 | 60,030 |
| 32-bit choices | 498,469 | 352,838 | 443,458 | 302,773 |
| 64-bit equalities | 203,078 | 168,017 | 311,519 | 249,905 |

Full runs without diagnostics still ran out of memory. Main3 reached
the first solve. The ldv-consumption main2 control ran out during the
walk before a property query. Neither gained a verdict.

| Input | Walk seconds | Walk peak MiB | Wall seconds | Peak RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| main3 main | 32.19 | 2,197 | 125.67 | 4,340,768 |
| main3 change | 27.83 | 1,271 | 139.98 | 4,162,688 |
| main3 integration | 29.73 | 2,039 | 130.84 | 3,944,204 |
| main3 integration plus change | 19.77 | 1,060 | 109.12 | 4,349,236 |
| main2 main | incomplete | | 217.13 | 5,381,384 |
| main2 change | incomplete | | 211.56 | 5,226,620 |

### Completed controls

Both synthetic controls put allocations in one branch. The other
branch repeatedly converts an arbitrary unsigned long via uintptr_t
to an int pointer. If it equals either of two static int addresses,
assert the value is one of their initial values, 123 or 456. Use
`--no-incremental-bmc --unwind 65`. The heap case stores the addresses
of 64 malloc(32) results to volatile integer slots and makes 12 casts
on the sibling. The stack case calls a noinline helper 64 times to
publish a local int address to a volatile integer slot and makes 24
casts on the sibling.

| Control, wall seconds | Main | Change |
| --- | ---: | ---: |
| Heap, 32 bits, 180 s allowance | 67.06 | 30.44 |
| Heap, 64 bits, 180 s allowance | timeout | 83.64 |
| Stack, 32 bits, 30 s allowance | 20.92, 19.12 | 29.73, 26.32 |
| Stack, 64 bits, 30 s allowance | timeout twice | timeout twice |
| Smaller heap, 8 allocations and 4 casts, 32 bits | 0.80, 1.00 | 1.40, 1.30 |
| Smaller heap, 8 allocations and 4 casts, 64 bits | 2.10, 2.00 | 2.10, 2.20 |
| ldv-consumption vmwgfx.ko-main | 1.50, 1.20 | 1.20, 1.20 |
| ldv-consumption ttm main5 | 0.80, 1.00 | 0.80, 0.91 |
| esbmc-unix2/27_exStbFb | 2.81, 3.61 | 2.60, 2.80 |
| return_address, second run flags | 50.15, 49.45 | 48.65, 56.15 |
| mem_roundtrip_table_safe, 64 bits | 9.41, 11.83 | 10.92, 11.92 |
| mem_store_two_objects | 12.32, 12.23 | 12.11, 12.11 |

The two-run controls used main, change, change, main order. The LDV
controls used LP64 unreach-call with unwind 1 and unwinding assertions
off. The imported 27_exStbFb failed verification as expected. All other
completed controls returned SUCCESSFUL. In initial 30 s heap runs main
timed out twice on both widths, while the change finished in 23.43 and
26.73 s on 32 bits and timed out twice on 64 bits. With a 180 s
allowance the heap case used 925,396 vs 564,204 KiB on 32 bits and
1,856,384 vs 1,277,168 KiB on 64 bits. A shorter formula does not
always help solving, as the repeated stack case shows.

The focused CTest selection covered address conversions, layout,
pointer context, lifetime, allocation, leak tracking, path facts and
pointer witnesses. 695 passed, including the new solver checks and
the positive and one-past C tests at both widths. Seven existing
KNOWNBUG or FUTURE runs were skipped.

Follow-up issues: none
