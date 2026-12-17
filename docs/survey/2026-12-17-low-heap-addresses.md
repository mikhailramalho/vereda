# Heap addresses below the first page boundary

The old layout started every object at 4096 or above. In the two
s3c-hwmon variants a successful allocation must have an address no
greater than 2012. The old layout therefore removed that path.

Fresh objects form two increasing sequences. Only a heap object can
start below 4096. Its one-past address must precede the first ordinary
base, even if it extends into later pages. If no ordinary object exists
yet, its eventual first base must clear the last low one-past address.
Both sequences exclude zero, preserve alignment and reserve one-past
addresses. A reused slot advances neither sequence.

A low base equals its page offset. Using that offset in comparisons
keeps the higher bits out of later low-range constraints. An allocation
smaller than its power-of-two alignment cannot cross the boundary, even
at the last aligned position. An integer loaded as a pointer can denote
a low heap object, so the invalid-address check consults the decoded
object. The environment still generates null or ordinary addresses.

## DeviceDriversLinux64

Of the 31 expected FALSE tasks solved only by ESBMC in the 49d1f9767
comparison, five define the 2012 bound. The other commit-tester task
and all nine linux-3.4-simple tasks use unsigned -4095, which admits
ordinary addresses. The initial comparison counts expected FALSE verdicts with
incremental BMC and k-induction for unreach-call, 64-bit, 60 seconds
per task. Both runs used the original programs.

| Group | Tasks | f105c1e66 | Low heap |
| --- | ---: | ---: | ---: |
| ldv-commit-tester | 2 | 0 | 1 |
| ldv-linux-3.4-simple | 9 | 0 | 0 |
| ldv-validator-v0.8 s3c-hwmon | 1 | 0 | 1 |
| rtl8192cu, md-cluster and vfio with the 2012 bound | 3 | 0 | 0 |

Both s3c-hwmon runs timed out before the change. With low addresses
commit-tester reached ldv_error at bound 1 in 1.71 seconds and the
validator variant at bound 3 in 27.55 seconds, including compilation.
The other three low-bound cases reached bound 3 and timed out. The
ten unsigned -4095 controls kept nine timeouts and one UNKNOWN for an
unsupported global alias.

## Layout cost

The initial implementation introduced a symbolic boundary at least
4095, even without a heap allocation. An assertion enforcing that bound
changed the constraint epoch in induction walks. Taking a symbolic
maximum instead kept the epoch intact but still introduced an extra
variable into ordinary layouts.

Diagnostic variants isolated the layout from integer decoding. The
table gives elapsed seconds in separate runs, so small differences are
sensitive to load. The fixed boundary excludes crossing objects. The
boundary-only variant keeps the symbolic maximum and disables low
placement. Dropping the decode check can reject valid dereferences.
These three variants served only to identify costs.

| Variant | incremental-26 | 26_exStbKey | lib_sin_false | sc_shared_heap_forward_safe |
| --- | ---: | ---: | ---: | ---: |
| f105c1e66 | 106.19 | 22.48 | 4.78 | 5.63 |
| Symbolic maximum | 208.63 | 42.28 | 9.94 | 11.20 |
| Boundary only | 160.11 | 52.15 | 13.20 | 10.15 |
| Fixed boundary at 4095 | 154.19 | 25.43 | 5.38 | 8.74 |
| Symbolic maximum without the decode check | 212.33 | 53.24 | 15.36 | 17.16 |

The extra boundary alone slowed even lib_sin_false, which has no heap
allocations. Removing the decode check did not recover the lost time.
The first ordinary base gives the upper bound directly and removes
the extra variable. Both range ends and that first placement are part
of the induction checkpoint. No analysis of which instructions might
eventually observe a heap address is needed.

The incremental-26 program stores a pointer converted from an arbitrary
integer and compares integers obtained from two loaded pointers. Looking
only for direct integer casts of allocation results would miss address
observations through calls and memory.

## Ordinary layout and heap overflow checks

The benchmark run on 65ce8221e measured a 32_floppy slowdown from
41.60 to 112.79 seconds. This program models allocations with globals.
Constructing the one-past term with its base and publishing layout
before base rows restored the ordinary order of solver terms. In a
local comparison the original took 71.91 seconds, the changed order
193.86 and the restored order 71.42.

The same benchmark run saw github_223 peak memory rise from 645 to
1083 MB. Restoring the ordinary order alone left the local peak at
1073 MB. Replacing the constant upper bound on fixed-size heap bases
with the original unsigned addition overflow check reduced it to
531 MB in isolation. Both checks enforce the same non-wrapping bound.

## Paired checks after both changes

The two s3c-hwmon programs again timed out on cef239961. With both
changes they reached ldv_error at bound 1 in 4.82 seconds for
commit-tester and 28.55 seconds for the validator.

Each row below compares runs against cef239961 with the same flags.
All verdicts matched. The harness sums reported solver times, which
can exceed elapsed time for multiple properties.

| Test | Main solve s | PR solve s | Main wall s | PR wall s | Main peak MB | PR peak MB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 32_floppy | 69.16 | 68.51 | 72.35 | 75.92 | 2113 | 2098 |
| github_223 | 89.08 | 81.85 | 89.55 | 86.05 | 640 | 507 |
| incremental-26 | 81.21 | 113.52 | 106.98 | 144.66 | 1122 | 1091 |
| 26_exStbKey | 24.09 | 24.29 | 24.67 | 24.92 | 739 | 738 |
| lib_sin_false | 8.32 | 8.24 | 4.78 | 4.73 | 322 | 322 |
| sc_shared_heap_forward_safe | 0.26 | 0.28 | 6.04 | 4.68 | 125 | 143 |

Five tests finished within 5% of main's elapsed time or faster. The
remaining incremental-26 cost in #2056 is 35% elapsed and 40% in the
solver. Tracking the first ordinary base without projecting page
offsets cost 171.09 seconds versus 107.73 on f105c1e66. A separate
Boolean range choice also failed to recover the remaining time.
Trying an ordinary-only query before the full layout would require
rechecking negative answers and maintaining two sets of incremental
assumptions, so this design retains one query.

Follow-up issues: none
