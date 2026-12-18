# Publishing callbacks across threads

For #2072, the walker already checks unresolved indirect calls after SC
read-from constraints become available. A statically initialized callback
can pass that check. Storing the same callback at runtime still failed the
pointer publication check, which recognized data storage and null but
omitted code objects.

The memory stage already allocates a distinct permanent object for each
function whose address is taken. The publication check now accepts its
exact entry address. This does not grant data access to code objects.
When a worker reads a callback the dispatch check still has to exclude
every schedule reaching the unresolved arm.

## Regression cases

On e14036d29 both new programs returned UNKNOWN under unreach-call. On
ILP32 and LP64 the walker now proves the post-join callback writes 42 and
finds the error reached through a stack record published across a barrier.
The barrier test reads a participant count of two or three with scanf.
Only the two-participant schedule can reach the call. The existing test
that can set a callback to null still returns UNKNOWN.

## Benchmark check

I used the 11 named examples, the remaining cases from the barrier
destruction survey, the input barrier variants and the pthread-driver-races
tasks with unreach-call. The resulting 41 distinct tasks are a sample.
The issue does not list all 44 original task names. I used each YAML file's
input and data model, incremental BMC, a 4 GiB address-space limit and a
100-second wall limit per task.

The baseline and patched build agreed on all 41 outcomes. Each matched 19
true and 19 false verdicts. Both timed out on pthread/stack-2 and two
pthread-driver-races cases, char_generic_nvram_nvram_unlocked_ioctl_write_nvram
and char_generic_nvram_read_nvram_nvram_unlocked_ioctl. At fixed unwind
three the patched build reported FALSE_REACH for stack-2 in 8.56 seconds.
No case reported an unsupported threaded operation. The gain here is on
runtime callback publication in the regressions above.

Follow-up issues: #2072
