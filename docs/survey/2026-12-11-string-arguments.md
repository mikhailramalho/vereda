# Bodyless library calls check that their strings end (#1436)

Recorded 2026-12-11.

#1435 made puts, fputs, perror and a `%s` of a bodyless printf read their
string through `Walk::stringRead`, which checks that the string ends within
its object. The other C library calls that take a string and keep no body
the walker enters, or whose model ignores the string, did not: at main
4efb5fc4, `char s[1] = {'#'};` passed to fopen, open, getenv, system,
syslog, warn and the rest below was SUCCESSFUL.

## The check

`ir::stringOperands` (`src/ir/callee.h`) names, for each such function, the
operands that C17 or POSIX says are strings. The walker runs `stringRead` on
each of them when the callee is a declaration or a model (a definition with
no debug info), in place of #1435's test for puts, fputs and perror. That
test asked for no debug info only, which missed every bodyless call: clang
gives a called declaration a `DISubprogram` too. A null pointer is not
read, so the operands that may be null (freopen's path, system's command,
setlocale's locale, getaddrinfo's node and service, dlopen's file, tempnam's
directory and prefix, err's and warn's format) need nothing more. For execl,
execlp and execle each argument is a string up to the null pointer that
ends the list (execle's environment comes after it).

syslog, err, errx, warn and warnx with a constant format now go through
`printed` as the printf family does, so each `%s` of theirs is read as
printf's is, through its end or its precision. Their `%n` counts from the
start of the format: glibc's err and warn print the program name with one
call and the format with `vfprintf`, and syslog prints the format with
`vsnprintf` after its header. This also stops these calls from writing
their variadic objects, which only `%n` may do.

## Only read, never kept

A bodyless call may write every object it gets a pointer to, unless its
attributes say it only reads it, and an object whose pointer may be kept
(captured, in LLVM's terms) may then be written by any later bodyless call.
LLVM's `inferattrs` gives those attributes to the functions it knows
(fopen, getenv, printf's format), but not to syslog, err, warn, openat and
others, nor to any variadic operand. A string read after such a call could
then find no end:

```c
char s[2] = {'#', 0};
syslog(LOG_DEBUG, s); // s may now be written, and its pointer kept
warnx(s);
warnx(s);             // FAILED: s may have no zero
```

and main already gave a wrong FAILED for strlen after a `%s` of syslog,
which kept the pointer, and an unrelated bodyless call:
`syslog(LOG_DEBUG, "%s", s); openat(AT_FDCWD, "x", 0); strlen(s);`. `ir::load` now marks, at each call to a
bodyless function, each string operand `readonly captures(none)`, except
the strings putenv and openlog keep (putenv's joins the environment, and
glibc keeps openlog's as the tag), which are only `readonly`. It marks the
variadic pointers of printf, syslog, err and warn with a constant format the
same way, unless the format has a `%n`, which writes, or a `%p`, which
prints the address. Both programs above are now SUCCESSFUL, and so is
`syslog(LOG_DEBUG, s); warnx(s); strlen(s);`, FAILED at main.

## Which functions

Included, with the standard's words that make the operand a string:

- C17: fopen and freopen, path and mode (7.21.5.3, "the string pointed to by
  filename", "the argument mode points to a string"); remove and rename
  (7.21.4.1, 7.21.4.2); system (7.22.4.8); getenv (7.22.4.6); setlocale's
  locale (7.11.1.1); the format of printf, fprintf, vprintf, vfprintf,
  scanf, fscanf, sscanf and strftime ("a multibyte character sequence,
  beginning and ending in its initial shift state", 7.21.6.1, 7.21.6.2,
  7.27.3.5); sscanf's input (7.21.6.7, "input is obtained from a string");
  puts, fputs and perror, from #1435.
- POSIX: the path of open, openat, creat, access, faccessat, stat, lstat,
  chdir, chmod, chown, mkdir, rmdir, unlink, readlink, truncate, mkfifo,
  opendir, realpath, the paths of link, symlink and rename; popen's command
  and mode; fdopen's mode; the format of dprintf, vdprintf, syslog and
  vsyslog; the file of the exec functions and execl's list ("pointers to
  null-terminated character strings"); setenv, unsetenv and putenv;
  openlog's tag; dlopen's file and dlsym's name; getpwnam, getgrnam,
  gethostbyname, inet_addr, inet_pton; regcomp's pattern; fnmatch's
  pattern and string; glob's pattern; getaddrinfo's node
  and service; tempnam's directory and prefix; open64, creat64, fopen64,
  freopen64 and openat64, glibc's names for some of them under
  `_FILE_OFFSET_BITS=64` (not stat64, lstat64 or truncate64).
- err, errx, verr, verrx, warn, warnx, vwarn and vwarnx: not in POSIX, but
  glibc and the BSDs document the argument as a printf format.

Left out:

- strtol, strtod, atoi and the others whose models read the string byte by
  byte as glibc does, and sprintf, snprintf, asprintf and the other printf
  calls with models: their reads are already checked, and the conversions
  stop at the first byte that cannot continue the number, as glibc's do.
- The arrays of strings of execv, execve, execvp and execle's environment:
  reading each pointer of the array and then its string is a scan of its
  own, not one more operand.
- mkstemp and mkdtemp: they write the template, so `readonly` would be
  wrong, and a later read of the written template would still find no end.
- regexec's string: with glibc's `REG_STARTEND` it need not end in a zero.
- Wide strings (wprintf's format, wcsftime): `stringRead` reads bytes.
- The `%s` arguments of the `v` forms, which come in a `va_list`, and of the
  fortified `__printf_chk` and `__syslog_chk`, which #1435 leaves out too.
- Less common POSIX calls with a path (fstatat, unlinkat, mkdirat, renameat,
  sem_open, shm_open, mq_open, statvfs, pathconf) and strptime: the same
  table takes them when a program needs them.

## Tests

`tests/vereda/library_string_unterminated_false.c` passes `char s[1] =
{'#'}` to one call per run (23 runs: fopen's path and mode, open, openat,
rename, getenv, setenv, system, execl's list, syslog with s as the format
and as a `%s`, vsyslog, vwarnx, warn, err with a `%s`, setlocale, strftime,
getpwnam, getaddrinfo, regcomp, fnmatch, printf with s as the format, and
sscanf's input). All were SUCCESSFUL at main and are FAILED with
`main.array-bounds-violated.1` (`vlog.` for the two `v` forms).
`tests/vereda/library_string_terminated.c` makes the same calls, but
getaddrinfo, whose model takes seconds to solve, with a terminated string,
each reading s after the others, and is SUCCESSFUL; without the
attributes it is FAILED at the getenv that follows openat, close and
rename.

Each case compiled with `clang -fsanitize=address,undefined` and run: ASan
reports a stack-buffer-overflow in fopen (path and mode), setlocale,
getpwnam, getaddrinfo, regcomp and printf's format (in vprintf), the calls
it intercepts. It reports nothing for open, openat, rename, getenv, setenv,
system, execl, syslog (either way), vsyslog, vwarnx, warn, err, strftime,
fnmatch and sscanf: the kernel reads the paths, and ASan does not intercept
the others. The terminated test runs clean. Vereda reports all of them, as
the standard requires a string in each.

## Imported tests

430 imported tests (`tests/esbmc*`) call one of the functions above or a
printf, scanf, syslog, err or warn. Each was run with main 4efb5fc4 and
with the change, 60 s per test, recording verdicts (`REGRESS_STATS`): of
the 426 that ran, no verdict changed (two time out both times), and every
test still passes as its mode says. One walk grew by more than 0.3 s:
`esbmc/github_2235` (FUTURE, FAILED both times), 0.11 s to 0.62 s, which
passes `argv[2]` and `argv[3]` to fopen; each argv string is an object of
4096 unknown bytes, read as 4096 terms, the cost #1435 bounds with
`MaxStringRead`. On the loaded main machine, so indicative only.

One Vereda test changed: `tests/vereda/mem_external_scanf_int_argument.c`
gave sscanf an uninitialised buffer as its input, which may hold no zero,
and became FAILED; it is about the variadic arguments, so its buffer now
holds a string.

## Calls that write a string first

Checking the strings made one older gap show: a bodyless call that writes
a string into the caller's buffer gives the whole buffer unknown bytes,
terminator included, so a later unlink, access or inet_addr of it may find
no end and fail where glibc runs clean. #1450 models gethostname, inet_ntop
and strftime; with it, gethostname then access, and inet_ntop then
inet_addr, are SUCCESSFUL (`library_string_hostname.c`), and a name too long
for its buffer still fails at puts, as ASan sees natively
(`library_string_hostname_false.c`). `models/tempname.c` now models
mkstemp, mkostemp, mkstemps, mkostemps, mkdtemp, mktemp, tmpnam and
tmpnam_r as glibc's `__gen_tempname` does: a template whose six bytes before
the suffix are not XXXXXX fails with EINVAL, unchanged (mktemp then empties
it); otherwise only those six become characters of [A-Za-z0-9], on failure
too, and the terminator stays. The template is read with strlen, so one
without a terminator is still a read past its end
(`library_string_tempname_false.c`; ASan does not see that read inside
glibc, but a template ending at a guard page faults natively). The loop
over the six bytes indexes the template rather than comparing pointers:
a comparison makes LLVM infer `captures(address)`, the template counts as
exposed, and the next bodyless call would rewrite it. In the PR's table,
only readlink writes a caller's buffer without a model, and it leaves the
text unterminated, as POSIX says, so unknown bytes are right; gets has no
model either, but any line may overflow it, so FAILED is right there too.
mkstemp is called in 72 sv-benchmarks files, mktemp and tmpnam in 18 each.

strftime and inet_addr
with an unterminated string stay FAILED: glibc stops early (strftime when
the output is full, inet_addr at the first character that is not part of an
address), but the standard and POSIX require a string; #1450's strftime
model reads the whole format with strlen, so it does not change this.

## syslog and setlogmask

glibc's syslog and vsyslog return before reading the format when the
priority is outside the mask setlogmask set (`LOG_MASK(LOG_PRI(pri)) &
mask`), so `setlogmask(LOG_MASK(LOG_ERR)); syslog(LOG_DEBUG, s);` is safe
with any s, but was FAILED here. `models/libc.c` now models setlogmask: the
mask starts with every priority allowed, a zero mask leaves it as it is,
and each call returns the one before. For a bodyless syslog or vsyslog the
walker reads that mask from memory and guards the format read, the `%s`
reads and the `%n` stores with `(mask >> (pri & 7)) & 1`; without a call to
setlogmask the model is not linked and every call reads its format, as
before. A model of syslog itself would not do: the walker handles the
format and its `%n` only at a bodyless call with a constant format and its
own variadic arguments, which a model would have to pass on in a
`va_list`.

`tests/vereda/syslog_masked.c` (7 runs: a priority below the mask, with a
facility, after `setlogmask(0)` and openlog, under `LOG_UPTO`, vsyslog,
`%n` and `%s` through bad pointers, a nondet priority with no priority
allowed) was FAILED and is SUCCESSFUL; `syslog_enabled_false.c` (8 runs:
the same calls with the priority allowed, and a nondet priority) stays
FAILED with `main.array-bounds-violated.1` (`vlog.` for vsyslog);
`syslog_mask_state.c` asserts setlogmask's results and that a masked call
stores no `%n`, and was FAILED. Natively, with the format at address 1,
every masked run exits cleanly under ASan and UBSan and every allowed one
faults in glibc.

## A gap left

`stringRead` skips a string when its object's lifetime is not settled,
which is the case after any `free` of a pointer that may be null:

```c
char s[1] = {'#'};
char *p = malloc(1);
free(p);  // p may be null
puts(s);  // SUCCESSFUL
```

This is #1435's condition (`stringBytes` wants `freed`, `garbage` and
`expired` to fold to false), and it holds for every caller of `stringRead`,
not only the calls added here.

Follow-up issues: #1466 (strings `stringRead` skips after a free of a pointer that
may be null); #1467 (the string arrays of execv, execve, execvp and execle's
environment).
