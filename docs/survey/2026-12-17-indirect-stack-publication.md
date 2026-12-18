# Indirect publication of shared stack storage

Fixes #2131. Allocation-site discovery now closes over pointer stores in
published objects, starting with spawn arguments and globals. The closure
follows interior addresses, values stored into pointer-load cells, and
direct-call parameters in both directions. It selects whole allocation sites conservatively; encoded object
identities and byte offsets remain unchanged. Objects without a publication
path retain private storage treatment.

Selecting these sites creates the existing shared-stack lifetime records and
collects their mutex fields before initializers execute. Pointer publication
admission now accepts these records only while live at the publication clock.
Every subsequent byte access and synchronization-field use retains its own
lifetime check, including frame exit in another thread.

Mutex pointers loaded from published fields depend on SC read-from constraints.
Their finite identity domain is therefore audited after those constraints are
complete. The original call guard records a possible out-of-domain pointer,
and that execution continues until admission rejects it; branch splitting
must not silently discard it. Null and expired-pointer regressions cover this.
Thread return values retain their separate escape restrictions.

## Measurements

All active non-coverage property pairs of the four named tasks were measured
with their declared ILP32 model, property files, incremental BMC and k-induction,
a 60-second wall limit and an 8 GiB address-space cap. These are local elapsed
times under concurrent test load, not performance comparisons. The baseline is
main ce445bb60. All ten baseline pairs returned UNKNOWN: bounded_buffer and
one_time_barrier_twice_2t needed resolved mutex objects; the LDV tasks needed
initialized live mutex storage.

| Task | Property | Before seconds | After seconds | After verdict |
| --- | --- | ---: | ---: | --- |
| pthread-complex/bounded_buffer.c | unreach-call | 1.81 | 1.61 | UNKNOWN |
| pthread-complex/bounded_buffer.c | valid-memsafety | 1.04 | 1.06 | UNKNOWN |
| pthread-complex/bounded_buffer.c | no-overflow | 0.87 | 1.16 | UNKNOWN |
| pthread-complex/bounded_buffer.c | no-data-race | 1.19 | 2.19 | UNKNOWN |
| ldv-races/race-3_2-container_of-global.i | unreach-call | 1.13 | 12.63 | FAILED |
| ldv-races/race-3_2-container_of-global.i | valid-memsafety | 0.8 | 15.55 | SUCCESSFUL |
| ldv-races/race-3_2-container_of-global.i | no-overflow | 0.92 | 13.04 | SUCCESSFUL |
| ldv-races/race-3_2-container_of-global.i | no-data-race | 0.29 | 20.55 | SUCCESSFUL |
| pthread-divine/one_time_barrier_twice_2t.i | no-data-race | 0.68 | 2.2 | UNKNOWN |
| ldv-races/race-3_2b-container_of-global.i | no-data-race | 1.25 | 15.82 | FAILED |

All five answers match the task metadata. The four bounded_buffer properties
now reach an excluded pthread_cond_destroy operation on allocation failure.
The barrier task now reaches synchronization storage needing a resolved whole
object. These are distinct synchronization API/storage restrictions after
admitting the indirectly published mutex fields; full task admission is not
claimed here.

## Regression evidence

Seven new C fixtures run in both data models. Safe and false fixtures cover
both publication routes and interior offsets; the field-safe case stores
through a helper. They also check an unrelated private record. The field-expiration argument record is global so only the indirectly
referenced frame expires. Expiration
fixtures require the lifetime/storage refusal, and a nullable published field
requires the same refusal rather than silently pruning its invalid arm.
Native ASan/UBSan replay exits zero for safe fixtures and 42 at reach_error for
false fixtures. Refusal fixtures replay a live schedule successfully; they
still permit invalid schedules in the verifier. LeakSanitizer is disabled
because this container cannot perform its process inspection.

The existing global republication regression now expects SUCCESSFUL: its
worker stores a still-live spawn argument in a global and joins before the
owner exits. Its old refusal expectation and comment described the restriction
removed here.

## Review correction: loaded pointees and private cells

The initial closure incorrectly treated a pointer load as publication of the
address it loaded from. In thread_memtrack_transfer, publishing the pointer
returned by pthread_join through a global consequently selected the private
join-result cell as shared. This caused the unchanged private-scalar join check
to refuse a valid program.

Pointer loads now follow the pointer values stored into their source object,
without publishing the source cell's address. An actual address publication
still selects that cell through the ordinary address walk. No join-result
admission condition was relaxed. The existing transfer test protects private
join-result storage. The global interior-pointer safe fixture now loads through
a volatile private pointer cell, checking that discovering its shared pointee
still works.

sc_shared_escape_unknown was a safe program with a live stack object through
the join. It is renamed sc_shared_escape_safe with a SUCCESSFUL expectation and
an updated comment. Its new sc_shared_escape_false twin reaches reach_error on
the value the worker writes through the global slot. Native ASan/UBSan replay
returns 0 and 42 respectively.

The `ctest -R '(sc_|thread_|pthread|mutex|join|memtrack)'`
completed with sc_native included: 644 passed, 153 skipped, zero failed
across 797 selected entries. CTest summary: `100% tests passed, 0 tests failed
out of 797`; `Total Test time (real) = 176.74 sec`. sc_native passed in
127.56 seconds. The skipped entries include existing imported/FUTURE tests;
no new skip expectation was added. thread_memtrack_transfer, both escape twins,
and both data models of the volatile-pointer-cell fixture passed. The final
build and git diff --check also passed.

Follow-up issues: none
