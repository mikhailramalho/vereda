# Foreign write shapes in the induction step

Issue 1591 follows the foreign-callee footprint work in
[the December 11 survey](2026-12-11-foreign-callee-writes.md).
This change admits two bounded relatives of the reported shapes: acyclic
address phis with every incoming address resolved, and foreign pointer loads
whose source slots map through every call site to fixed header storage.
It does not establish finite callback storage for the Linux environment.

## Measurement method

The fixed sample contains the four named drivers and 24 other drivers.
Selection uses the latest status column of the locally available December 10
Vereda table, run 48519044651: 595 expected-true unreach-call TIMEOUT rows,
representing 334 distinct driver suffixes. Sort YAML names and keep the first
row for each driver suffix. Remove the four named driver suffixes, then take
zero-based positions floor(i*(N-1)/23), i=0 through 23, among the remaining
330 drivers. The four named drivers use the 32_1 family. Selection precedes all
measurements and stays fixed. All 28 YAMLs specify LP64 and true for
unreach-call; some separately specify false for termination.

Each invocation uses the YAML's input and unreach-call property, -m64,
--incremental-bmc and --k-induction, under a 60-second KILL deadline including
compilation. At most two benchmark verifier processes run concurrently.
These local wall times are guides rather than performance claims. A refused
step does not end base BMC; a KILL without a verdict is a timeout, not UNKNOWN
or an observed memory failure.

The baseline has 27 timeouts and one existing proof. Thus the timeout
cohort includes the four named drivers and 23 other TRUE tasks. The
historical-timeout control watchdog/wdt_pci already proves at bound one.
No first blocker in this sample is a bounded foreign phi or a mapped fixed
slot with a proved target closure. Allocation/free dominates (13 malloc
and 2 free refusals), followed by callback-root bounds (6 tasks), stack
allocation/capture (3), and unfinished first base phases (3).

HID diagnostic movement is ordering, not a discharged bitmap-load proof:
mapping now defers the load obligation, and foreign resolution first refuses
the usage integer-address write in hid_map_usage. Nova and ums keep their
previous first obligations. No previously timing-out driver gains a complete
step or a verdict. These driver measurements describe the initial shape
extension, before the saved-load timing correction discussed below. The
timing correction is checked by the regression suite rather than another
driver sample.

A = `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--`;
C = `43_1a_cilled_ok_nondet_linux-43_1a-drivers--`. Append the driver and
`.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml`.
Every timeout below is a 60-second SIGKILL. The k columns are the last
base bounds started, not completed induction bounds. A base-solve timeout
reaches no step footprint diagnosis; its next foreign-write shape is unmeasured.

| Family / driver | First blocker before | First blocker after | Last base k before / after | Result before / after |
|---|---|---|---|---|
| A / hid--hid-chicony | foreign mapping | foreign: hid_map_usage | 3 / 3 | TIMEOUT / TIMEOUT |
| A / hid--hid-sunplus | foreign mapping | foreign: hid_map_usage | 9 / 9 | TIMEOUT / TIMEOUT |
| A / media--dvb--dvb-usb--dvb-usb-nova-t-usb2 | foreign: nova_t_rc_query | foreign: nova_t_rc_query | 7 / 7 | TIMEOUT / TIMEOUT |
| A / usb--storage--ums-sddr55 | foreign: sddr55_probe | foreign: sddr55_probe | 75 / 71 | TIMEOUT / TIMEOUT |
| A / acpi--container | malloc | malloc | 27 / 27 | TIMEOUT / TIMEOUT |
| A / block--paride--friq | stack: friq_test_proto: e | stack: friq_test_proto: e | 7 / 7 | TIMEOUT / TIMEOUT |
| A / gpio--gpio-tps65912 | malloc | malloc | 75 / 71 | TIMEOUT / TIMEOUT |
| A / hid--hid-saitek | integer-derived callback root | integer-derived callback root | 85 / 77 | TIMEOUT / TIMEOUT |
| A / i2c--busses--i2c-diolan-u2c | malloc | malloc | 3 / 3 | TIMEOUT / TIMEOUT |
| A / input--keyboard--stowaway | malloc | malloc | 9 / 9 | TIMEOUT / TIMEOUT |
| A / input--misc--wm831x-on | malloc | malloc | 5 / 5 | TIMEOUT / TIMEOUT |
| A / input--touchscreen--stmpe-ts | malloc | malloc | 5 / 5 | TIMEOUT / TIMEOUT |
| A / leds--leds-dac124s085 | malloc | malloc | 7 / 5 | TIMEOUT / TIMEOUT |
| A / media--common--tuners--mt2266 | free | free | 3 / 3 | TIMEOUT / TIMEOUT |
| A / media--dvb--frontends--tda18271c2dd | base solve | base solve | 1 / 1 | TIMEOUT / TIMEOUT |
| A / mfd--tps6105x | malloc | malloc | 5 / 5 | TIMEOUT / TIMEOUT |
| A / mtd--devices--doc2001plus | free | free | 3691 / 3565 | TIMEOUT / TIMEOUT |
| A / net--irda--tekram-sir | foreign: tekram_open | foreign: tekram_open | 9 / 9 | TIMEOUT / TIMEOUT |
| A / parport--parport_cs | malloc | malloc | 3 / 3 | TIMEOUT / TIMEOUT |
| A / regulator--userspace-consumer | malloc | malloc | 5 / 5 | TIMEOUT / TIMEOUT |
| A / rtc--rtc-rs5c348 | stack: rs5c348_probe: tm | stack: rs5c348_probe: tm | 37 / 37 | TIMEOUT / TIMEOUT |
| A / staging--iio--dds--ad5930 | malloc | malloc | 185 / 183 | TIMEOUT / TIMEOUT |
| A / tty--serial--mfd | base solve | base solve | 1 / 1 | TIMEOUT / TIMEOUT |
| A / usb--serial--ir-usb | malloc | malloc | 3 / 3 | TIMEOUT / TIMEOUT |
| A / w1--slaves--w1_ds2433 | stack: w1_f23_write: rdbuf | stack: w1_f23_write: rdbuf | 3 / 3 | TIMEOUT / TIMEOUT |
| C / media--dvb--dvb-usb--dvb-usb-vp702x | base solve | base solve | 1 / 1 | TIMEOUT / TIMEOUT |
| C / usb--dwc3--dwc3-pci | malloc | malloc | 39 / 41 | TIMEOUT / TIMEOUT |
| C / watchdog--wdt_pci | proved | proved | 1 / 1 | SUCCESSFUL / SUCCESSFUL |

## Coverage argument and remaining boundary

The resolver unions every phi incoming expression and every actual at every
recorded direct call site. It does not choose the first incoming edge or use
the branch taken in the first base execution. Its active-value set rejects
cycles; an unexplained incoming address rejects the whole resolution.
Formal mapping defers foreign phis intact so underlying-object stripping
cannot discard an incoming proof obligation. Existing fixed-object integer
arithmetic still bounds every intermediate, not merely the final address.

A foreign load is represented by all of its fixed source-slot locations.
Each location must be a defined global or a static alloca in the loop owner's
frame, outside the loop, with a single constant byte offset and enough bytes
for the entire pointer. A slot in a callee's frame, a varying slot address,
a volatile or atomic load, or a slot reached through another loaded pointer
stays refused. No initializer is substituted for a load's current value.

The walker reads every mapped slot on a copy of the header state. The
existing scalar-object query traverses all possible target identities,
including symbolic choices and provenance array alternatives. Unknown,
integer-derived, null/outside and constant destinations refuse. All covered
target objects are havocked in full. Targets holding pointer provenance
refuse, so no unproved transitive target closure is treated as complete.
Scalar stores cannot introduce new pointer edges. Every slot must stay
outside the complete planned write set, and its complete pointer value,
including provenance, must remain equal after all planned effects. The
latter check also covers field-storage aliases and external-call effects.
No alias exclusion is inferred from C types or distinct expressions.
Validation finishes before the actual header state is changed.

A source slot must also describe a load executed by the loop or one of its
callees. A load in the loop owner's function before the loop can retain an
older SSA value after its slot changes. The foreign resolver now refuses that
load instead of reconstructing it from header memory; the walker checks the
same restriction defensively. The ordinary current-frame pointer-root path
continues to use the original bound SSA value.

A callee invocation before the loop cannot supply a load from its old frame:
its returned pointer appears as a call result, which this resolver refuses.
Inlining such a call exposes an owner-frame load and meets the same timing
restriction. A slot store between the header and an iteration's load belongs
to the complete write set even if another store later restores the old value.
Pointer-valued stores retain their refusal; scalar aliases must pass the
scalar-provenance and slot-overlap gates. External and assembly effects must
also leave the complete slot value unchanged after havoc. Thus a source slot
cannot change before the real load while a stale header snapshot supplies its
footprint. The native and verifier neighbours exercise both timing cases.

A runtime target marker supplies no static offset bound. Integer conversion
of a loaded pointer therefore refuses even for a zero displacement: its
original offset might be out of range, and conversion back from a numeric
address can identify another object. Extending this case requires a range
proof for every target and every intermediate. Loop-owner formals in this
integer-address resolver, unresolved indirect calls, pointer-valued writes,
assumption-only index bounds and general callback-owned storage retain
their existing refusals. Ordinary current-frame formal pointer roots retain
their previous support.

The named drivers' environments supply uninitialized pointer callback
arguments, not allocated objects of their declared pointee types. Chicony
and Sunplus load input from hidinput + 24 and bitmap pointers through the
helper's bit slot. Their usage writes are at bytes 8 through 10, and the
Sunplus report writes also need bytes 105, 106, 110 and 111. Nova loads st
through d + 9696 and writes its first eight bytes. The ums probe obtains us
through local storage that usb_stor_probe1 can change, then writes bytes
136 through 143, 158, 168 through 183, including pointer-valued fields.
The local slot is not the pointed-to us_data object. None of these C types,
registration results or call relationships establishes the required target
objects, offsets or closure. The prior survey records the exact source
intervals and model semantics; those obligations remain in force. The additional
callback-root cases are Saitek's callback report/device pointers and
tekram_open's two-byte stores at dev + 24 and dev + 64. Neither environment
argument establishes a bounded allocation.

## Regression evidence

The phi controls preserve a real branch merge by making a nondeterministic
call on both branches. Both address arms pass through the forwarding callee
and bounded integer arithmetic. The safe member checks both arrays; the
false member fails only through b[3] after three updates. The unknown
neighbour gives an incoming loaded address whose integer offset lacks the
required target proof.

The slot controls map a structure-field load through two call sites.
Both fields choose between a + 7 and b + 7 before the loop, covering aliases,
both slot locations and each slot's full alternative target set. The safe
member checks both arrays; the false member checks b[7] after three updates.
The scalar unknown neighbour writes through a volatile byte alias of the
source pointer slot, preserving its concrete bytes but invalidating the
structural scalar/stability proof. The mutable neighbour writes pointer
values during the loop and retains the pointer-store refusal.

Before and main agree at both widths. After results also agree
between ILP32 and LP64. Every listed C control has native sanitizer coverage.

| Test | Before / main | After | Native host |
|---|---|---|---|
| kinduction_foreign_phi_false | FAILED | FAILED | reach_error (b arm); other arm exits 0 |
| kinduction_foreign_phi_safe | UNKNOWN | SUCCESSFUL | exit 0 |
| kinduction_foreign_phi_unknown | UNKNOWN | UNKNOWN | exit 0 |
| kinduction_foreign_slot_false | FAILED | FAILED | reach_error |
| kinduction_foreign_slot_mutable_unknown | UNKNOWN | UNKNOWN | exit 0 |
| kinduction_foreign_slot_safe | UNKNOWN | SUCCESSFUL | exit 0 |
| kinduction_foreign_slot_unknown | UNKNOWN | UNKNOWN | exit 0 |
| termination_callee_rebound_safe | UNKNOWN | SUCCESSFUL | exit 0 |

The LLVM footprint unit checks both mapped slots and their field offsets,
both phi roots, an unexplained incoming arm, a cyclic phi, a nested loaded
slot, a volatile load and a loaded target's full-width integer round trip.
It also retains the prior arithmetic, capture and call-site checks.
Native controls use Clang with -O1 -g -fsanitize=address,undefined and
-fno-sanitize-recover=all, a finite verifier-builtin harness, and a reach_error
implementation exiting 77. Both phi branch choices run. Native checks are
host LP64 executions of concrete traces. The original unknown neighbours
finish safely on those traces; the timing regressions below fail. UNKNOWN
is a verifier result, not a native expectation. Both pointer widths are
checked by the verifier. No native ILP32 sanitizer execution is claimed.

The saved-slot counterexample loads q = s when s points to a, changes s to b,
then repeatedly updates a through a foreign phi. The earlier implementation
incorrectly reloaded s at the header and havocked b, proving SUCCESSFUL at
bound one. The corrected resolver returns UNKNOWN through bound eight at
both pointer widths; it does not prove this false program safe. Native
execution with nondeterminism fixed to one reaches reach_error after 200
updates, without sanitizer diagnostics. A pre-loop callee-return neighbour
and an in-loop store-before-load neighbour also return UNKNOWN and reach
reach_error natively. The existing controls retain their verdicts.

| Timing regression | Earlier change | Main | Corrected | Native host |
|---|---|---|---|---|
| kinduction_foreign_slot_reloaded_false | SUCCESSFUL (wrong) | UNKNOWN | UNKNOWN | reach_error |
| kinduction_foreign_slot_callee_saved_false | UNKNOWN | UNKNOWN | UNKNOWN | reach_error |
| kinduction_foreign_slot_changed_before_load_false | UNKNOWN | UNKNOWN | UNKNOWN | reach_error |

Build and the LLVM footprint unit pass. The focused run passes all 53 cases.
The full suite halves report:

- review-ctest-odd.log: 100% tests passed, 0 tests failed out of 2520
- review-ctest-even.log: 100% tests passed, 0 tests failed out of 2519

Eleven entries are skipped: five odd and six even. The three timing regressions
return UNKNOWN at both widths. All eight earlier controls keep their verdicts.
The three new native ASan+UBSan executions reach reach_error without diagnostics;
together with the earlier native controls, fourteen concrete traces cover eleven
C tests. Whitespace validation passes.

Follow-up issues: #1591 stays open for the shapes still refused (callback-owned storage, transitive loaded-slot closures, integer round trips and loop-owner formals, pointer-valued writes, cyclic address phis, unresolved indirect calls, assumption-bounded indices); #1108 for allocation and free in the step, the most common first refusal on these drivers.
