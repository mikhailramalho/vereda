# Direct stores through global pointer slots (#1109)

Recorded 2026-12-07.

#1094 found that a loop storing through a pointer loaded from a global slot
(`int *base = values; ... base[i] = 1;`) was refused under the default
properties when the store sat in the loop body, while the same store in a
callee was admitted. The cause was not the slot: IR preparation folds the
slot to its initializer, so the array's address reaches the loop only as the
argument of the `__vereda_check_deref` call in front of the store, and
`holdsNoPointers` took that call for a use that could store the address. With
`--property unreach-call` the helper is absent, and the example was already
proved. `holdsNoPointers` now ignores the deref helper, which only reads
metadata; the capture and address-exposure checks are unchanged.

`loopWrites` now treats a load from a global slot as a pointer root before
asking whether it is in a callee, so the direct and callee cases share one
rule. This does not change behaviour: a direct root was already a pointer
root. The walker still reads such a slot on a copy of the pre-state, refuses
the step if the havoc plan writes the slot, and checks its value after the
transition.

Tests at -m32 and -m64, with the default properties and with
`--property unreach-call`: `kinduction_direct_slot_safe` (the folded slot,
UNKNOWN through bound 3 before, proved at k = 1 now),
`kinduction_direct_slot_retained_safe`, `kinduction_direct_slot_written_false`
(the slot changes at iteration 101) and `kinduction_direct_slot_bounds_false`
(out of bounds at iteration 101); both false ones give FAILED at
`--unwind 102`. The 64-bit examples ran natively under ASan and UBSan (the
sandbox killed the 32-bit ones). The vereda suite and the k-induction subset
pass.

Follow-up issues: none.
