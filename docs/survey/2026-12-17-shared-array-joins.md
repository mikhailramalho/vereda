# Shared array joins after unresolved writes

On the cilled dp83640 input the first bound has 964 initialized bytes.
One arm still holds them in the known byte map. The other has flushed
them into shared arrays with 122 intervening stores on a branch. Reading
the latter arm once per byte creates 964 data reads and 964 provenance
reads. A symbolic write can hit the byte, so skipping it based on the
identity of its index expression would be unsound.

For a byte known on just one side, when both sides use shared storage
and their backing arrays differ, flush the object before joining. A
later read selects from the chosen array, equivalent to choosing between
the same reads on each side. This defers alias decisions until a byte is
actually needed. Existing object partitions keep their previous policy.

A separate bound-one SMT dump counts 5,247 stores and 2,489 selects
before and 3,319 stores and 570 selects after on cilled. On cpp the
dump grows from 4,252 stores and 4,732 selects to 4,692 and 5,204.
There a later choice exposes more constant reads past the 256-store
scan into a 721-store prefix. Symbolic reads across initialized object
tables remain on both inputs. The diagnostic dumps have 34 checks,
while both ordinary runs have 32.

## Measurements

Compared cef239961 with this change using LP64, incremental BMC,
k-induction and unreach-call. The 60 second limit includes compilation.
First solve time for timeouts is a lower bound measured from the solver
progress line. Peak RSS covers the command and its children.

| Input | First solve before / after (s) | Peak RSS before / after (MiB) | Both outcomes |
| --- | ---: | ---: | --- |
| dp83640 cilled | >57 / >57 | 2780 / 1987 | timeout |
| dp83640 cpp | >28 / >28 | 1554 / 1436 | timeout |
| object_partition_alias_safe | 0.001 / 0.001 | 45 / 45 | successful |
| object_partition_dead_float_false | 0.013 / 0.013 | 45 / 45 | failed |

These runs show lower memory at the deadline without establishing a
solve time improvement. A solver equivalence test checks a symbolic
object and offset for both orders of the join.

Follow-up issues: #2068
