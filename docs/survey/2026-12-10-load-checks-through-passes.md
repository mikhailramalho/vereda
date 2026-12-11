# Load checks that outlive the passes

Fixes #1137. A load's dereference checks are made by the walker at the load
itself, so a load a pass deletes takes its checks with it. `checkUnusedLoads`
covered the loads unused right after mem2reg by turning each into
`__vereda_check_access(p, size)`. A load whose value fed only a dead sum or
phi chain still had a use then; InstCombine removed the chain and the load,
and an out-of-bounds read went unreported (`s += *p` with `s` never read:
VERIFICATION SUCCESSFUL under `--unwind 10`, `--k-induction` and incremental
BMC, where ASan reports a global-buffer-overflow).

## Rule

After SROA, every simple load LLVM cannot prove dereferenceable gets a
`__vereda_check_access` before it, used or not. After the scalarizer, the
last pass of the main list that can delete an instruction, `dropLoadChecks`
erases each check that an access still repeats: a load or store through the
same pointer value, of at least as many bytes, in the same block, with only
non-call instructions or other `__vereda_check_*` calls between. No call
between means nothing freed the object or ended its life, so the access
makes the same claims; this covers the load that survived and the load
whose value InstCombine forwarded from a store or an earlier load.

The rule does not depend on which pass deletes the load. The call is not a
load, has no result and is not `willreturn`, so InstCombine, BDCE and the
scalarizer all leave it. The passes that run after the drop (tail-call
elimination, loop-simplify, lcssa, inferattrs, function-attrs, and mem2reg on
entry globals turned locals, whose loads are of the whole local) delete no
load that can fail. The passes before it are covered as before: mem2reg
deletes only loads of the local it promotes, and SROA only loads inside a
local, since `keepOverrunLocals` and `keepExpiredLocals` hold the others in
memory. The checks go in after SROA because SROA keeps in memory any local
whose address a call takes, a select or phi of two locals included.

## Not adopted

Marking loads volatile for the passes and unmarking them after keeps every
load but turns off store-to-load forwarding and the other load folds for
every load. Running the unused-load conversion again after each pass cannot
work: the load is deleted inside the same InstCombine run that removes its
last use.

## Cost

Counted on the IR handed to the walker (`--dump-ir-only`) for 877 tests:
every fourth of `tests/vereda`, every third of `esbmc-unix` and
`esbmc-unix2`, every fifth of `esbmc-k-induction`.

| | base | head |
|---|---|---|
| instructions | 93,814 | 93,958 |
| loads | 5,947 | 5,961 |
| `__vereda_check_access` calls | 5 | 82 |

33 tests gain a check. Those looked at are reads the source performs whose
value is dead (a sum nothing reads), which had no check before. Four tests
keep 14 more loads: the call counts against the six instructions InstCombine
scans back for a value to forward. Walk and solve time on real tasks is not
measured here.

## Out of scope

The C library models are built through the same passes and get no such
checks here. A store or a memset into a local nothing reads, out of bounds,
is still reported (two probes); stores and memory calls were not examined
further.
