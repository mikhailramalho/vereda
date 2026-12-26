# One recurrence audit before and after IR preparation

A repeated state can witness nontermination only if the prefix and the
cycle describe real executions. Both audits now use `ir::auditRecurrentProgram`
to walk the call graph, reject recursion, check operands and classify calls
and instructions. A false entry in the function map marks an active call.
The same map still feeds `recurrentMemory` and the deciding-value analysis.

The input audit visits every instruction before optimization. It checks
attributes, poison promises and the lifetime of promoted locals. It records
the instruction that blocked the audit and any allocation in a helper so
the restricted search can retry. The local checks stay beside the promotion
code so they use its definitions of written and live storage.

The prepared audit follows the entry CFG and the taken successor of a
constant branch. It recognizes rebuilt overflow pairs and unused incoming
values of moved PHIs. The walker supplies the active property and induction
mode because those affect which calls end execution and what pointers can
be present at the start of a step.

On LLVM 23 in a release build, the termination, recurrence, ranking,
lasso and simple-path selection passed 1,632 tests. CTest skipped 51
FUTURE cases and one KNOWNBUG case. The selection includes all fixtures
that pass `--simple-path`, the native isolation, ranking and assumptions
tests, and both moved-PHI controls.

Follow-up issues: none.
