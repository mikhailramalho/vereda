# A null stream is checked at the call, by name (#1505)

The four Juliet `CWE690_NULL_Deref_From_Return__fopen_{03,13,34,63}` tasks
(valid-memsafety, expected false) were SUCCESSFUL: fopen fails and fclose(NULL)
follows, which glibc dereferences. Vereda reported a null stream only through
the `nonnull` attribute of glibc's <stdio.h>; these .i files declare a plain
`int fclose(FILE *);`, and the fclose model accepts null, since fflush(NULL)
and free(NULL) are both valid.

The obvious fix was in the models: make each stream call dereference or check
its stream. Only a few stream calls have a model, though (fclose, fgets,
getdelim, getline, freopen, pclose); fputs, fprintf, fread, fgetc and the rest
are bodyless, and a bodyless call gives the objects its arguments point to
nondet contents. A model would replace that, and for fprintf, fscanf and the
other variadic calls it would have to pass the arguments on through a va_list,
where the pointers fscanf writes through are no longer arguments of a bodyless
call.

Instead `ir/load.cpp` checks the stream of a call to a known stdio function
(`streamArgument`) where `checkNonnullArguments` already checks arguments
declared nonnull: before the models are linked, at the program's call, with the
program's location, whatever the declaration says. The list is glibc's own
`nonnull` stream arguments in <stdio.h> (with the 64-bit, `__isoc99_`,
`__isoc23_` and `_chk` names), plus the wide-character stream calls of C17
7.29.2 and 7.29.3, which glibc leaves unmarked but dereferences the same way.
fflush is not in it: fflush(NULL) flushes every stream. A definition of one of
these names in the program is left alone, as for nonnull.

The report is the one <stdio.h>'s attribute gives (`null pointer passed as
argument, which is declared to never be null`, property null-pointer-dereference),
so a program gives the same result with or without the header. With the header,
clang's own nonnull check already covers the stream, and the new check is not
added a second time (same call location and argument).

A call through a function pointer is not checked: the check runs before
indirect calls are lowered.

Follow-up issues: #1536 (the stream of a call through a function pointer).
