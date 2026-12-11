# The exec calls read their arrays of strings (#1467)

Recorded 2026-12-11.

#1436 (`2026-12-11-string-arguments.md`) left out the arrays of strings
of the exec functions. POSIX makes argv and envp arrays of pointers to
strings ending with a null pointer, and `char *argv[] = {"x", "y"};
execv(path, argv);` (no null entry) or an entry pointing to `char s[1] =
{'#'}` was SUCCESSFUL.

## The reading

`ir::stringArrayOperands` names the arrays: argv of execv, execvp,
execve, execvpe and fexecve, envp of the last three, execle's last
argument (its envp, after the null ending its list), and argv and envp of
posix_spawn and posix_spawnp, which POSIX describes in the same words.
`Walk::stringArrayRead` reads each array from its start: every pointer
with the checks a bodyless call's access gets (`storeChecks` without the
write check: null, freed, invalid, expired, bounds), through the first
null one, and every non-null entry's string through `stringRead`. The
guard of entry i is that entries 0 to i-1 are not null, so the read of the
pointer past the object, reached when no entry can be null, is the array
bounds failure. A null array is not read: Linux takes it as empty, and
glibc's headers declare argv nonnull where it must not be, which Vereda
already reports. Of a pointer that is null on one side (an allocation that
may fail), the other side is read; the null side is a null dereference
unless it is null itself, as for `argv + 1`.

The walk is exact or the run ends UNKNOWN (`vereda::Unsupported`). It
needs the array's object, size and offset to be constants (after the
null-side split), and walks at most `MaxStringRead` bytes of pointers (512
entries at 64 bits) before an entry is known null. The other cases are:

- main's argv: its size follows argc, and only its first eight entries are
  modelled (#632). A C loop over argv gives a wrong FAILED past them at
  main (`for (p = argv; *p; ++p)` with `--unwind 14`); an exec of argv
  ends UNKNOWN instead, `tests/vereda/exec_main_argv_unknown.c`.
- an array chosen between objects, or at an offset the path does not fix.
- an array of more than 512 entries with none known null.

Under `--uninit-check` the arrays are not read, as `stringRead` reads no
string there.

## Only read, never kept

As for the strings in #1436, a later read must not find the array or its
strings written by the call. ir marks each array `readonly captures(none)`
at the call and gives the call `memory(read, argmem: write, errnomem:
write)`: an exec that returns has failed and wrote only errno, and
posix_spawn writes only its pid. Without this, the bodyless call wrote
what the array points to, and `execv(path, argv); perror(argv[1]);`, all
strings terminated, was FAILED at #1468's head. It is SUCCESSFUL now.

## Tests

`exec_string_array_unterminated_false.c` (14 runs: no null entry for
execv, execvp, execve's argv and envp, execle, execv with the null on one
path only, execvpe, posix_spawn, and past the end of a heap array; an
entry with no zero byte for execv, execvp, execve's envp, execle and
fexecve) gives `array-bounds-violated` or `heap-array-bounds-violated`;
all 14 were SUCCESSFUL at #1468's head. `exec_string_array_terminated.c`
makes every call with good arrays, a null envp and a heap array at offset
one, then reads the strings again: SUCCESSFUL, FAILED at #1468's head
(execle's string after the earlier calls).
`exec_string_array_null_offset_false.c` gives `argv + 1` of an allocation
that may fail: a null dereference.

Natively, with `clang -fsanitize=address,undefined` and the real calls
(path `/nonexistent-vereda`), ASan reports only posix_spawn (case 8, a
stack-buffer-overflow in its interceptor): the kernel finds no file before
it reads argv, and ASan does not intercept the exec calls. With each call
replaced by a C reader of the arrays (every pointer through the null one,
`strlen` of each string), every false case is a stack-buffer-overflow
(case 14 a heap-buffer-overflow; case 6 only when the nondet is 0), and the
terminated test runs clean. The null-offset test runs clean: malloc does
not fail natively.

## Imported tests

Seven imported tests mention an exec function; only github_1351_1 and _2
call one (execvp), behind a pthread_create Vereda does not support. No
verdict changed. With the thread replaced by a direct call
(`--unwind 3 --multi-property`), the verdict is the same; one new check
(`executeCommand.array-bounds-violated.1`, holds), and two expired-pointer
checks of the loop's `args` go away, since execvp no longer captures it.
The walk grew from 0.17 s to 0.64 s, a read of 64 entries per call, on
the loaded main machine, so indicative only.

Follow-up issues: #1488 (no string or array is read under --ub-uninit-check). main's argv stays UNKNOWN until #632 models its entries; an array chosen between objects, or at an offset the path does not fix, also ends UNKNOWN.
