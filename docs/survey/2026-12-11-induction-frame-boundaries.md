# Preserve checked call boundaries during induction expansion (#1413 review)

The first expansion was unsound for valid-memtrack. In `global-atexit-2`, `safe_malloc_or_loop` returns the inner allocation in local `p`. Ordinarily its frame and that debug root disappear at return. Inlining copies `p`'s debug record into `f`; the root collector keeps that named value for `f`'s whole active frame, even after the inlined lexical scope has ended. On the exit path, `free_g1` frees and clears `g`, preventing `free_g2` from freeing `*g`. The copied `p` nevertheless roots the orphan, giving a wrong SUCCESSFUL. Neither the `exit` call nor the atexit runner was lost. This is a frame/root change, not LLVM dead-code removal.

Leak checking also happens at ordinary function returns, and alloca lifetime, variadic argument state and return-address intrinsics depend on invocations. Expanding a body must preserve these verifier semantics, not just executable LLVM operations. The fix keeps frames instead of trying to reconstruct inline-scope leak roots: expansion runs only for the three properties with an implemented inductive step (all, unreach-call, no-overflow), and never with `--memory-leak-check`. No-overflow inputs without remaining overflow checks also bypass it. Memory safety, cleanup, free and termination therefore use the original module even when BenchExec passes `--k-induction`.

The expansion audit additionally rejects allocas, varargs, implicit argument copies, returns-twice calls, inline assembly and their enclosing call chains. Lowered longjmp globals disable expansion. The closed external-call whitelist allows verifier builtins and frame-independent LLVM operations; allocation, bodyless exit/abort, atexit and library/model calls retain their enclosing functions. Defined intercepted functions retain the previous boundary exclusions. Thus body inlining cannot remove automatic storage or promote a special call's meaning into an incompatible invocation. Existing unsupported shapes remain subject to the original induction audit.

Fully lazy expansion after an inconclusive base case would require rebuilding the shared module, candidates, base checkpoints and loop ordering together. This fix instead excludes properties for which the step cannot run and bodies whose boundaries cannot be erased. Base and step still analyze one module; no untransformed base evidence is reused with transformed loop headers.

All four quick UNKNOWNs from the review were introduced errors, not acceptable new shape refusals: cut-2, fold-1, touch-2 and libming_1 report `va_start outside a variadic call` after their variadic function is inlined into a nonvariadic caller. The first three name `__main` or `xstrtou_range_sfx`, libming names `main`. After the fix they again time out at 30 s; no such UNKNOWN remains. `variadic_count` now also runs with k-induction: the old patch is UNKNOWN, the fixed patch SUCCESSFUL. The new `kinduction_atexit_root_false` changes the old patch's wrong SUCCESSFUL to FAILED in ILP32 and LP64, and tests the all property with leak tracking flags as well.

The new C test was compiled and run with Clang ASan/UBSan. Its nondet stub selects exit(1). A temporary native malloc/free wrapper registers its count check before main, so it runs after both source handlers: exactly one allocation remains, and the native exit status is 1. LeakSanitizer itself is blocked by this sandbox's ptrace restriction; ASan/UBSan remain enabled with `detect_leaks=0`. The native wrapper stores a count, not extra pointer roots.

## Reruns

Every task uses its YAML data model, `--incremental-bmc --k-induction` and the relevant property file. The 20 supplied memory tasks run at 30 s each; the original 72 overflow tasks at 60 s each. One pool limits even paired runs to ten concurrent tasks, all on CPUs 0–19 with a 4 GiB address-space limit.

| Memory task (relative to c/) | Main, 30 s | Fixed, 30 s |
|---|---|---|
| busybox-1.22.0/cut-2.yml | TIMEOUT (30.03s) | TIMEOUT (30.03s) |
| busybox-1.22.0/fold-1.yml | TIMEOUT (30.03s) | TIMEOUT (30.06s) |
| busybox-1.22.0/od-1.yml | FAILED/FALSE_DEREF (0.94s) | FAILED/FALSE_DEREF (0.96s) |
| busybox-1.22.0/stty-3.yml | FAILED/FALSE_DEREF (11.13s) | FAILED/FALSE_DEREF (7.91s) |
| busybox-1.22.0/touch-2.yml | TIMEOUT (30.03s) | TIMEOUT (30.04s) |
| heap-manipulation/tree-2.yml | TIMEOUT (30.02s) | TIMEOUT (30.05s) |
| ldv-linux-3.4-simple/43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--dvb--dvb-usb--dvb-usb-dtv5100.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml | TIMEOUT (30.04s) | FAILED/FALSE_DEREF (20.61s) |
| ldv-linux-3.4-simple/43_1a_cilled_ok_nondet_linux-43_1a-drivers--media--dvb--dvb-usb--dvb-usb-gl861.ko-ldv_main0_sequence_infinite_withcheck_stateful.cil.out.yml | TIMEOUT (30.03s) | FAILED/FALSE_DEREF (24.23s) |
| ldv-linux-4.2-rc1/linux-4.2-rc1.tar.xz-08_1a-drivers--usb--gadget--libcomposite.ko-entry_point.cil.out.yml | TIMEOUT (30.04s) | FAILED/FALSE_MEMTRACK (20.16s) |
| ldv-memsafety/memleaks_test17_3.yml | TIMEOUT (30.03s) | FAILED/FALSE_MEMTRACK (20.73s) |
| memsafety-cve/gpac_3.yml | TIMEOUT (30.02s) | FAILED/FALSE_DEREF (18.67s) |
| memsafety-cve/libming_1.yml | TIMEOUT (30.02s) | TIMEOUT (30.01s) |
| memsafety-cve/stb_1_memtrack.yml | TIMEOUT (30.02s) | TIMEOUT (30.01s) |
| memsafety-ext2/length_test03-2.yml | FAILED/FALSE_MEMTRACK (29.53s) | FAILED/FALSE_MEMTRACK (27.47s) |
| memsafety/global-atexit-2.yml | FAILED/FALSE_MEMTRACK (0.52s) | FAILED/FALSE_MEMTRACK (0.16s) |
| memsafety/test-0102-2.yml | TIMEOUT (30.02s) | TIMEOUT (30.01s) |
| Juliet_Test/CWE789_Uncontrolled_Mem_Alloc---s01---CWE789_Uncontrolled_Mem_Alloc__malloc_char_connect_socket_54_bad.yml | TIMEOUT (30.03s) | TIMEOUT (30.01s) |
| Juliet_Test/CWE789_Uncontrolled_Mem_Alloc---s01---CWE789_Uncontrolled_Mem_Alloc__malloc_char_listen_socket_07_bad.yml | TIMEOUT (30.02s) | TIMEOUT (30.01s) |
| Juliet_Test/CWE789_Uncontrolled_Mem_Alloc---s01---CWE789_Uncontrolled_Mem_Alloc__malloc_char_listen_socket_45_bad.yml | TIMEOUT (30.02s) | TIMEOUT (30.02s) |
| Juliet_Test/CWE789_Uncontrolled_Mem_Alloc---s01---CWE789_Uncontrolled_Mem_Alloc__malloc_char_listen_socket_67_bad.yml | TIMEOUT (30.02s) | TIMEOUT (30.01s) |

The memory runs give main 4 FAILED / 16 TIMEOUT and fixed 9 FAILED / 11 TIMEOUT, with no SUCCESSFUL or UNKNOWN in either run. Main's four concrete failures are all retained. Five additional runs finish in the fixed phase; memory IR is unchanged by expansion now, so near-limit timing gains must not be attributed to the induction change. The reviewer observed more main failures at 30 s; all actual rerun times and limits are recorded here.

The paired 72-task overflow rerun is unchanged: main 53 SUCCESSFUL / 19 TIMEOUT; fixed 57 SUCCESSFUL / 15 TIMEOUT. Only bAnd5, xor5, bor5 and max improve. Both final ctest halves report zero failures among 2,086 cases, with three existing skips total (104.50 s odd, 82.86 s even). An initial even run timed out test_configurations at 30 s under concurrent benchmark load; standalone and full-half reruns pass.

Follow-up issues: none.
