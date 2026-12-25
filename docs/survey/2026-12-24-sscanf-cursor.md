# Mixed integer and string fields in sscanf

Run [51510907550](https://github.com/mikhailramalho/vereda/actions/runs/51510907550)
reported an unresolved field length for a format containing both strings
and a decimal integer. There were two barriers to reading it exactly.

The integer loop selected the current byte by comparing its cursor with
every input position on every digit. That quadratic construction limited
any format containing an integer to 32 bytes of symbolic input. String
fields already walked fixed source offsets. Both kinds of field now share
that walk. Each position either starts the field at its first eligible
byte or continues a match from its predecessor. A mismatch cannot restart
the field. The position used to measure the width includes any sign or
base prefix. The position used to test for at least one digit excludes
both. The scanner still requires a terminator within MaxStringRead.

The nightly program also selects a suffix of the source. Its starting
offset is zero or one and the object size has a singleton range of six
bytes. On main these expressions failed the constant-input check before
the field scanner ran. For a known object the scanner now takes an upper
bound on the remaining bytes from path facts. Before applying any
conversion it requires proof that at least one actual zero lies inside the
object on every active path. A byte outside the object cannot supply the
terminator. An inconclusive proof retains the existing fallback.

## Validation

On main `bb126f7a5` three safe controls returned FAILED on both data
models. A fourth control with a width-limited suppressed integer followed
by a string returned UNKNOWN. The new walker proves all three safe cases
and detects the insufficient space in the fourth. A final control,
where a zero precedes the selected suffix, retains its expected
FALSE_DEREF. Native Clang runs of the two long mixed-format controls pass
with both input choices.

A 64-bit scaling check used symbolic input with a final zero and format
`%7s%4d%7s`. The digit walk is linear per field, though solving the
resulting checks can still dominate the total time.

| Source bytes | Walk seconds | Total seconds |
| --- | ---: | ---: |
| 48 | 0.055 | 0.272 |
| 128 | 0.101 | 1.711 |
| 256 | 0.228 | 5.694 |
| 512 | 0.533 | 12.795 |

The nightly 32-bit valid-memsafety task now gives the expected
FALSE_DEREF in 11.0 seconds at 214 MB. Of 194 selected CTests, 179
passed and 15 were existing skips. All ten new runs passed.

Follow-up issues: none.
