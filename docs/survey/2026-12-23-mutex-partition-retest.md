# Assign complete regions before collapsing mutex sections

The first version ran the conflict audit before assigning region leaders.
A symbolic access therefore put all memory events into the unknown bucket.
Assign leaders after collecting all workers and before either conflict
audit. Each byte of a memory instruction has its site's region. Intersecting
target sets share a leader by construction, including transitive overlaps.
A missing or incomplete set disables the partition for the whole ledger.
In that case a symbolic byte aliases every region conservatively. For
concrete addresses exact object/offset identity still suffices.

With two distinct 180-int global arrays, one filled under a mutex and one
by main, and one protected symbolic write to a third array, median walk
time across nine runs each on CPU 39 was 189 ms on 09aa64c87, 191 ms with
the earlier changes merged onto it, and 168 ms with region assignment
moved. All proved the post-join assertion. The early survey measured a
different revision and did not isolate the partition.

The new test requires a symbolic write by an unlocked worker between two
protected atomic reads of the same array. It found the error at both widths,
and native replay reproduced it. SMT dumps before and after moving the
assignment matched on that test, the timing probe, and two mutex alias
controls.

Follow-up issues: none
