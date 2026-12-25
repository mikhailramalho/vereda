# Integer conversion in the sscanf cursor

On ILP32, the octal input 0074270033045 exceeds LONG_MAX. Accumulating
directly in the eight bits of a %hhi destination produced 37 and let an
incorrect assertion pass. C17 leaves an unrepresentable result undefined.
For these inputs the cursor follows glibc. It accumulates at long or long
long width, remembers unsigned overflow across consumed digits, clamps at
the conversion type's limits and then narrows. Native glibc runs with both
choices of leading whitespace gave -1 on ILP32 and 37 on LP64.

The fixed cursor still built integer arithmetic over 4096 symbolic bytes
on scanf_unknown_source_false. The bench reported 6.50 s and 1205 MB.
Reuse the existing symbolic string read limit for numeric conversions,
counting only bytes that remain symbolic after path simplification.
Long concrete runs with a symbolic suffix can still use the cursor.
Fully symbolic integer fields beyond this limit now use the previous
fallback, so earlier cursor measurements for those fields no longer apply.

Local Release runs returned FALSE_REACH in 0.149 and 0.108 s with 47 and
49 MB on the two widths. The Rizin gdb_to_rz_profile case still reported
FALSE_DEREF in 9.61 s with 118 MB.

Follow-up issues: none.
