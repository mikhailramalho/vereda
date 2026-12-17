# Thread refusals in UNKNOWN verdicts

For #2122 the driver carries the thread encoding error into the independent
sequential prefix walk. A prefix may find a real violation before the first
spawn. If it instead returns UNKNOWN, the final line gives the refusal and
appends the prefix stop when available. Keeping the refusal separate until
the walk finishes lets the walker record its own first incomplete check.

I reran 54 task and property pairs from the iekke comparison with incremental
BMC and k-induction, each task's data model and a 60 second limit. Six
returned TRUE. Clang rejected the atomic casts in atomic-qual-cast.
Of the 47 UNKNOWN results, four came from checks on observed thread results
without a fallback. All 43 fallback verdicts included the refusal from the
earlier diagnostic. Of these, 31 also recorded a prefix stop.

The 43 refusals included 18 mutex object cases (nine initializers, six
unresolved objects, two lifetime checks and one scalar object restriction),
six aliased handles and two free or address reuse cases. The other 17
reported excluded operations. The source locations identified nine libvsync
atomic operations, four mutex attribute initializations and four TLS key
creations.

Three regression expectations cover a prefix stopped at spawn, a verifier
atomic marker and a refusal without a separate prefix stop. Native ASan and
UBSan runs at both widths exited 0 for each and 42 for the corresponding
inverted checks.

Follow-up issues: none
