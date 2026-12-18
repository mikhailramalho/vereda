# Thread bit operations, interrupt flags and the hmcslock crash

For #2157 after #2153's aggregate accesses, the ten cafe_ccic pairs and the four
hmcslock pairs of #2153 still stopped early. This entry covers three changes.

## Bit operations and private transfers

Threaded preparation rejected inline asm before the existing sequential
lowering could recognize bit idioms. That rejection now skips bit-operation
text; any assembly left after exact lowering remains unsupported. On x86,
locked bts/btr/btc use a word-sized SC atomicrmw, with signed register bit
offsets selecting the operand word. Unlocked forms use separate volatile loads
and stores, keeping their race events. The sequential byte-based lowering is
unchanged.

Threaded array-loop summaries stay off because an iteration can observe shared
memory or call functions. Private transfer calls instead use the existing
byte-array copy and fill once their ranges are proved private, live and in
bounds; immutable global sources are also admitted. Unknown lengths and
unproved ranges keep byte-model execution. This generalizes the earlier
constant-initializer fast path without changing shared transfer events.

## The hmcslock valid-memsafety crash

hmcslock under valid-memsafety aborted at bound 15 in camada with "mkIte: sort
(_ BitVec 1) is not usable here". A threaded memsafety walk collects leak roots
at each point where an SC prefix may stop, and the values live there included
a pointer cmpxchg's `{ ptr, i1 }` result. `Memory::valueRoots` takes each field
out of the packed aggregate, where an i1 field is a one-bit bit-vector, and then
used that bit as an ite condition. #2184 now zero-extends such a bit. Before #2153 the
task was refused before any aggregate reached this code. The regression
`thread_cmpxchg_pointer_roots.c` aborts the same way at both widths without the
fix and is TRUE with it; ASan and UBSan run it cleanly.

## Interrupt-flag assembly

Sequential Vereda has no special lowering for interrupt-flag code. A paravirt
call through `pv_irq_ops` (callsOutside) becomes a call to an unknown external
function that may write memory reachable from its operands, and the asm keeps
only its register output, which the walker makes nondet. Native `pushf ; pop`,
`push ; popf`, `cli` and `sti` reach the walker's generic asm rule: nondet
register outputs and, for their "memory" clobber, a havoc of every exposed
object. Threaded programs refused all of it twice: in the early threaded scan,
and in the walker for any asm.

The LDV race tasks model concurrency with pthreads. Masking interrupts on one
CPU does not stop another pthread, so the interrupt flag is private per-thread
state, like any other register. In a threaded program, Vereda now lowers:

- asm whose instructions are only pushf/popf, push/pop of a register or an asm
  operand, cli and sti, with balanced pushes and pops and no memory operand;
- the paravirt call through the first four `pv_irq_ops` slots (save_fl,
  restore_fl, irq_disable, irq_enable), when callsOutside proves that the
  program cannot put its own code there.

Such an asm loses its "memory" clobber, which is only a compiler barrier, and
keeps its register outputs, which get nondet values as in sequential programs.
A `pushf ; pop` into a memory operand, as clang emits at -O0, becomes a plain
store of that nondet value, one ordinary SC write. The kernel's `ud2` for BUG()
also passes the early scan; it already lowers to a trap that ends the path.
The walker now accepts an asm in a threaded program only when it has no memory
operand and no "memory" clobber.

This neither adds nor removes interleavings. The lowered asm makes no SC event:
it reads and writes only the thread's registers and the stack below its stack
pointer, which no C object occupies, so no other thread can observe it or be
observed by it. Nothing is ordered by cli: a thread that "disables interrupts"
can still be preempted by any other pthread at every shared event, exactly as
before, and the regressions `thread_irq_flags_false.c` and
`thread_irq_paravirt_false.c` keep the lost update under cli. The saved flags
are nondet, an over-approximation of the one real value, so no behaviour of the
program is dropped. The remaining `pv_irq_ops` slots (safe_halt, halt) and any
paravirt call whose slot the program may fill are still refused
(`thread_irq_paravirt_halt_unknown.c`); a helper that would have to synchronize
pthreads, such as a spin lock written in asm, stays refused as before.

## The fourteen #2153 pairs

ILP32, `--incremental-bmc --k-induction`, 60 seconds each.

| Task | Property | Before | After |
|---|---|---|---|
| cafe_ccic-v4l2-uninit.ko.cil-1 | valid-memsafety | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (5 s) |
| cafe_ccic-v4l2-uninit.ko.cil-2 | valid-memsafety | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (5 s) |
| cafe_ccic.ko.cil-1 | no-data-race | UNKNOWN, clear_bit | time-out walking bound 1 |
| cafe_ccic.ko.cil-1 | no-overflow | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (3 s) |
| cafe_ccic.ko.cil-1 | unreach-call | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (4 s) |
| cafe_ccic.ko.cil-1 | valid-memsafety | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (5 s) |
| cafe_ccic.ko.cil-2 | no-data-race | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (58 s) |
| cafe_ccic.ko.cil-2 | no-overflow | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (3 s) |
| cafe_ccic.ko.cil-2 | unreach-call | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (4 s) |
| cafe_ccic.ko.cil-2 | valid-memsafety | UNKNOWN, clear_bit | UNKNOWN, variable_test_bit (5 s) |
| hmcslock | no-data-race | time-out | time-out walking bound 15 |
| hmcslock | no-overflow | time-out | time-out walking bound 15 |
| hmcslock | unreach-call | time-out | time-out walking bound 15 |
| hmcslock | valid-memsafety | camada abort at bound 15 | time-out walking bound 15 |

The cafe_ccic pairs now pass clear_bit and arch_local_save_flags and stop at
`variable_test_bit`, a `bt ; sbb` that reads a memory operand. Sequential
Vereda gives it only a nondet register; in a threaded program that would drop
the read a race check needs, so it stays refused until it becomes one SC load
(#2186). No pair is newly proved or refuted. The hmcslock time-outs, spent
walking bound 15, stay with #2157.

## Tests

All 1110 tests of the threaded selection of the Vereda suite (`thread`,
`pthread`, `race`, `mutex`, `sc_`, `tls`, `cond`, `barrier`, `join`, `detach`,
`atomic`, `bitops`, `asm`, `kernel`, `ldv`) pass. New regressions: the eight
bit-operation tests and two private-transfer tests (both data models, locked
and unlocked races, bit values across words, private transfers);
`thread_cmpxchg_pointer_roots.c` (both widths); `thread_irq_flags_safe.c` (TRUE
for unreach-call and no-data-race, both widths), `thread_irq_flags_false.c`,
`thread_irq_paravirt_safe.c`, `thread_irq_paravirt_false.c` (both widths) and
`thread_irq_paravirt_halt_unknown.c`. Native 64-bit ASan and UBSan builds of
the C regressions agree with the verdicts where they can (races are invisible
to them, and cli traps in user mode, so the interrupt-flag tests are checked by
Vereda alone).

Follow-up issues: #2186
