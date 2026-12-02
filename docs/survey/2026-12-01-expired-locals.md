# Accesses to locals whose life ended (#635)

Recorded 2026-12-01.

## What changed

vereda.py no longer passes `-disable-lifetime-markers`, so clang marks
where each local's life starts and ends: `llvm.lifetime.start` where its
declaration is reached, `llvm.lifetime.end` where its block ends, on every
way out of it (a return, a break, a goto out of the block). Under the
pointer check the walker follows them in the path-local `dead` array that
valid free already keeps, and claims at each load, store and atomic that
the pointer is not into a local whose life ended:
`dereference failure: accessed expired variable pointer `a'`, id
`expired-pointer-dereference`, FALSE_DEREF under valid-memsafety. The
name is given when the pointer can point into only one local, as ESBMC
does.

Three things the markers needed:

- After mem2reg, `p = &a; } *p` is a load or store of the alloca itself,
  which SROA would promote, dropping the markers. ir (keepExpiredLocals)
  runs a forward may-analysis per alloca with a `lifetime.end` and, where
  one of its accesses may follow an end, puts a deref check of length 0
  (it claims nothing) before each end: SROA does not promote an alloca a
  call takes, and InstCombine does not erase a start and an end with a
  call between them. settleDerefChecks erases the calls after InstCombine.
- The marker calls are uses of the alloca. The analyses that look at a
  local's uses now treat them as touching nothing: in the walker, whether
  a local holds no pointers, the element width of its word arrays (#107)
  and its field layout; in ir, whether a local is written before it is
  read (without that, every local got a nondet value of its own); and loop
  summaries.
- clang sends a `for` with variables of its own out through a block named
  `for.cond.cleanup`; witnesses take it as `for.end` for branching
  waypoints.

## Regression tests

The Vereda suite passes, with four new tests: a block exit, a return, a
safe program and FALSE_DEREF. Of the imported tests, twelve FUTURE tests
that expect the expired-local failure are promoted to CORE, and two more
give the right verdict but miss output only ESBMC prints (its
field-sensitive SSA count, its `$tmp::return_value` names) and are
re-marked. Three stay FUTURE:

- `github_591-3`: clang emits no lifetime markers for a C compound
  literal, so its life never ends.
- `loop_local_l1_reuse_address_fail`: a pointer to a loop's local taken
  in one iteration and read in the next finds the local live again, since
  `lifetime.start` restarts the same object (#676).
- `double_assign_check_expired_write` needs `--double-assign-check`.

Follow-up issues: #676.
