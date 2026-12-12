# External-call step refusals after scalar arguments (#1408)

## Baseline and selection

Measured on main at `957c9a28e`, which includes #1465, #1552, #1585 and
#1587.

The earlier external-call survey's 400-entry cohort contains 253 historical
timeouts. Select all six whose previous first external refusal named an
unknown-target fallback. From the remaining 247 timeout rows, retain positions
floor(i * 246 / 43), i = 0 through 43. Sort the resulting 50 rows by their
original cohort index. The sample was fixed before any run and is not an estimate of the whole
benchmark set.

Each YAML's old filename identifies a true-unreach-call task. Its current
def-behavior expected verdict is not used as the unreach-call label. Inputs
come from the YAML's `input_files`, with `unreach-call.prp`, LP64,
`-m64 --incremental-bmc --k-induction`. Each run has a 60-second
limit including compilation.

All 50 baseline runs time out at 60 seconds, with no verifier
verdict. A timeout is SIGKILL, not an UNKNOWN answer or evidence of OOM.
Count the first `Inductive step unavailable:` line, rather than every later
refusal. No observed refusal is distinguished from an unfinished base phase.

The after pass uses the same inputs and flags. It stops a diagnostic run once its first refusal is printed,
with a 60-second cap. The targeted `cs5535-clockevt` task instead runs the full
60 seconds. These early diagnostic stops are not timeout or UNKNOWN verdicts,
and they do not establish that later bounded checking could never finish.
The table compares first refusals, not after-run performance or whole-task
verdict counts. Rows with no reached refusal use their entire 60-second cap.

All task names are relative to `ldv-linux-3.4-simple`. Reconstruct each YAML
from prefix `32_1_cilled_ok_nondet_linux-3.4-32_1-drivers--`, the driver in the
table, and suffix `.ko-ldv_main<entry>_sequence_infinite_withcheck_stateful.cil.out.yml`.
Every before row is a 60-second timeout. Refusal cells give the exact text
after the common `Inductive step unavailable: unsupported:` prefix. The
last-k column describes only the full baseline run, not the early diagnostic
stops after the change.

| First refusal / outcome | Before | After |
|---|---:|---:|
| Base solve unfinished | 7 | 8 |
| Callee-local allocation | 7 | 7 |
| External free | 3 | 3 |
| External malloc | 21 | 20 |
| Foreign callee pointer | 5 | 5 |
| Foreign instruction root | 5 | 5 |
| a loop transition storing possible pointer provenance with an external call | 1 | 0 |
| a loop write into an object with pointer provenance | 0 | 1 |
| k-induction through recursion | 1 | 1 |

| ID | Driver / entry | Before: first refusal | After: first refusal | Before last base k started |
|---:|---|---|---|---:|
| 1 | acpi--apei--einj / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 127 |
| 2 | ata--pata_marvell / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 3 | atm--adummy / 0 | `k-induction with allocation in the loop or its calls: sprintf: ` | `k-induction with allocation in the loop or its calls: sprintf: ` | 3 |
| 4 | block--paride--dstr / 0 | `k-induction with allocation in the loop or its calls: dstr_log_adapter: mode_string` | `k-induction with allocation in the loop or its calls: dstr_log_adapter: mode_string` | 7 |
| 5 | block--paride--frpw / 0 | `k-induction with allocation in the loop or its calls: frpw_test_proto: e` | `k-induction with allocation in the loop or its calls: frpw_test_proto: e` | 3 |
| 6 | char--hw_random--virtio-rng / 0 | `k-induction with allocation in the loop or its calls: virtio_find_single_vq: callbacks` | `k-induction with allocation in the loop or its calls: virtio_find_single_vq: callbacks` | 3 |
| 7 | clocksource--cs5535-clockevt / 0 | `a loop transition storing possible pointer provenance with an external call` | `a loop write into an object with pointer provenance` | 187 |
| 8 | gpio--gpio-max7301 / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 221 |
| 9 | hid--hid-chicony / 0 | `a loop transition mapping a foreign instruction root` | `a loop transition mapping a foreign instruction root` | 3 |
| 10 | hid--hid-lcpower / 0 | `a loop transition mapping a foreign instruction root` | `a loop transition mapping a foreign instruction root` | 5 |
| 11 | hid--hid-petalynx / 0 | `a loop transition mapping a foreign instruction root` | `a loop transition mapping a foreign instruction root` | 5 |
| 12 | hid--hid-primax / 0 | `k-induction through recursion` | `k-induction through recursion` | 3 |
| 13 | hid--hid-samsung / 0 | `a loop transition mapping a foreign instruction root` | `a loop transition mapping a foreign instruction root` | 3 |
| 14 | hid--hid-tivo / 0 | `a loop transition mapping a foreign instruction root` | `a loop transition mapping a foreign instruction root` | 15 |
| 15 | hid--hid-zydacron / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 16 | hwmon--pcf8591 / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 7 |
| 17 | i2c--i2c-smbus / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 18 | input--joystick--spaceorb / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 19 | input--keyboard--newtonkbd / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 5 |
| 20 | input--misc--adxl34x-spi / 0 | `k-induction with allocation in the loop or its calls: adxl34x_spi_write: buf` | `k-induction with allocation in the loop or its calls: adxl34x_spi_write: buf` | 55 |
| 21 | input--misc--mpu3050 / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 7 |
| 22 | input--misc--xen-kbdfront / 0 | `a loop transition writing through a foreign callee pointer in input_handler:   %2 = load ptr, ptr %1, align 8, !dbg !2952` | `a loop transition writing through a foreign callee pointer in input_handler:   %2 = load ptr, ptr %1, align 8, !dbg !2952` | 7 |
| 23 | input--touchscreen--cyttsp_spi / 0 | `k-induction with allocation in the loop or its calls: cyttsp_spi_xfer: msg` | `k-induction with allocation in the loop or its calls: cyttsp_spi_xfer: msg` | 3 |
| 24 | input--touchscreen--gunze / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 9 |
| 25 | input--touchscreen--stmpe-ts / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 5 |
| 26 | isdn--hardware--avm--avm_cs / 0 | `k-induction with allocation in the loop or its calls: avmcs_config: devname` | `k-induction with allocation in the loop or its calls: avmcs_config: devname` | 13 |
| 27 | isdn--hisax--elsa_cs / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 28 | leds--leds-lp5521 / 0 | Base solve unfinished | Base solve unfinished | 1 |
| 29 | leds--ledtrig-default-on / 0 | `a loop transition writing through a foreign callee pointer in led_set_brightness:   %7 = inttoptr i64 %add2 to ptr, !dbg !1000` | `a loop transition writing through a foreign callee pointer in led_set_brightness:   %7 = inttoptr i64 %add2 to ptr, !dbg !1000` | 339 |
| 30 | macintosh--mac_hid / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 7 |
| 31 | media--common--tuners--mt2131 / 0 | `k-induction with an external call in the loop: free` | `k-induction with an external call in the loop: free` | 3 |
| 32 | media--common--tuners--tda9887 / 0 | Base solve unfinished | Base solve unfinished | 1 |
| 33 | media--dvb--dvb-usb--dvb-usb-az6027 / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 34 | media--dvb--dvb-usb--dvb-usb-dtt200u / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 35 | media--dvb--dvb-usb--dvb-usb-pctv452e / 0 | Base solve unfinished | Base solve unfinished | 1 |
| 36 | media--dvb--dvb-usb--dvb-usb-vp7045 / 1 | Base solve unfinished | Base solve unfinished | 1 |
| 37 | media--dvb--frontends--ec100 / 0 | `k-induction with an external call in the loop: free` | `k-induction with an external call in the loop: free` | 3 |
| 38 | media--dvb--frontends--tua6100 / 0 | `k-induction with an external call in the loop: free` | `k-induction with an external call in the loop: free` | 23 |
| 39 | media--video--gspca--gspca_benq / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 40 | media--video--gspca--gspca_stv0680 / 0 | `a loop transition writing through a foreign callee pointer in stv0680_set_video_mode:   %5 = load ptr, ptr %4, align 8, !dbg !4353` | `a loop transition writing through a foreign callee pointer in stv0680_set_video_mode:   %5 = load ptr, ptr %4, align 8, !dbg !4353` | 3 |
| 41 | mfd--tps6105x / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 5 |
| 42 | misc--apds9802als / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 71 |
| 43 | misc--tifm_core / 0 | Base solve unfinished | Base solve unfinished | 1 |
| 44 | mtd--ftl / 0 | Base solve unfinished | Base solve unfinished | 1 |
| 45 | mtd--ubi--gluebi / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |
| 46 | net--irda--esi-sir / 0 | `a loop transition writing through a foreign callee pointer in esi_open:   %5 = inttoptr i64 %add1 to ptr, !dbg !6286` | `a loop transition writing through a foreign callee pointer in esi_open:   %5 = inttoptr i64 %add1 to ptr, !dbg !6286` | 167 |
| 47 | net--irda--old_belkin-sir / 0 | `a loop transition writing through a foreign callee pointer in old_belkin_open:   %6 = inttoptr i64 %add2 to ptr, !dbg !6322` | `a loop transition writing through a foreign callee pointer in old_belkin_open:   %6 = inttoptr i64 %add2 to ptr, !dbg !6322` | 11 |
| 48 | net--ppp--ppp_mppe / 0 | Base solve unfinished | Base solve unfinished | 1 |
| 49 | net--wireless--ath--ath6kl--ath6kl_usb / 0 | `k-induction with an external call in the loop: malloc` | Base solve unfinished | 3 |
| 50 | net--wireless--wl12xx--wl12xx_sdio / 0 | `k-induction with an external call in the loop: malloc` | `k-induction with an external call in the loop: malloc` | 3 |


The most common refusal is malloc; heap allocation and release remain
postponed. The largest non-heap groups concern callee-local allocations and
foreign roots, rather than external-call admission. Their observed dynamic
indices, loaded targets and uninitialized callback pointers have no proved
fixed target/offset bound in the current structural analysis. Dropping those
gates would require a different mechanism.

The remaining explicit external-call group is
`a loop transition storing possible pointer provenance with an external call`,
observed in `clocksource--cs5535-clockevt`. This change admits its bounded
subcase: scalar stores whose values are built from literals, fresh scalar
nondeterminism, SSA operations and callee formals proved scalar at every
direct call site in the loop's complete call graph. It does not declare an
arbitrary integer type provenance-free.

## Exact admission and arbitrary headers

The ordinary walker gives a declaration named `__VERIFIER_nondet_*` a fresh
value of the call's type. Integer and floating results have no pointer
provenance. Pointer results do not meet this proof. A defined function with
such a name is also excluded from the new builtin admission. Ordinary call
results and loads remain unproved; integer loads and pointer conversions
can carry pointer provenance even when the eventual store has scalar type.

Run the store-value proof after collecting the entire loop call graph. For a
callee formal, visit every corresponding actual, including forwarding callees
and multiple call sites. Missing or incompatible actuals refuse the proof.
The loop owner's formals remain unproved because their callers are outside
this graph. A visited-value set handles shared SSA and phi dependencies
without a depth cutoff. Existing recursion and implicit-allocation gates
remain in force. Atomic updates retain their conservative provenance flag.

This changes the proof that program stores introduce no new pointer edges;
it does not weaken the external-header havoc or replace it with call-time
havoc. A bodyless call's base transition havocs writable pointer roots,
reachable objects and permitted external state, and may retain pointers.
Executing that transition only at the next call would miss effects retained
from an earlier iteration when a conditional call is now skipped.

The existing scalar-argument admission separately validates invariant roots,
their initial scalar provenance and loaded-slot stability. Its arbitrary
header havocs the scalar objects and then performs combined external havoc
with independent provenance choices for each byte and object. Argument roots,
external globals and outside memory cover retained destinations; locale is
unknown. The newly admitted stores can only write scalar provenance, so they
cannot add destinations to this closed set. Repeated earlier calls can
redistribute pointers within the represented set, and every such retained
effect is already possible at the header. The ordinary bodyless summary
still runs at each actual call. Root placement, pointer-bearing graphs,
varying slots, initialization checking and compressed-element restrictions
are unchanged. Allocation, reallocation and release remain refused.

## Regression evidence

All four C tests use only verifier builtins, defined helpers and reach_error
under the unreach-call property. A nondeterministic function pointer lowers
to the body's unknown-target fallback; there is no undefined ordinary test
function. Two defined helpers forward a scalar to a global store. The callback
can write an independent local, and executes only in iteration zero.

| Test suffix after `kinduction_external_forward_` | Before, both widths | After, both widths | Native trace |
|---|---|---|---|
| safe | UNKNOWN, provenance-store refusal | SUCCESSFUL by induction at k=1 | exit 0 |
| false | FAILED at base k=3, step refused | FAILED at base k=3, earlier steps inconclusive | exit 1 through reach_error |
| delayed_unknown | UNKNOWN, step refused | UNKNOWN through k=3, available inconclusive steps | exit 1 at iteration 12 |
| pointer_unknown | UNKNOWN, provenance-store refusal | UNKNOWN, same refusal | exit 0 |

The delayed regression would be vulnerable to retaining the entry value of
the callback argument at the arbitrary header: the next call is skipped, yet
the local can already be nonzero. Its available step must be inconclusive.
The pointer neighbour adds a second forwarding call with a pointer-to-integer
actual. One scalar call site must not hide that other source of provenance.
Its independent two-state property is safe on the native trace but the
provenance gate deliberately remains unavailable.

The LLVM footprint unit test additionally checks two-level forwarding,
multiple scalar call sites, a pointer-derived second actual, a loaded second
actual, an unproved owner formal, an ordinary scalar call result, fresh
floating-point nondeterminism, and a defined function named like a builtin.

All four final C sources compile with Clang 23 at `-O1 -g` using
`-fsanitize=address,undefined -fno-sanitize-recover=all`. Their 64-bit native
harnesses supply a real callback and a terminating nondeterministic schedule.
The traces above emit no sanitizer diagnostics. UNKNOWN is a verification
limit, not a native execution verdict; the delayed trace supplies its concrete
violation. Leak detection is disabled; ASan and UBSan remain enabled.
32-bit native runs were not possible: the i386 sanitizer runtime is missing. Verification at both widths succeeds
in the eight focused ctest entries.

## Repeat and full-suite validation

The footprint unit test and the eight
focused C-test entries pass. The full suite passes.


The targeted clocksource task moves from the possible-provenance-store gate
to `a loop write into an object with pointer provenance`, and still times out
at 60 seconds. The new scalar-origin proof succeeds; the next cause is the
separate validation of initially pointer-bearing header objects. General
transitive external argument closure remains outside this scalar admission.
No LDV proof is demonstrated by this change. The small safe regression does
now prove by induction; its false twin stays FAILED and the delayed violation
stays UNKNOWN with an inconclusive step.

The primary after pass retains the same observed refusal or unfinished-base
classification in 48 rows. Row 7 advances as described above. Row 49,
ath6kl_usb, instead times out in the first
base solver before reaching its earlier malloc refusal. This is a censored
diagnostic observation, not admission of heap calls; the malloc audit is
unchanged. The paired-pass counts above retain that observation.
One isolated repeat of row 49 also times out in the first base solver without
reaching a refusal. Its after-step diagnostic therefore remains unverified.

Follow-up issues: #1108 (heap allocation and release in the step), #1591 (foreign loaded-pointer footprints) and #1594 (unbounded callee-local indices) cover the main refusals; provenance proofs for loaded values, ordinary returns and owner parameters, and pointer-bearing external arguments, stay in #1408.
