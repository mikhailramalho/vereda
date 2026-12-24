# Integer scanf assignments to shared storage

In the 24 December BenchExec run, goblint-regression/04-mutex_20-stdfun_rc
stopped at the threaded call to __isoc99_scanf. Main bb126f7a5 reproduces
the refusal. The program scans a decimal field of width nine into a global
that another thread increments. The sequential input summary changes
private memory and cannot expose this write to the race detector.

Use the existing integer conversion parser and the result's assignment
count. An assignment takes place only when the count exceeds the number
of preceding assignments. Suppressed conversions consume no argument.
A count of zero or EOF therefore preserves the original values. Mixed
private and shared destinations use the same typed store as sscanf.
A narrow field includes the optional sign and any base prefix. The value
of a shared-input conversion must fit the destination and have a spelling
within that width.

Each assignment gets its own event clock so repeated writes to one
destination keep their order. Shared scans of stdin take the stream lock.
An ordinary access in another thread can still interleave. The return
count constraint also applies to prefixes ending before the last field.
The stream input remains nondeterministic, with no persistent input bytes
across calls. Dynamic formats and non-integer conversions retain their
refusal.

## Measurements

Using the nightly wrapper with ILP32, no-data-race, incremental BMC and
k-induction, the revised Release build reports FALSE_DATARACE at bound
one in 0.018 to 0.040 seconds. The witness points to the increment on line
14 and the scanf on line 21. The earlier sc_scanf_shared_unknown control
now reaches its assertion. Its native check supplies the digit 7 on stdin.

The new controls cover EOF, partial assignments, suppression, signed and
unsigned field widths, mixed storage, repeated destinations, competing
scans, a concurrent write and an unsupported floating-point conversion.
The scanf selection passed 179 tests with six existing FUTURE skips and
four existing KNOWNBUG skips.

Follow-up issues: none.
