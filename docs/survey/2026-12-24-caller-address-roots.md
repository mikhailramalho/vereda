# Integer addresses at call returns (#2587)

At 44a0e8c11, a caller keeping its only allocation address in a
`uintptr_t` failed valid-memsafety at the return of `tick`, before the
caller could free the object. Returning a `uintptr_t` from `make` also
failed at both widths. Returning a pair of these words failed at the
register return of `both` on the 64-bit target.

The walker already looks for live pointer registers in callers. Include
integer registers that may carry an address in this search, and check
the actual address tag at the call boundary. A load can acquire that tag
after the function's list of possible roots was cached. Returned values
use the same tag check. While unpacking the SSA value, decode complete
pointer-width integer words with the existing address conversion. This
retains the object they name and lets a different allocation still be
reported lost at the same return. The change applies only to ordinary
call returns. It leaves program exit and threaded leak checking alone.

The caller, scalar and pair return tests now pass at both widths. The
negative test reports the unrelated loss in `lose` itself, before main
returns. Running CTest with `-R 'memtrack|memleak|memory.leak'` gave
259 passes, 31 skips and no failures.

Follow-up issues: none.
