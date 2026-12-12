# A null format string is checked at the call (#1596)

`const char *fmt = 0; printf(fmt);` was SUCCESSFUL, and so was
`fprintf(stdout, fmt)`, yet both crash natively: under ASan and UBSan they
stop with a SEGV in printf_common. glibc reads the format at once, but its
<stdio.h> does not declare the format nonnull, so clang adds no check, and the
walker's string reads skip a null pointer on purpose, since a null `%s`
argument is printed as `(null)`.

The format now goes through the same check as the stream of #1506. Next to
`streamArgument` in `ir/load.cpp`, `formatArgument` names the format argument
of printf, fprintf, dprintf, scanf, fscanf, sscanf, their v-forms, the wide
forms (wprintf, fwprintf, swprintf, wscanf, fwscanf, swscanf and their
v-forms), syslog, wcsftime and strfmon, with glibc's `__isoc99_`, `__isoc23_`
and `_chk` names. `checkNonnullArguments` checks both arguments by name at the
program's call, before the models are linked, whatever the declaration says,
and marks them `vereda.nonnull`, so that `lowerCalls` checks them on each
target of a call through a pointer (#1536). The report is the stream's: property
null-pointer-dereference, id `main.null-pointer-dereference.N`, message `null
pointer passed as argument, which is declared to never be null`.

sprintf, snprintf, asprintf, their v-forms and `_chk` names, and strftime are
left out. Their models read the format, so a null one already fails at the
program's call with the same property and ESBMC's `dereference failure: NULL
pointer`; a second check there would report the same fault twice. err, errx,
warn and warnx are left out too: glibc prints only the program name and the
error for a null format.

The new tests, each at 32 and 64 bits: a null printf format and a null fprintf
format to stdout fail, a format that is not null passes, a format null on one
path fails at the unguarded call only, and a null format passed through a
pointer to printf fails. Before the change all of them were SUCCESSFUL. At 64
bits each failing one also crashes natively under ASan and UBSan, and the
passing one runs cleanly; the 32-bit ones could not be run natively, as the
32-bit sanitizer runtimes are not installed.

The imported tests that pass a variable format to a printf or scanf call keep
their verdicts.

Follow-up issues: none.
