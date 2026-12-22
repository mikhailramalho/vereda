# Workers inherit mutex initialization from their creator

In last night's 60 second run, the goblint-regression funloop and tricky
address tasks timed out while still walking bound 1. Their main initializes
ten mutex fields in a loop and then starts 10,000 workers, each of which
locks every field. The walk itself stays linear: the symbol count grows by
72 per worker. The time went into the admission check at the end of the
walk. A field mutex starts in the uninitialized state, so every worker lock
pushes the obligation "the old value is not uninitialized". Only main holds
a local initialization certificate, so each worker obligation went to the
solver with the complete SC formula, and one of these queries searched the
interleavings of all workers.

Counted on 28-race_reach_70 with the create loop cut to N workers (ILP32,
unreach-call, first bound):

| N | admission query, slowest | walk before | walk after |
| --- | --- | --- | --- |
| 2 | | 0.135 s | 0.017 s |
| 3 | | 0.765 s | 0.023 s |
| 4 | 1.803 s | 1.793 s | 0.031 s |
| 5 | 8.783 s | 6.622 s | 0.040 s |
| 6 | | 56.5 s | 0.048 s |
| 8 | | over 60 s | 0.072 s |
| 16 | | | 0.217 s |
| 32 | | | 0.763 s |
| 64 | | | 3.01 s |
| 128 | | | 13.7 s |
| 10,000 | | over 60 s | 28 to 37 s |

An initialization in the creating thread before the create happens before
every event of the worker. No later operation stores the uninitialized
value: init stores a typed zero, lock stores the owner or the value it
read, unlock stores zero or the value it read, and destroy is a read. So
along SC order every read after the initialization sees an initialized
value. The create now copies the creator's initialization certificates into
the worker, and the worker starts with them, just as the creating thread
keeps its own after an init. Nested creates pass them on. Ownership
certificates are not inherited. The certificate is a guard term, so a
conditional initialization still proves only its own paths; an
initialization after the create gives the worker nothing.

The formula changes only where the inherited certificate proves the lock
initialized: the lock guard loses the conjunct "old value is not
uninitialized". On main the admission check proved that conjunct implied by
the formula, and the argument above proves it directly, so the two formulas
have the same models.

## Tasks

60 seconds each, the SV-COMP wrapper, two runs at a time:

| Task | Property | Before | After |
| --- | --- | --- | --- |
| 28-race_reach_70-funloop_racefree | unreach-call | no walk done | walk 32.6 s, solving |
| 28-race_reach_71-funloop_racing | unreach-call | no walk done | walk 33.9 s, solving |
| 28-race_reach_72-funloop_hard_racing | unreach-call | no walk done | walk 28.7 s, solving |
| 28-race_reach_73-funloop_hard_racefree | unreach-call | no walk done | walk 29.8 s, solving |
| 28-race_reach_70-funloop_racefree | no-overflow | no walk done | walk 43.0 s, solving |
| 28-race_reach_71-funloop_racing | no-overflow | no walk done | walk 39.9 s, solving |
| 28-race_reach_73-funloop_hard_racefree | no-overflow | no walk done | walk 35.4 s, solving |

None gives a verdict within 60 seconds yet. The tricky address tasks
(74 to 77), the regions tasks and race_reach_23 still finish no walk at
bound 1 either way, and the 28 MemSafety tasks run on this change also
finish no walk. 04-mutex_36-trylock_nr reaches the same bounds. No verdict
changed. The sequential trackers are unchanged (median of three):
32_floppy.c.ll 63.0 s before, 59.5 s after; 27_exStbFb.c.ll 1.85 s before,
1.88 s after.

## Other leads

- src/concurrency/sc.cpp:423, the read-from loop: each read of a shared
  cell is compared with every write to it, so a lock taken by all N workers
  costs N squared terms. After this change the walk grows from 0.22 s at 16
  workers to 13.7 s at 128 (1.5 GB), and sequentiallyConsistent takes two
  thirds of the walk at 64 workers. The funloop tasks fold about 180 workers
  at bound 1; a linear encoding for such a cell would bring their 30 second
  walk to a few seconds.
- src/walker/walker.cpp, finishThreads' admission check "invalid shared
  pointer escape" on 09-regions_17-arrayloop_nr (valid-memsafety): 25.5 of
  the 29.3 second walk at bound 3 goes to these solver queries, one per
  published heap pointer.
- Read-write locks keep per-thread certificates the same way; they could
  inherit across a create too, but no task in this family needed it.

Follow-up issues: none
