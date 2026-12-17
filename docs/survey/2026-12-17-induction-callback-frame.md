# Which bytes survive a call through an unknown target (#1408)

Main at 9fdca4d2b already walks declarations in induction. The original
external-call refusal predates arbitrary headers (#1782). The earlier
[driver classification](2026-12-12-ldv-callback-results.md) and
[reachability analysis](2026-12-15-callback-reachability.md) identify
a remaining precision problem. Even when the walker could enumerate all
objects reachable by a callback, every external call set implicitWrites.
The header consequently forgot all mutable data.

## Callback and heap effects

In cs5535-clockevt, mfgpt_tick passes the clock event device to its
handler. The handler may write the device and objects reached through
its links. In hid-zydacron, the callbacks in hid_parse, hid_hw_start
and hid_hw_stop receive the HID device. A scalar return does not rule
out writes. The base model of the lowered unknown target also allows
writes to external declarations, outside storage and errno. Models
with additional implicit arguments still require the wider footprint.

At the header, use the existing transitive closure only for the lowered
fallback, including LLVM's numbered variants. Resolve pointer arguments
through every caller after scanning the entire loop. The union matters
even if two calls are mutually exclusive or the current iteration skips
both. An integer store can introduce a new link via a pointer cast or
a load, so apply the existing stored-provenance check before relying
on the closure. Unresolved roots and possible new edges keep the wide
header. The base model is unchanged.

The heap wrappers have separate effects. ldv_malloc and ldv_init_zalloc
can create fresh objects through malloc and calloc, and kfree can end
a lifetime through free. The closure cannot stand for previous allocation
generations. Existing allocation-site and history guards remain in force.

## Measurements

The new two-call test keeps an unrelated volatile local at seven. At
-m64 main reaches UNKNOWN at bound three and this change proves it at
one. The delayed-error test calls the wrapper twice only in iteration
zero and checks the second object in iteration three. With a limit of
six, the changed verifier finds the failure on both widths.

For a driver check, use the ldv-linux-3.4-simple .i inputs with entry
ldv_main0 and both prefixes 32_1 and 43_1a for the five drivers below.
Run each binary with -m64 --incremental-bmc --k-induction --max-k-step 3
and unreach-call.prp, allowing 12 seconds including compilation. These
are unreach-call checks, independent of the YAML def-behavior labels.

Both binaries gave the following results. Deadline means the run ended
without a verdict. There are no new driver proofs in this sample.

| Driver | 32_1 | 43_1a |
| --- | --- | --- |
| clocksource--cs5535-clockevt | SUCCESSFUL | SUCCESSFUL |
| hid--hid-zydacron | Deadline | Deadline |
| acpi--apei--einj | SUCCESSFUL | SUCCESSFUL |
| hid--hid-chicony | Deadline | SUCCESSFUL |
| atm--adummy | Deadline | Deadline |

Follow-up issues: #1898 (foreign loads, mutable slots and escaping storage),
#1108 and #1440 (heap generations and reuse).
