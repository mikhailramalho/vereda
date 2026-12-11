# Common coreutils stream entry points

The coreutils sets in [Actions run 47447603301][run]
call libc functions without bodies. Read-only queries then rewrite caller
buffers, and `_exit` can return to code that should never run.

Add conservative models for `_exit`, `fputs_unlocked`, `fflush_unlocked`,
`ferror`/`ferror_unlocked`, `fileno`, `__freading`, `__fpending`, and both
widths of `lseek` and `fseeko`. Queries preserve caller buffers; file offsets
and error state remain abstract. Library-created FILE records contain
initialized abstract bytes rather than uninitialized malloc contents.

Unlocked output shares the locked entry points. Both retain stream-buffer
effects, including all-stream flushing with NULL. Writes and seeks havoc
only objects reachable from the FILE and errno. Only fflush retains the
external-memory and unknown-locale fallback. Both effect helpers are
classified as not calling an address-taken program function.
`_exit` uses `_Exit`, without invoking atexit handlers.

The revised own suite has 2,249 passes and four existing skips. The
imported sample has 17 passes and 22 skips after promoting two fixed
cases. All 29 original new configurations pass; 21 expectations fail
the exact main baseline.
Native LP64 and ILP32 controls preserve query inputs and confirm both
locked/unlocked writes and flushing a pending user buffer, including NULL.

Review controls cover unrelated optind and initial C-locale preservation,
retained stream-buffer effects, and the wider fflush fallback. All eight
narrow-effect cases fail the earlier broad-effect implementation.

The corrected box screen covers 32 overflow and 173 memory-safety tasks.
Both revisions give the same 17 completed answers, matching current labels;
only those pairs contribute CPU totals of 106.95 and 107.04 seconds. The
other 188 pairs are censored: memory-safety has seven timeout-to-OOM and
13 OOM-to-timeout changes; overflow has one OOM-to-timeout change. These
results establish no corpus-answer gain or overall neutral cost. The
superseded broad-effect screen is excluded.

This is partial support for #971. GNU error callbacks and formatting,
getopt, translation/locale behavior and stream printf remain open there;
translation functions are not assumed to be identities in every locale.
Concrete FILE descriptor, offset and error-state correlations are also not
claimed by this slice. Complete plain-string reads are tracked in #976.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
