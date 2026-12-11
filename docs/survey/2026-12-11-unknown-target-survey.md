# Remaining termination unknown targets (#1369)

This is a survey-only change. The starting commit is bf1a08c4, the head of
origin/fix/1387-funcptr-table (PR #1481), rather than origin/main. No verifier
or regression-test source was changed. The largest remaining group requires
an open-world callback proof, which is a new mechanism; the issue's requested
survey stop applies.

## Historical set and the supplied main binary

The issue's count of 25 describes the earlier BenchExec main at 7ce3aa8a.
Main at 4efb5fc4 already contains the direct-call parameter proof described in
2026-12-10-function-pointer-arguments.md. Six of the historical tasks no
longer have the unknown-target obstruction on that main. Consequently the
current diagnostic filter cannot reproduce a set of 25: it produces 19.
The historical set is recovered from that survey plus the current diagnostics,
with all names checked against the termination task list.

| Historical group | Tasks | Main's target information | Starting branch's target information |
| --- | ---: | --- | --- |
| Direct-call parameters | 6 | Already closed by the parameter proof | Same |
| Local constant-copy table | 1 | Unknown load target | Closed by PR #1481 |
| Runtime-filled global table | 1 | Unknown load target | Closed by PR #1481 |
| Environment-owned callback storage | 16 | Open | Open |
| Global table of struct pointers | 1 | No pointee-content proof | Same |

The six parameter cases are ldv-regression/callfpointer and
ldv-memsafety/memleaks_test22_{1-1,1-2,2-2,3-1,4}. The similarly named
memleaks_test22_2-1 is in the complete sweep but is not one of the historical
25. The two tables are termination-input-range-control-flow/flow_funcptr_table
and seq-pthread/cs_stateful-1.

## Why the remaining pointers are open

The following rows identify the first diagnostic on the supplied main. The
full task paths and before/after verdicts accompany the measurements below.
Names beginning 32_1 or 43_1a are in ldv-linux-3.4-simple; the first two
are in ldv-linux-3.0.

| Task identifier | Function reporting the fallback | Pointer origin |
| --- | --- | --- |
| module_get_put-drivers-bluetooth-btmrvl | btmrvl_prepare_command | priv->hw_wakeup_firmware |
| module_get_put-drivers-net-pppox | pppox_create | pppox_protos[protocol]->create |
| 32_1 turbografx | tgfx_timer | parport operations field |
| 43_1a i2c-algo-pca | pca_xfer | adapter algorithm read_byte field |
| 43_1a turbografx | tgfx_timer | parport operations field |
| 43_1a max2165 | max2165_init | frontend i2c_gate_ctrl field |
| 43_1a mc44s803 | mc44s803_init | frontend i2c_gate_ctrl field |
| 43_1a mt2060 | mt2060_init | frontend i2c_gate_ctrl field |
| 43_1a qt1010 | qt1010_init | frontend i2c_gate_ctrl field |
| 43_1a tda18212 | tda18212_set_params | frontend i2c_gate_ctrl field |
| 43_1a tda18218 | tda18218_init | frontend i2c_gate_ctrl field |
| 43_1a dvb_dummy_fe | dvb_dummy_fe_set_frontend | frontend tuner set_params field |
| 43_1a rtl2830 | rtl2830_set_frontend | frontend tuner set_params field |
| 43_1a stb6000 | stb6000_sleep | frontend i2c_gate_ctrl field |
| 43_1a tda826x | tda826x_sleep | frontend i2c_gate_ctrl field |
| 43_1a tua6100 | tua6100_sleep | frontend i2c_gate_ctrl field |
| 43_1a n411 | n411_init_board | par->send_command field |

Sixteen are loads from structs supplied by the environment, not closed arrays
of function pointers. Their harnesses call driver entry points with pointer
variables whose pointees are not initialized by a dominating program store.
The pppox global is an array of struct pointers, not an array of function
pointers. register_pppox_proto stores its struct-pointer argument in that
array, but the harness does not directly call that registration routine.
A separate reachability and alias proof might establish an all-null invariant
and make the guarded callback unreachable. The current query scans all module
writers and does not prove that invariant or follow the nested pointee field.
It cannot certify the loaded callback from the array's zero initializer alone.
The btmrvl and pppox sources use field syntax. The other fifteen express the
field accesses through CIL's pointer-to-integer, byte-offset addition and
integer-to-pointer casts. Following those casts alone would not establish a
closed target set. The missing fact is the contents and ownership of memory.

The frontend gate checks exclude null, but non-null does not mean one of the
program's candidate functions. For example, tgfx_timer reads the parport's
operations pointer and then its write-data callback. The harness supplies the
starting object, and no initialization closes that callback over the program's
functions. n411_init_board similarly receives par from the harness and calls
the field at byte offset 16 after n411_init_control; that helper does not
initialize the callback.

Thus sixteen belong to the environment-owned memory/external-pointer group;
pppox is a nested-memory/global-invariant case. The current analysis establishes
neither exclusive nullness nor membership in the candidates for these calls.
Nor does merely relaxing call/candidate type
compatibility discharge the fallback: an unknown stored pointer may still name
external code even if every candidate is made compatible.

## Why no implementation change

Extending functionObject to struct fields or recognizing integer address
arithmetic would need the same no-escape, initialization and no-missed-writer
proof as the existing table support. These tasks lack its source-level
premises. A certificate based only on the callback's type, a non-null check,
or the list of address-taken functions would be an assumption, not a proof.

Accounting for callbacks instead is broader. It must include every reachable
address-taken function, arbitrary arguments and memory, recursion and loops,
and callbacks retained by external code or invoked at exit or from signals.
Simply appending candidate functions to Prover::call does not establish those
facts. The proof-copy transformations, direct-call parameter reasoning and
memory/loop proofs would need an audit under those new roots and effects.
Fourteen of the seventeen task specifications expect nontermination; removing
the refusal also would not by itself provide their required counterexamples.

The sound action within this change is to retain UNKNOWN. There is no new
C regression test because no lowering or proof behavior changed; the native
ASan/UBSan requirement for new C tests is therefore vacuous. Existing table
regressions run as part of the complete ctest suite.

## Measurements

Each complete sweep uses the 2,657 termination task YAML files, their declared data model,
termination.prp, --incremental-bmc --k-induction, the specified LLVM 23 clang,
30 seconds per front-end invocation, and at most twenty concurrent tasks.
The sweeps run sequentially and all owned commands inherit CPUs 0-19.
Twenty-two listed configurations also supply a validation witness. Those
rows measure their C program, not witness validity: the witness is omitted
from compiler inputs and the source expectation is taken from the task's
additional_information.verification.

| Binary | SUCCESSFUL | FAILED | UNKNOWN | 30-second timeout | Unknown-target diagnostics |
| --- | ---: | ---: | ---: | ---: | ---: |
| Supplied main, corrected validation inputs | 1296 | 187 | 52 | 1122 | 19 |
| Starting bf1a08c4 | 1297 | 187 | 50 | 1123 | 17 |
| Final, unchanged binary | 1298 | 187 | 50 | 1122 | 17 |

All three runs cover all 2,657 configurations. After correcting the main
harness there are no execution errors and no definitive answer disagrees
with its source-program expectation. Neither main-to-starting nor
starting-to-final loses a definitive answer. The only main-to-starting
definitive gain is cs_stateful-1. Starting and final are byte-identical
(SHA-256 075147e2c73dc2b50d0ee860d1b6f7f7812e8cfd6cfe12205d4dc6837c8895c6).
Their only verdict difference is seq-mthreaded/
pals_lcr.4_overflow.ufo.UNBOUNDED.pals: timeout at 30.01 seconds versus a
correct SUCCESSFUL at 29.74 seconds. This is deadline variation, not a code
improvement.

The historical 25 give six SUCCESSFUL and nineteen UNKNOWN on main, versus
seven SUCCESSFUL, seventeen UNKNOWN and one timeout on both starting and
final. The remaining timeout is flow_funcptr_table: it now walks and solves
successive bounds in spin, without an unknown-target diagnostic, until the
deadline. Resolving its target does not prove the callee's nontermination.

Both requested ctest shards completed (2,086 cases each; five total skips).
The first had no failures. The second had two test timeouts under concurrent
benchmark load; a sequential retry of just test_configurations and
constant_chains_bitwise passed both, without code or timeout changes.

Follow-up issues: #1369 stays open for the 16 environment-owned callbacks,
which need an open-world callback proof, a new mechanism; non-termination
inside a callee is #1424.
