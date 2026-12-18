# Barrier and semaphore declarations after linking

With LLVM 23.1.6 on x86-64 glibc, a barrier and a semaphore both lower
to `{ i64, [24 x i8] }`. In #2218, linking the worker as a second
translation unit made both local allocations use the barrier union
name. Initializing a global semaphore first in the reverse example
made both globals use the semaphore name. The underlying declarations
kept their distinct typedef chains.

For these two families, use an available whole-object declaration to
check the requested typedef and its extent. Check even the operation
matching the surviving IR name, since a cast can supply that name
on the wrong object. Keep the existing named-type check when no
declaration is available. The declaration cannot authorize storage
outside the two recognized LLVM types. The existing lifetime, raw
access and family checks still apply.

| Linked regression | LP64 main `46e55942` | LP64 with declaration check | ILP32 both |
| --- | --- | --- | --- |
| Private barrier then semaphore | UNKNOWN | TRUE | TRUE |
| Global semaphore then barrier, inverted assertion | UNKNOWN | FALSE_REACH | FALSE_REACH |
| Barrier cast to semaphore | TRUE | UNKNOWN | UNKNOWN |

The ILP32 IR retained distinct types. Reproduce with the
`vereda/sc_posix_linked_` CTests. To inspect the storage names,
add `--dump-ir-too` to the front-end command for each test with
both `main.c` and `worker.c`.
