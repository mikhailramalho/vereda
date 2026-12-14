# Replaying the eight #1662 cases

The parallel run [49194990460][1]
reported TRUE for eight s3_clnt tasks labelled false(valid-deref).
The corresponding sequential run timed out.

I integrated the existing first-page branch (2ed5c2325) and its local
union and runtime pointer changes with c155cad2b. Address conversion
still includes earlier heap generations. At arbitrary loop headers,
unwritten bytes remain possible and each byte keeps its own choice of
provenance. The envp test checks array bounds on both source lines.

With LLVM 23 and sv-benchmarks eb5dbd4c217, all eight ILP32 tasks under
valid-memsafety changed from TRUE to FALSE_DEREF at --unwind 15. The
baseline was c3e223dae. The next main commit changed only docs and tests.
With incremental BMC and parallel k-induction all eight now report
FALSE_DEREF. Sequential k-induction reached the same result on one and
hit the local 65-second limit on seven.

The vereda suite passed 6,305 tests and skipped 75. Of the 25 changed
imports, 20 passed and five skipped. Three depend on permitting objects
in the first page and two expect a different diagnostic for null plus
an offset. See #629 and #1688 for remaining limitations.

Follow-up issues: #629, #1688.

[1]: https://github.com/mikhailramalho/vereda/actions/runs/49194990460
