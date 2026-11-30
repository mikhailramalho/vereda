# Additional projected-pointer choice coverage

Extend the #613 fix with the independently supplied v2 and v3 reproducers:
a pointer reassigned through nested choices on successive loop iterations,
and a pointer field extracted from a choice of structs containing a pointer
and a long. All arrays are initialized. Add each safe fixture and its inverted
assertion variant with -m32 and -m64 executions. These cover routes to the same
missing private-object candidates beyond the original nested-choice test.

Memory::into now uses projectedChoice after extracting the object ID, matching
Memory::candidates. Its prior unsplit equality was exact, but the walks should
recognize the same projected choices and retain the existing memoization.

The full Vereda CTest suite completes 1,073 entries with zero failures and the
existing lib_sprintf_overflow skip in 29.47 seconds. The earlier 934-entry
imported sample also has zero failures. ReachSafety BenchExec is requested
before merging to inspect verdict changes across the benchmark suites; that
external run is pending and must not be reported as completed validation.

Integrate the independently pushed safe fixtures and newer main 0e1b20c1.
Keep those fixtures rather than duplicate their passing cases; add the two
inverted-assertion variants and retain the membership-walk change.
