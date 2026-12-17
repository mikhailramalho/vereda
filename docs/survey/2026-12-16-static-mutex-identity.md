# Static mutex identity across targets

For #1977, Clang 23 emitted an anonymous aggregate for a 32-bit
`PTHREAD_MUTEX_INITIALIZER`. The global still carried its source
`pthread_mutex_t` typedef. Before the change, the 32-bit condition data
safe case returned UNKNOWN.

Keep named IR types working for inputs without debug info. For a global
aggregate, also accept one whole-object debug declaration whose typedef
chain includes `pthread_mutex_t` and whose underlying size matches the
allocation. A size match alone cannot distinguish unrelated storage.
This works before any mutex operation, when raw accesses must already be
rejected. Direct calls and finite symbolic aliases share the same default
initializer checks.

The six POSIX review programs, two symbolic alias cases and a raw byte
store through a typedef all passed at both widths (18 runs).

Follow-up issues: none
