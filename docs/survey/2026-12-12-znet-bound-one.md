# Issue 1389 revisited on the znet Ethernet driver

Main at `bd20445e` exhausted its address space during the first Bitwuzla solve. It returned exit 6 without a property verdict. The ldv-consumption YAML specifies LP64 despite the `32_7a` filename prefix. Both runs used its preprocessed C input, Clang 23, `-m64`, `unreach-call.prp` (expected true), incremental BMC and k-induction. The 300 s kill deadline and 4,294,967,296-byte address-space limit covered the frontend and its children.

| Main run | Walk (s) | Walk peak (MiB) | Time in solver before OOM (s) | Wall (s) | Peak RSS (KiB) |
|---|---:|---:|---:|---:|---:|
| Reproduction | 3.074 | 119 | unavailable | 62.69 | 3,455,828 |
| Timestamped repeat | 3.146 | 120 | 46.511 | 50.06 | 3,430,216 |

The solver aborts before printing its own timer. The repeat measures wall time between the solving message and the allocation failure. Both walks produced 13 checks and 117 symbols. The walk peak and whole-run RSS distinguish solver growth from the cost of constructing the terms.

Main at `7198a15ee`, run with the same settings and without a dump, timed out at 300 s during the first solve. It walked in 0.331 s (86 MiB), entered Bitwuzla 0.569 s after launch, and spent approximately 299.4 s there. Sampling the verifier process’s resident high-water mark every 0.2 s observed 2,286,556 KiB before the kill. The expected TRUE verdict remains unverified on both revisions.

## Bound-one formula

Setting the maximum bound to one also disables early unrolling of loops with a known finite bound. That diagnostic gave three checks and five symbols. To obtain the failing walk with `--dump-smt-only`, use `--max-k-step 384 --k-step 384`. This preserves the default finite-unrolling horizon and stops after emitting bound one. The resulting walk reproduced the 13 checks and 117 symbols. The dump combines safety and loop-cut obligations. Its final disjunction is distinct from an individual solver phase.

| Bound-one dump | Bytes | Distinct terms | Named definitions | Assertions | select | store | ite | concat |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Main at bd20445e | 4,159,879 | 81,653 | 18,847 | 3,649 | 26,950 | 6,480 | 27,144 | 10,045 |
| Main at 7198a15ee | 2,168,456 | 45,044 | 10,630 | 3,496 | 10,083 | 5,411 | 11,570 | 2,535 |

Distinct terms count structurally interned leaves and applications in definition bodies and assertions after resolving named definitions and local lets. The last four columns count printed operator occurrences. The `7198a15ee` comparison uses the first formula from a solve with SMT dumping enabled.

The longest printed main definitions are `@def873` (125,440 characters, pointer provenance) and `@def872` (109,064 characters, data). Each contains 391 byte stores for object 18. Global allocation follows prepared IR order. Object 18 is the 392-byte `znet_netdev_ops` constant at input line 5249, a table of 49 pointer slots including eight named callbacks. The probe installs its address in `dev->netdev_ops` at line 5367. Conditional reads of the old arrays occur within those stores. The next pair, `@def7904` and `@def7905`, contains 114 stores each across objects 60–62 and occupies 26,313 and 26,172 characters. These counts describe the serialized definitions, not an allocation profile.

The dominant assertion family comes from packet copies. The prepared IR retains three variable-length memcpy calls in `znet_send_packet` (lines 5540, 5543, 5548) and three in `znet_rx` (5815, 5819, 5824). Sending or receiving across the end of a ring splits the copy into two ranges. The symbolic destination, offset and length produce range tests. Inside that range a read takes the pre-copy source byte and provenance. Outside it the read must see the previous destination contents. At joins, reads through stores or array choices instantiate these equations for underlying copies. On main, 1,907 assertions define data reads and 1,562 define provenance reads. Of these 3,469 equations, 1,568 use literal addresses in object 18. Thus the large callback table and packet-copy constraints interact. The longest single term accounts for only 3% of the dump.

Main at `7198a15ee` already eliminates the callback table from the two longest definitions. It still emits 2,003 copy-data and 1,315 copy-provenance equations. A trial flushing constant struct initializers at the existing large-object threshold produced a byte-identical dump. The table is smaller than that threshold. The difference between the two recorded revisions predates this investigation.

Following named definitions from the final disjunction alone reaches 1,945 named terms on main at `bd20445e` and 1,503 at `7198a15ee`, with no copy-array symbol in either closure. Other constraints do refer to those arrays. As a diagnostic, I started from **every** assertion except the copy-read definitions, followed each referenced array to **all** its read definitions, and iterated to closure. This reaches 12 of 34 copy arrays on main at `bd20445e` and 18 of 48 at `7198a15ee`. Respectively 1,005 and 2,042 copy-read equations lie outside that closure. I used the printed equations only to measure reachability. A production solver must identify total definitions at their creation site and account for later incremental queries and witness evaluation before it can omit them.

A second trial expanded reads through stores and conditionals containing copy-array definitions using the ordinary read-over-write and read-over-choice identities, bounded by the existing fold depth. It spent the entire 300 s in the first walk without emitting a formula. This trades array equations for repeated construction of conditional reads on shared paths. I discarded both experiments.

Pruning the remaining preservation equations would need a way to distinguish total memory definitions from semantic assumptions, select definitions for each query, and activate additional ones when later checks or witness reads observe their arrays. Distinct symbolic indices can alias, so a textual match on a read index cannot establish independence. The earlier LDV base-case investigation describes this mechanism under issue 1600. Whether it suffices to prove znet remains open. With neither trial yielding a smaller usable encoding, there is no retained verifier change for a before/after sample or new C regression.

Follow-up issues: #1389, obtain the expected TRUE verdict for znet under the resource limit. #1600, evaluate query-dependent activation of total copy and provenance definitions.
