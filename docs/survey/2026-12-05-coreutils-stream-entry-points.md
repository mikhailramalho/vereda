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
effects, including all-stream flushing with NULL. The shared effect keeps
the former external-memory, errno and locale fallback. Its termination
classification says it does not call an address-taken program function.
`_exit` uses `_Exit`, without invoking atexit handlers.

The own suite has 2,235 passes and four existing skips. The imported
sample has 15 passes and 15 skips after promoting two fixed cases. All 29
new configurations pass; 21 expectations fail the exact main baseline.
Native LP64 and ILP32 controls preserve query inputs and confirm both
locked/unlocked writes and flushing a pending user buffer, including NULL.

This is partial support for #971. GNU error callbacks and formatting,
getopt, translation/locale behavior and stream printf remain open there;
translation functions are not assumed to be identities in every locale.
Concrete FILE descriptor, offset and error-state correlations are also not
claimed by this slice. Complete plain-string reads are tracked in #976.

[run]: https://github.com/mikhailramalho/vereda/actions/runs/47447603301
