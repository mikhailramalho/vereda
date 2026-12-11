# Size-query encoding experiments for #1059

The goal was not met. No verifier change is retained.
The working tree adds two correctness tests for joined symbolic copy and fill ranges.
The false test finds an overwritten first byte. The other test checks zero and nonzero lengths.

All launches used CPUs 50–59. There were at most two verifiers at once.
Each verifier ran under gnutimeout -s KILL. The build used the supplied fresh build configuration.
The dependency cache provided camada 0.27 and Bitwuzla 0.11.1.
Logs, formulas, scripts, rejected patches and provenance are under scratch/.

The following date-2 pairs each have one completed sample, not three-run medians.
Times are summed walk and solve wall seconds from the verifier. CPU seconds include the frontend.
Distributing reads through joins gave base/head walk 2.291/2.439 and solve 160.084/166.817.
Total CPU seconds were 162.22/169.16. Peak RSS was 1458/1363 MiB.
Also distributing through stores gave walk 2.269/4.935 and solve 150.065/185.462.
Total CPU seconds were 152.21/191.18. Peak RSS was 1444/3302 MiB.
That encoding cut the bound-11 dump from 2163 assertions to 332 but grew it from 2815285 to 9216384 bytes.
A scalar definition for each range length gave walk 2.220/2.249 and solve 152.116/153.674.
Total CPU seconds were 154.23/155.74. Peak RSS was 1471/1454 MiB.
Defining lengths by one constrained array read gave walk 2.399/2.362 and solve 163.822/181.030.
Total CPU seconds were 164.67/177.47. Peak RSS was 1462/1623 MiB.
All completed date-2 runs reported FALSE_OVERFLOW.

Naming the complete joined read added definitions for intermediate reads too.
Its dump grew to 4129 assertions and 15219246 bytes. Its solve was interrupted and is excluded.
Two probes substituted path equalities and singleton bounds into size expressions without solver queries.
Neither recovered a size in date-2. The second probe also rebuilt reads to a fixed point.
Its dump matched the base byte for byte at 2163 assertions.
A probe of a universal array definition did not complete in 15 seconds, even with an 8-bit index.
No quantified encoding is retained.

The first saved-base trial lacked adjacent model bitcode. It is excluded.
The valid trials copied the same models beside the saved binary; hashes are in scratch/provenance.json.
Partial openrazer runs are excluded. No three-run validation or 32_floppy timing comparison was completed.
Native ASan/UBSan ran 48 safe cases and 36 false-test cases, with 27 intended assertion violations.
Leak detection was disabled because this sandbox rejects LeakSanitizer's ptrace operation.
Required regression-suite results are recorded in scratch/ctest-vereda.log and scratch/ctest-kinduction.log.
Vereda selected 3469 cases: 3452 passed, 5 skipped, and 12 launcher failures passed on rerun.
The launcher fixes supplied the adjacent Rust compiler metadata and preserved process groups with --foreground.
The Rust rerun passed 28 cases. K-induction passed 189 cases and skipped 27, with no failures.

## Box validation

Base commit: 101b64e19b1bbe5e1600233f1a95fce7deadbc63.
Experimental heads used that same commit plus the rejected patches in scratch/provenance.json.
There is no accepted head commit or verifier patch. The job forbids creating commits.
The store-expansion head is scratch/stores.patch, SHA256 caeed14fe9789fca35ae4e7598a611ca9a3f1ce8b6c58bff2280e944406e5abc.
Date task: /home/mgadelha/tools/sv-benchmarks/c/busybox-1.22.0/date-2.yml and date-2.i, LP64, no-overflow.prp.
Openrazer task: /home/mgadelha/tools/sv-benchmarks/c/memsafety-cve/openrazer.yml and openrazer.i, ILP32, valid-memsafety.prp.
The property files are under /home/mgadelha/tools/sv-benchmarks/c/properties/.
The C tracker is tests/esbmc/32_floppy.c with its RUN header flags.
The requested tests/esbmc/32_floppy.c.ll is absent from this checkout.
A copy from /home/mgadelha/tools/vereda/tests/esbmc/32_floppy.c.ll is saved as scratch/32_floppy.c.ll.
scratch/measure.py records the full CI-style frontend commands in each run's JSON file.

Follow-up issues: #1143 (singleton sizes and shared range-read definitions), #1144 (native functional-array definition).
