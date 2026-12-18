# Detached workers and indirect handle reads

For #2152, the SC walker checks join and detach against the same set of
create occurrences. The first successful operation consumes joinability.
Detach returns without waiting for a result. The worker keeps its own end
event, and accesses after detach can race with that worker. A second
operation on the same occurrence raises a lifecycle admission obligation.

The handle audit follows copies by their byte range so a neighbouring field
can hold numeric data. When a shared pointer selects a handle for a direct
join or detach, the walker proves that every enabled read selects an audited
global handle cell at a known offset. This proof uses the schedule's memory
constraints. A numeric table entry that happens to hold a worker number
cannot establish provenance.

I ran the 13 thread-join-counter tasks listed in #2152 using the preprocessed
ILP32 inputs and no-data-race property. At unwind 2, seven reported a race.
At unwind 3, both remaining race cases (inner-race-4 and outer-race-4)
reported a race too. The four safe cases gave UNKNOWN at unwind 2 because
finite thread coverage was incomplete. None rejected detach.

Follow-up issues: #2152, #2072
