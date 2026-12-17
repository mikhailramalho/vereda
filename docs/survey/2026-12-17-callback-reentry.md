# Callback reachability in the remaining driver harnesses (#1991)

I ran the four termination tasks in sv-benchmarks eb5dbd4c217 at LP64,
using LLVM 23 Release, termination.prp, --incremental-bmc --k-induction
and a 30 second limit per task. All four returned UNKNOWN on 1ee3c4ce3,
with these diagnostics, and with the diagnostics combined locally with
#1992 (04f58d275). Only the combined build tries the private callback-free
candidate on these refusals.

## Possible re-entry

The first refusal remains the verdict explanation. On the original walk,
report up to eight opaque call sites in address-taken functions. Each may
transfer control back to its caller through a callback. These are possible
edges under the existing external-call model. A mismatched signature can
rule out a direct target while leaving that indirect route open.

| Harness | Address-taken function | Calls through environment-owned pointers (input lines) |
| --- | --- | --- |
| 32_1 turbografx | tgfx_timer | 2395, 2410, 2427 |
| 43_1a turbografx | tgfx_timer | 2166, 2181, 2199 |
| 43_1a n411 | n411_init_board | 3619, 3623, 3634, 3643 |

Both timers call a parallel port operation with a byte and then two
operations returning bytes. In n411 the board parameters supply two
function pointers at offsets 16 and 24. The nosplash branch calls them
again. The first unresolved target in n411 already appears in the verdict.
Both timers and module_get_put-drivers-bluetooth-btmrvl encounter
__vereda_format_unsupported in vsnprintf first.

## Mandatory prefix

In btmrvl the call at line 7398 survives restriction because main must
execute it before dispatch. The register audit accepts the allocation
call for later memory analysis. Its first refusal is the ptrtoint at line
7313 in ldv_init_zalloc, where the pointer is converted for a null check.
Even if the conversion were supported, recurrentMemory only admits
allocations in the entry function. The wrapper calls calloc(1, size) at
line 7312 with a parameter, so the constant-size requirement inside the
allocator audit would also fail. The diagnostic distinguishes the first
refused instruction from this additional allocation constraint.

The reports use the existing call walk and register audit. They do not
change the supported instruction set, prune calls, assume that callbacks
return, or treat an unsuccessful candidate as a proof.

Follow-up issues: #2015 for single-use allocation wrappers.
