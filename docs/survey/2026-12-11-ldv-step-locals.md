# Exact local and pointer admissions in the inductive step

2026-12-11, issue #1587. Read alongside the callee-local survey for #1443
and the ldv-linux-3.4-simple survey for #1393. Heap allocation is unchanged.

## Refused shapes

All three YAMLs select LP64, their named preprocessed C input, and expected-true
unreach-call. Kbic uses the corrected family-A `32_1_cilled_ok_nondet_linux-3.4`
filename, as do intel_menlow and vmw_balloon.

The allocation diagnostic comes from `Walk::inductionCalls`; the pointer
phi diagnostic comes from `Walk::anyIteration`. Diagnostics now name the
function, alloca or phi, and the unexplained incoming instruction.

* Kbic: `%r = alloca %union.__anonunion_r_201, align 2` in `pi_swab16`,
  with `llvm.lifetime.start.p0(ptr %r)` before the byte writes and
  `llvm.lifetime.end.p0(ptr %r)` before returning its loaded i16. Its
  `%add4 = or disjoint i64 (ptrtoint %r), 1` was outside the bounded-address
  recognizer. The analogous align-4 union in `pi_swab32` has OR offsets 1,
  2 and 3, the same lifetime markers, and returns a loaded i32.
* Intel_menlow: `%arg = alloca %union.acpi_object, align 8` in
  `memory_get_max_bandwidth`. The call starts `%value`, `%arg_list`, then
  `%arg`, and ends `%arg`, `%arg_list`, then `%value` in `cleanup`. The
  refused capture is `store ptr %arg, ptr %18`, where `%18` is the integer
  round trip of `%arg_list + 8`. `acpi_evaluate_integer`'s prepared body
  neither reads nor captures the container argument. The same pattern occurs
  in `memory_get_cur_bandwidth`, `memory_set_cur_bandwidth`, and
  `sensor_set_auxtrip`; all pass the revised call audit.
* Vmw_balloon: after the step at k=1 holds, `vmballoon_pop`'s `while.cond`
  has `%.pn1 = phi ptr [ %0, %entry ], [ %.pn, %if.end18 ]`.
  `%0 = load ptr, ptr %b` is evaluated before the loop. The other incoming
  value is `%.pn = load ptr, ptr %.pn.in` in the header, where
  `%page.0 = gep i8 %.pn1, -32`, followed by ptrtoint, add 32, inttoptr.
  Thus its link address is exactly the carried pointer. This is a memory
  recurrence, rather than a merge of fixed SSA pointer values. Related phis
  occur in `vmballoon_deflate` and `vmballoon_release_refused_pages`.

## Admissions and proof obligations

The existing bounded integer-address recognizer now accepts OR when the local's
alignment, its fixed offset and the operand's known-zero bits prove that OR
is addition, and the resulting address remains within the object. It does not
assume the instruction's disjoint flag. Privacy is still proved independently.

A captured local may now be stored into a static local container only if every
use of that container proves its bytes cannot be read and its address cannot
escape. The complete use graph permits stores to the container, lifetime
markers, bounded integer field addresses and calls whose argument is both
readnone and noncapturing. Loads, returns, escaping integer addresses and other
uses refuse the admission. This is stronger than merely proving the container
noncapturing: a pointer loaded from an otherwise private container can escape.
Both locals are born inside the call and dead at return; neither can be named
at a later loop header. The existing per-call allocation and lifetime handling
therefore already supplies the exact objects the step needs.

A pointer phi with simple pointer-load incoming values may use a finite domain
of complete pointers. Each load address must be the same phi plus a constant
byte displacement, including full-width integer round trips. Starting from
concrete seed object/offset pairs, read each link on a copy of the pre-state
and close the set to a fixed point. Each slot must be in bounds in a known
object and each result must have a concrete object and offset. No cutoff or
solver assumption supplies missing pointers. The planned-object check first rejects known writes to link objects. Every
link slot is also reloaded after all havoc and its complete pointer value
(including provenance) must remain equal under the header guard. This covers
external/format-call, errno, outside-memory and inline-asm effects as well. The arbitrary header pointer selects every
value in this closure; it does not invent offsets for this admission. Shifts
of incoming values, varying addresses, symbolic pointers, mutable link objects,
and uninitialised-byte checking remain refused. The existing lifetime audit
also runs, admitting only unrelated proven-private callee lifetime changes.
This closure covers every successive header pointer by induction on link
reads; branch correlations are conservatively forgotten.

## Validation and measurements

New tests use the unreach-call property file with `--k-induction --max-k-step 8` (the
escaping OR test uses 3); OR safe/false also run at both pointer widths.
`kinduction_local_or_safe`, `kinduction_unread_local_safe`, and
`kinduction_pointer_links_safe` change UNKNOWN to SUCCESSFUL by k-induction
at bound 1. Their false twins remain FAILED. Escaped addresses, a pointer read
back from the private container, changing links, and shifted incoming pointers
remain UNKNOWN. Each of these initial ten C tests is compiled and run natively with Clang
ASan+UBSan and deterministic verifier builtin definitions: false twins exit 1
through `reach_error`; the others exit 0 with no sanitizer diagnostics. UNKNOWN
is a verifier limitation, not a native execution verdict.

The three ldv tasks ran with `-m64 --incremental-bmc --k-induction` and the
unreach-call property, 60 s each, on main at `0e33e20a1` and with this change.
Neither gives a verdict in that time; the table shows where each one's step
is now refused.

| Task | Before: first step refusal | After: first step refusal | Last bound started, before/after |
|---|---|---|---|
| kbic | allocation | `kbic_log_adapter: mode_string` allocation | 3 / 3 |
| intel_menlow | allocation | external `malloc` | 13 / 13 |
| vmw_balloon | unexplained pointer phi, after k=1 holds | link closure has unknown object or offset, after k=1 holds | 3 / 3 |

`mode_string` is a private `[6 x ptr]` alloca with start/end markers inside
`kbic_log_adapter`. Its final address is `ptrtoint(mode_string) + (sext pi->mode
<< 3)`, with no structural bound on the index; it remains refused. Proving
that bound needs more than the local arithmetic proof here. Intel_menlow's
next blocker is the deliberately postponed heap mechanism. Vmw_balloon's
current header memory does not supply a concrete finite pointer closure;
this admission refuses it rather than guessing objects or offsets.

The suite passes.

## Review correction: link-slot stability after all havoc

The review reproduced an incorrect SUCCESSFUL: two external nodes start in a cycle,
a loop counts successive pointers outside that cycle, and `ext()` precedes the
next-link load. The old check compared link object IDs only with `planned`;
external globals, outside memory, errno and `asmObjects` can be havocked
separately. The closure therefore underapproximated reachable pointers. The
ordinary bounded run at unwind 5 was FAILED, as was a native execution where
`ext()` replaces the links by a third node pointing to itself.

Each closure read now records its slot, type and complete pointer value.
After all effects constructing `after`, re-load every slot on a copy of that
state and require equality, or equality entailed by the header guard, exactly
as for `loadedSlots`. This check precedes committing the arbitrary state.
The planned-object check remains an early conservative refusal.

`kinduction_pointer_links_external_false` changes incorrect SUCCESSFUL to
FAILED. `kinduction_pointer_links_private_safe` keeps the same nodes static
and unexposed and still proves at bound 1. `kinduction_pointer_links_write_unknown`
runs the unsafe reproducer with only one base iteration: it must refuse with
`a loop pointer recurrence writing its link object` and return UNKNOWN, since
that base bound cannot reach the error. All three are compiled and run natively
with Clang ASan+UBSan and an explicit `ext` definition. The unsafe two exit 1
through `reach_error`; the private twin exits 0; none has sanitizer diagnostics.
These bodyless-call tests deliberately exercise the external-call model.

The suite passes with the correction.

Follow-up issues: #1594 (bounded local-address arithmetic and changing link closures), #1108 and #1440 (heap allocation in inductive steps).
