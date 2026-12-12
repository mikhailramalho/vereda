# Foreign callee write footprints (#1585)

`analysis::Writes::instruction` collects underlying objects of stores,
atomics and modeled call writes. A callee instruction cannot be looked up
in the loop owner's encoder frame. Previously every such root other than a
formal or a load directly from a global pointer slot refused the extended
footprint. `mapFormals` already lifts formal roots through all direct call
sites. `Walk::anyIteration` validates the complete plan before havocking;
`Memory::loopScalarObjects` refuses unknown, integer-derived, null/outside,
constant and garbage-provenance targets. The callee-local survey (#1443)
and Linux survey (#1393) explain why dropping either gate is unsound.

The four inputs below are exactly the `32_1_cilled_ok_nondet_linux-3.4-32_1-`
YAMLs with the driver names, followed by
`.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml`. The directory
also contains distinct `43_1a` tasks; they were not substituted or swept.
Each selected YAML names the corresponding `.i`, LP64, unreach-call, true.
The following intervals are byte intervals with an exclusive upper endpoint.
They describe the CIL writes, not assumptions that their pointers are valid.

| Task | Refused writes and origin | Objects and offsets |
|---|---|---|
| hid--hid-chicony | `hid_map_usage`: integer round trips of formal `usage` | `usage + [10,11)` (type) and `usage + [8,10)` (code). The formal ultimately comes from main's uninitialized `var_ch_input_mapping_0_p3`, not an allocated `hid_usage` object. No finite allocated-object/offset set is established. |
| hid--hid-sunplus | The same `hid_map_usage` writes, reached through `sp_input_mapping` | The same intervals; main's `var_sp_input_mapping_1_p3` supplies the uninitialized pointer. `sp_report_fixup` additionally writes `rdesc` bytes 105, 106, 110 and 111 (3, 33, 3 and 33); `rdesc` is another uninitialized main pointer. Those ordinary GEP destinations are formal-mapped already. |
| media--dvb--dvb-usb--dvb-usb-nova-t-usb2 | `nova_t_rc_query`: `st` loaded through integer address `d + 9696`; integer round trips of `st`, and a direct store through `st` | `st + [4,8)` is incremented or reset; `st + [0,4)` receives the toggle. `d` is an uninitialized callback argument from main, and the loaded `st` has no established finite target set. `state` and `event` each receive four bytes at offset zero through already-mapped formals. The two-byte private `cmd` buffer's offsets 0 and 1 are already admitted by the bounded callee-local proof. |
| usb--storage--ums-sddr55 | `sddr55_probe`: repeated loads of local pointer slot `us`, then integer address arithmetic | `us + [136,144)` receives a string pointer, `[168,176)` a transport function pointer, `[176,184)` a reset function pointer, and `[158,159)` zero. `us` starts uninitialized; bodyless `usb_stor_probe1(&us, ...)` can change it. The local slot is not the pointed-to `us_data` object. Neither its target objects nor their sizes are fixed by the header state. |

The HID call chains also write `*bit` (eight bytes, a pointer) and `*max`
(four bytes), with base offsets zero. `hid_map_usage` obtains `input` by
loading a pointer at `hidinput + 24`, then constructs the bitmap addresses
`input + 152`, `+144`, `+48`, or `+168`. `clear_bit` loads the possibly
changed `*bit` and updates byte `nr >> 3` of that bitmap. Chicony's
`set_bit(20, input + 40)` updates byte 42 of `input`. Its clear-bit codes
select bitmap byte offsets 18, 26, 28, 29, 30, 32, 33 and 38 from
`input + 48`, hence bytes 66, 74, 76, 77, 78, 80, 81 and 86 of `input`.
The prepared IR lowers
these bit operations to byte atomics. These are not fixed allocated objects:
`hi`, `bit`, `max`, and `usage` originate in uninitialized main pointers.
Sunplus has the shared bitmap/usage helper chain; its mapping selects key
codes 418 and 419 (bitmap bytes 52 and 52 from its key-bitmap base).
The prepared main functions create these uninitialized pointer values with
`__VERIFIER_nondet_uninitialised.ptr`. `Encoder::fresh` models them through
`Memory::fromAddress`: they may denote null/outside or address-eligible
escaped storage, with no restriction to the declared C pointee type. They do
not identify a particular driver object or a bounded offset within one.
No pointee C type or successful registration return proves allocation,
alias exclusion, or an in-object integer offset. In particular unreach-call
must not silently add valid-memsafety assumptions.

Foreign roots are deferred until the complete call graph is known. The new
resolver follows full-width ptrtoint/inttoptr, constant GEPs, pointer casts,
select alternatives, and addition/subtraction with structural unsigned
KnownBits bounds. Conflicting KnownBits and reversed minimum/maximum bounds
refuse before offset arithmetic. A formal resolves through every direct call site, including
forwarding helpers and integer-derived actual arguments. Integer arguments
are accepted only when their actual expressions establish the same proof.
Every alternative must end in defined fixed-size global storage or a static
alloca; every arithmetic intermediate must remain between offset zero and
one-past that object's size. Pointer address spaces, truncation/extension of
an address, unknown loads/calls, cyclic value dependencies and out-of-range
intermediates refuse. Addition checks either orientation because LLVM can
commute an address and an index. Failed resolution never changes memory.

This is a proof over SSA expressions and all call sites, not the first base
execution or a guessed alias set. There is no depth cutoff, timeout, sampled
call site, or size-based switch. Recursion retains its existing refusal.
Existing callee-private allocation/capture checks run before resolution;
private callee objects are omitted from the persistent header footprint.
New persistent targets enter `LoopWrites::objects`. The existing extended
scalar policy, provenance/initialization checks, slot-stability checks and
whole-object pre-state havoc still apply. Whole-object havoc includes every
possible offset and intentionally overapproximates the selected bytes.
Pointer-valued stores retain their existing extended-policy refusal.

Mutable pointer loads need another mechanism: reconstruct a load in the
header state, prove its slot stable against the complete write set, and prove
all integer-offset intermediates for every resulting target. A load through
an arbitrary callback-owned object additionally needs its pointer closure
proved stable. The present resolver does not substitute initializers or
callee-frame SSA bindings for those obligations. The four driver refusals
therefore remain justified; this change does not claim to prove those tasks.

Each `kinduction_foreign_{global,formal,offset}_{safe,false,unknown}` C test
runs at both pointer widths with the unreach-call property, incremental BMC,
k-induction and maximum bound eight. Safe tests require a k-induction proof;
false twins need three updates before the error, guarding against omitting
persistent bytes from the pre-state. The formal test covers multiple actuals,
a forwarding helper, and an integer-derived actual in the loop owner's frame.
The offset test covers a masked varying index and commuted address arithmetic.
The LLVM analysis unit also checks an out-of-object intermediate that later
returns in range, address truncation, and a fixed global target. Its private
local refusal assertion now expects the earlier capture-proof failure.
Unknown twins cover a mutable global pointer load, a pointer loaded through a
formal in a forwarding callee, and an index bounded only by an assumption.
That last assumption is not used as a structural KnownBits proof.

The before column uses main `bd20445e` at LP64; the changed column is checked at both
ILP32 and LP64. Native executions use the LP64 host.

| Test family | Main before | Changed after | Native ASan+UBSan |
|---|---|---|---|
| global safe / false / unknown | UNKNOWN / FAILED / UNKNOWN | SUCCESSFUL / FAILED / UNKNOWN | exit 0 / reach_error / exit 0 |
| formal safe / false / unknown | UNKNOWN / FAILED / UNKNOWN | SUCCESSFUL / FAILED / UNKNOWN | exit 0 / reach_error / exit 0 |
| offset safe / false / unknown | UNKNOWN / FAILED / UNKNOWN | SUCCESSFUL / FAILED / UNKNOWN | exit 0 / reach_error / exit 0 |

Native clang uses `-O1 -g -fsanitize=address,undefined
-fno-sanitize-recover=all`. A separate native harness defines the verifier
builtins, supplies finite nondeterministic traces, and exits 77 at reach_error.
All sixteen execute without ASan or UBSan diagnostics; leak detection is disabled.
These executions check concrete traces, not exhaustive nondeterminism; UNKNOWN
has no native verdict, and its selected trace completes safely.

Every command uses its YAML input and `-m64 --property-file unreach-call.prp
--incremental-bmc --k-induction` and `gnutimeout -s KILL 60`.
All four before runs time out with SIGKILL (exit -9 as observed by Python),
after the foreign-callee-pointer refusal at bound one. Base BMC continues;
the refusal is not an UNKNOWN verdict at the timeout.

| Task | Before first step refusal | After first step refusal | Last base k started, before / after | End at 60 seconds |
|---|---|---|---|---|
| hid--hid-chicony | foreign callee pointer | mapping a foreign instruction root | 3 / 3 | solver / solver; SIGKILL both |
| hid--hid-sunplus | foreign callee pointer | mapping a foreign instruction root | 3 / 5 | solver / solver; SIGKILL both |
| nova-t-usb2 | foreign callee pointer | foreign callee pointer (`st` load) | 3 / 3 | solver / solver; SIGKILL both |
| ums-sddr55 | foreign callee pointer | foreign callee pointer (`us` load) | 49 / 103 | base walk / base walk; SIGKILL both |

The HID mapping refusal comes from the `clear_bit` argument loaded through
`*bit` in `hid_map_usage_clear`, before the deferred integer expressions are
resolved. This is diagnostic ordering, not evidence that the earlier usage
writes now have bounded target objects. The refusal names the rejected root
rather than a scalar operand tried during commutative resolution.

The second-call-site false twin checks `b[3] > 2`, independently of the
original twin's `a[2]` property. The safe test continues to check both objects.
Additional refusal tests keep a loop-function formal, a memory-loaded final
actual, a phi joining two addresses, and a call through a function pointer.
The select pair writes through a select of the two global addresses: its
safe member requires a k-induction proof, and its false member reaches the
error after three updates to either selected byte. Each test runs at both
pointer widths. Prepared IR checks distinguish the select and phi shapes.

The build succeeds. The focused run passes all 32 cases at both pointer
widths, including explicit step refusals for all four new unknown shapes.
All sixteen C tests pass native ASan and UBSan checks in eighteen executions;
the select pair runs with each global selected. Both full-suite halves report
100% tests passed, zero failures out of 2,461 cases each. There are ten skips
across the 4,922 cases. The LLVM footprint unit test and `git diff --check`
also pass.

Follow-up issues: #1591 (the foreign write shapes still refused: invariant foreign loads, callback storage, pointer-valued writes, loop-function formals, phis, unresolved function-pointer calls, assumption-bounded indices).
