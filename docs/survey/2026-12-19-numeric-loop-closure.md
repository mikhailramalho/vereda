# Numeric closure at finite control states

Issue #2256 extends the [finite-state proof](2026-12-19-finite-loop-states.md).
A step counter can exhaust its 4,096 tuples even if the machine has only
two control states. The new pass groups by location, saved callers and
exact control values. Direct arithmetic assignments to scalar globals and
arithmetic phi inputs identify numeric slots. Copies of a fresh input
stay exact so comparisons of those copies still work across calls.

Each group has wrapped integer ranges and up to 32 sparse modular
differences. The first incoming state seeds the differences and later
states can only weaken them. The implementation uses the shared
`analysis/numerical.h` transfer functions, joins twice after the initial
state, then widens growing unsigned bounds to their extrema. An unchanged
summary covers the incoming state. A changed one must be explored again.
Singleton differences are represented by a shared word and constant
offsets. No older copy in a suspended frame may alias a new word.
The limit of 64 numeric slots per group bounds the pair search.

Widening a counter that actually has a short cycle can lose a proof.
The first version lost the elevator case below. If numeric abstraction
fails, the verifier now retries exact tuples before ordinary induction.

When the abstract exploration encounters a possible error, it projects up
to 64 observed rows per header onto varying constant global fields that fit
in one 64-bit tuple. Each tuple uses zero extension and disjoint bit
positions. The resulting finite set goes to the normal induction candidate
checks. Exploration can have stopped early, so the driver must check entry
and preservation before trusting it. The faulty counter twin tests this
handoff and still reaches its error.

## Paired runs

I compared #2251 at 0d73f009e with this extension on five inputs from the
nightly families. Each build ran the same five tasks concurrently under
LLVM 23.1.6 with `-m32 --property-file unreach-call.prp --k-induction`
and a separate witness path for each input. These are single wall times
in seconds including compilation with a 60 second limit. They are a
coverage check, too few to estimate speedups.

| Input | #2251 | Numeric closure | Result on both |
| --- | ---: | ---: | --- |
| eca-rers2012/Problem03_label34 | 1.60 | 1.50 | TRUE |
| eca-rers2012/Problem05_label06 | 12.61 | 11.72 | TRUE |
| combinations/Problem05_label42+token_ring.01.cil-1 | 12.61 | 11.92 | TRUE |
| product-lines/elevator_spec13_product24.cil | 0.50 | 0.50 | TRUE |
| systemc/kundu.cil | >60 | >60 | Timeout |

The new safe regression increments two unsigned counters with a modular
difference of 17. It now closes directly, while #2251 used ordinary
induction. Skipping one increment and reaching zero through unsigned
wraparound both gave FALSE_REACH on both builds.

I also tested a modified Problem03_label34 with global
`unsigned tick, mirror = 17;`, increments of both on entry to
`calculate_output`, and `if (mirror != tick + 17) reach_error();`
after that call. This synthetic control preserves the original verdict
because unsigned addition wraps. Under the same settings #2251 timed out
in the inductive step at bound nine. Numeric closure proved TRUE in
1.50 seconds including compilation (0.109 seconds inside Vereda).

Follow-up issues: none
