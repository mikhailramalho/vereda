# Uniform initialisation and memory joins

Three paired direct probes against 76baac707 used Bitwuzla. Ten thousand
symbolic-offset stores followed by initialisation reads in an explicitly
initialised object took 14.12 to 12.76 ms median at 64 bits. A three-way
merge with 65,536 changed bytes in one object took 332 to 322 ms at 64 bits
and 216 to 203 ms at 32 bits. The fallback still flushes all bytes.

Stop diff traversal for an object only once its array merge is inevitable.
An explicit object default substitutes for an arbitrary byte only until
the first exception or flush. Offset comparisons still require a common
concrete object, with existence and bounds proved on the current path.
No comparison result is cached across paths.

Follow-up issues: none
