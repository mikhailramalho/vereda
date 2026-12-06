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
All runtime candidates are validated before any object is havocked.

Four LP64/ILP32 configurations change UNKNOWN to TRUE at bounds 1 and 3;
two rebound-pointer controls remain UNKNOWN. Six native controls pass
(64-bit UBSan and plain 32-bit). Ten focused selections cover aliases,
repeated frames, nullable guards, private/captured storage, address spaces,
foreign/frozen roots, recursion, initialization and a 100000-call chain.
The own suite has 2257 passes and four existing skips; 80 active imported
loop controls pass. No performance claim is made from the development host.

Real transition probes and the 379 mixed termination tasks are pending.
Their inputs reuse the benchmark pin from [the nightly run][run].
Follow-up issues: #948 remains open until those checks finish; pointer
phis and pointer-containing havoc remain separate work in #376 and #377.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
