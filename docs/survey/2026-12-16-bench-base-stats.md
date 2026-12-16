# Preserve bench statistics after shard failures

The regression aggregate checks upstream job results before downloading shard
artifacts. A failed package installation therefore prevented publication of all
statistics, including measurements from successful shards. Bench then stopped at
the first run without an artifact and repeated the base suite.

Artifact downloads and publication now run even after an upstream failure. A
separate collection command validates and combines available measurement records
without requiring passing shard reports. It requires at least one record and
rejects duplicate names, duplicate filenames, incomplete records and tests outside
the inventory. The existing strict merge audit and upstream gate remain unchanged;
partial statistics cannot make the required regression check pass. The tool
artifact is also packed and uploaded whenever its build output is available.

Bench continues along first-parent history after a run with missing or empty
statistics, retaining the 50-commit bound and the stop at a code commit without a
Tests run. It logs the selected commit and run. Historical measurements only
select candidates for measurement with both binaries. An older code revision must not
supply the base binary (docs-only ancestors remain reusable): when statistics come from an older commit, bench builds
the actual base but avoids repeating its entire suite.

Shared package setup retries update and installation up to three times each,
with a 150-second process timeout and a ten-second kill grace per attempt, plus
30-second network timeouts. The key download is bounded too. This leaves the
worst-case apt retry budget within the existing 20-minute step limit.

Validation covers YAML parsing, shell syntax, partial collection with a missing
and failing shard, rejection of empty and duplicate statistics, the existing
strict aggregation checks, and mocked workflow history and apt retry scenarios.
GitHub Actions and real package mirrors cannot be exercised offline.

Follow-up issues: none
