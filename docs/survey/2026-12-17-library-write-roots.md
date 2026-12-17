# Library write roots in induction (#1922)

Main at 1ee3c4ce3 already proves both examples from #1922. The call-site
capture contracts in #1929 keep the conversion pointers private. A separate
loss remains when the proof needs memory outside the call. Every library
declaration still permits implicit writes anywhere, even when the ordinary
call closure includes every destination.

The loader now records a write contract on constant-format calls to printf,
fprintf, dprintf, scanf, fscanf and sscanf, including the glibc input aliases.
The presence of !vereda.write.roots says that the transitive closure of
pointer arguments, listed globals and ordinary external state, plus errno,
covers the model's writes. The list includes stdin or stdout when the model
uses it and the module defines or declares it. Input metadata is cleared
before deriving the contract. A possible allocating conversion requires
fresh storage, so input formats containing m conservatively keep the wide
footprint, as do unresolved formats.

The collector feeds these globals and all pointer operands through the
existing call closure from #1998. A wrapper contributes the union of its
actuals. An unresolved root, potential new pointer edge or unaccounted call
still widens the footprint. This models writes at object granularity. It
keeps the existing value model responsible for conditional stores and
conversion order, with no extra stores during execution.

## Measurements

With --k-induction --max-k-step 3 on ILP32 and LP64, both the existing
kinduction_havoc_print_safe and the new kinduction_io_frame change from
UNKNOWN on main to SUCCESSFUL at bound one. The former returns to CORE.
The latter uses unreach-call.prp and guards its check with a conversion
result. Both binaries find the delayed failure in kinduction_io_frame_false
with a limit of six on both widths.

Repeat the ten solved tasks in the [removal survey](2026-12-15-remove-format-transition-effects.md)
using the YAML input and data model, termination where present and
unreach-call otherwise. Run both Release binaries with --incremental-bmc
--k-induction and a 30 second limit per task including compilation. All ten
answers agree with the YAML and with each other, six true and four false.

Follow-up issues: #1108 and #1440 track allocation histories and reuse.
