# Null stream checks on calls through a function pointer

Issue #1536. Since #1506, ir checks the stream argument of a stdio call such as
fclose for null whatever the program's declaration says, and keeps the nonnull
contract of a declaration (or of a call) in raw IR as a `__vereda_check_nonnull`
call before stripping the attribute. Both happen in `checkNonnullArguments`,
which runs on the IR as clang gives it, before mem2reg and before `lowerCalls`
turns indirect calls into direct ones. A call through a pointer has no callee
there, so it got no check, and clang's own nonnull-attribute check skips
indirect calls too. So

    int (*fp)(FILE *) = fclose;
    fp(fopen("x", "r"));

was VERIFICATION SUCCESSFUL, while it crashes natively when the file is missing.

## Fix

The pointer's target is known only later: mem2reg turns the call above into a
direct one, and `lowerCalls` splits a call whose pointer may hold several
functions into one direct call per candidate. `checkNonnullArguments` now marks
each pointer parameter of a declaration that carries a contract (a stdio stream,
or nonnull in raw IR) with a `vereda.nonnull` string attribute, which survives
the stripping, and marks each indirect call with `vereda.indirect` metadata.
`lowerCalls` then gives each marked call one check per contracted argument of
its target, at the call's location: once when mem2reg has made the call direct,
or once on each direct branch when it lowers the call. A pointer that may be
fclose or a function accepting null fails only on the fclose branch. A nonnull
written on the indirect call itself is still checked at the call, as before,
and the call-site mark tells `lowerCalls` not to check it again for a target.
The mark is cleared before the branches are cloned from the call, so the
lowering run that follows model linking does not repeat the checks. Input IR
cannot supply the metadata: `load` clears it as it does the closed-target mark.

An earlier attempt moved `lowerCalls` before `checkNonnullArguments`. That
lowers calls through locals before mem2reg, where the pointer is still a load
from a stack slot, so every such call would be tested against all
address-taken functions with an unknown-target fallback instead of the one or
two the pointer can hold. It was not kept.

## Other argument checks

The string and format checks (#1435, #1468, #1584) are made by the walker on
the direct calls the lowering produces, by callee name, and the readonly marks
for string operands are set after the lowering, so they had no such gap: a
`puts` or `printf` of an unterminated array through a pointer was already
FAILED, as were `memcpy` overflowing and `strlen(NULL)` through a pointer. Two
tests keep the string and format cases. A null format string is not checked
on direct calls either, so `printf(NULL)` and `fprintf(stdout, NULL)` are
SUCCESSFUL directly and through a pointer; that is a different gap. A nonnull
attribute in C source is visible only to clang, which under
`-fsanitize=nonnull-attribute` checks direct calls and drops the attribute
from the declaration, so a program's own nonnull function called through a
pointer keeps no contract; that is also outside this change.

## Results

The new tests fail on main and pass now, at -m32 and -m64: the null stream
through a pointer (FAILED, `main.null-pointer-dereference.1`), the stream
checked first (SUCCESSFUL), a pointer that is fclose or a function accepting
null and is passed null (FAILED, one property), the same with null passed only
to the other function (SUCCESSFUL), and a raw IR declaration with nonnull called
through a pointer (FAILED). Built natively with ASan and UBSan at 64 bits, the
null case and the mixed case on the fclose path crash with a null read inside
glibc, and the others exit cleanly; the string and format cases report a stack
buffer overflow. The 32-bit sanitizer runtimes were not available, so the
32-bit programs ran without sanitizers and behaved the same.

Follow-up issues: #1596 (a null printf/scanf format string is not checked), #1597 (a source nonnull attribute is lost on calls through a pointer), #1598 (a literal null stream gives two properties for one call).
