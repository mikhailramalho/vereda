# Limit mixed pointer inverses to explicit integer casts

The mixed-load identity in [the round-trip experiment](2026-12-21-symbolic-owner-roundtrip.md)
also changed the encoding of operations that use numeric addresses internally.
Tracing the inverse cache hits showed that pointer equality used the loaded
bytes in return_address, and stores used them in incremental-26 and
33_s3_srvr_blast_04. In each case disabling just the mixed-load identity
restored the original SMT dumps. Disabling just the symbolic owner proof
left the changed dumps intact.

Keep mixed-load inverses in a separate cache, cleared with the full decode
cache on rollback. Only ptrtoint and ptrtoaddr consult it. They publish the
same base rows as ordinary address observation. Comparisons and stores keep
the original object and offset terms, including any existing simplifications
for complete integer decodes. The symbolic owner proof is unchanged.

## Reproduction

The bench for 79e7848ea reported solve seconds of 14.78 to 47.18,
43.59 to 57.83 and 87.57 to 102.73 respectively. Compare release builds
of its CI base 6096ce806, the original patch applied there and the revised
patch applied there, using LLVM 23.1.6 and Bitwuzla 0.11.1. Use the
test headers, run 2 for return_address, with 4 GiB address space and
300 seconds wall. The table gives user CPU seconds on a shared host.
Pair each revised run with a fresh base run. Return_address was faster
with the original change locally, the reverse of CI.

| Task | Original patch | Base | Revised | Verdict |
| --- | ---: | ---: | ---: | --- |
| return_address | 9.42 | 43.42, 50.63 | 44.34, 44.93 | SUCCESSFUL |
| incremental-26 | 145.73 | 112.27, 112.51 | 112.06, 112.81 | FAILED at 8 |
| 33_s3_srvr_blast_04 | wall timeout | 185.94, 174.32 | 184.69, 165.58 | FAILED at 7 |

The timeout had reached the ninth base query at bound 7. CI completed
that case with FAILED. Base and revised builds produced byte-identical
SMT dumps for all three cases through bound 8. A separate diagnostic
linked wrappers around the Bitwuzla check-sat calls. The printed formulas
and assumptions matched byte for byte at all 14 queries, including both
failing bounds. Retired user instructions differed by less than 0.02%
in each pair.

The eight-owner control still passed in 0.30 seconds wall at -m32 and
0.20 at -m64, matching the original patch, from 48.96 and 2.21 on base.
On the revised branch the vmwgfx main3 first query contained 136,802,025
bytes, 484,075 bvule and 1,216,426 ite occurrences. This retains most
of the earlier reduction from 144,380,219 bytes. The diagnostic stopped
before solving. It establishes no new verdict.

Of 247 focused CTests on the revised branch, 241 passed, two KNOWNBUG
and four FUTURE cases skipped, and none failed.

Follow-up issues: none
