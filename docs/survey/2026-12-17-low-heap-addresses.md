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

## Shared heap and SSL checks

The benchmark on 736adf4e4 used the same head fixtures with ede5d1b42
as the comparison build. The local reproduction used the same flags
and inputs. The shared heap failure case went from 0.93 to 3.89 seconds
of walk time, and 33_s3_srvr_blast_04 went from 143.06 to 228.43
seconds of solve time.

A timed walk on the merged code spent 5.655 of 5.671 seconds checking
the validity of shared accesses and synchronization. The only heap
placement was the last object, smaller than its alignment. Its initial
low end was zero. The upper bound on the low range was unused, and
no subsequent placement consulted the updated endpoints. A chain
of low-range choices therefore cannot explain this case.

When the last aligned low position leaves room for the entire object
and its one-past address, placement needs only a lower bound. If the
ordinary range has started or the low range is empty, select the proper
endpoint and compare the base once. Otherwise a previous low object
might extend into the ordinary range, and the first ordinary placement
must clear it. The same check still applies to objects that can cross
the boundary.

Requiring every base to exceed the prior low end outside the choice
reduced the shared heap failure case but timed out on its safe companion
after 400 seconds. Comparing the unmasked low base inside the choice
instead took 13.33 seconds of walk time on the safe companion against
9.57 on main. The single comparison avoids both costs.

After merging 63472c774, the SSL solve took 145.77 seconds before
changing placement, against 165.14 on that main revision. The two
s3c-hwmon inputs still timed out on main at 60 seconds. With the
single comparison both reached ldv_error at bound 1 in 0.71 seconds
for commit-tester and 36.04 seconds for the validator.

| Test | Main solve s | PR solve s | Main wall s | PR wall s | Main peak MB | PR peak MB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 33_s3_srvr_blast_04 | 179.10 | 159.80 | 180.31 | 161.13 | 801 | 886 |
| 32_floppy | 37.04 | 34.80 | 39.81 | 37.57 | 1031 | 1032 |
| github_223 | 82.70 | 69.90 | 83.08 | 70.32 | 626 | 523 |
| incremental-26 | 122.37 | 128.31 | 142.23 | 164.09 | 939 | 953 |
| 26_exStbKey | 23.03 | 23.85 | 23.58 | 24.43 | 736 | 740 |
| lib_sin_false | 9.34 | 10.17 | 5.33 | 5.73 | 322 | 322 |
| sc_shared_heap_forward_false | 0.09 | 0.09 | 1.10 | 1.23 | 101 | 101 |
| sc_shared_heap_forward_safe | 0.24 | 0.24 | 7.82 | 1.52 | 119 | 101 |

All verdicts matched using the same fixtures and flags on 63472c774 and the revised code. The two shared heap rows give medians of three paired benchmark runs. The other rows give one pair each. The shared heap failure case remains about 0.13 seconds slower. The incremental-26 solver time is 5% higher and elapsed time is 15% higher, still above the 10% target in #2056.

## Shared heap admission

The benchmark on 0dc4bc1a3 still found shared heap tests slower, all in
the walk: the local alias failure case went from 0.41 to 2.54 seconds
and its 64-bit safe companion from 1.64 to 4.33. The time went to the
single query asking whether any shared heap access or escaped pointer
is invalid. With the low and ordinary placement terms, the solver
searched one disjunction over unrelated offsets. The walk now proves
each heap admission condition unsatisfiable on its own, starting with
pointer escapes and working back through the accesses that produce
them. All conditions are unsatisfiable exactly when their disjunction
is, so admission does not change. A new test keeps an out-of-bounds
index whose later in-bounds store must not discharge it.

Paired runs against 2b7401fe9, medians of five, wall seconds:

| Test | Main | PR |
| --- | ---: | ---: |
| sc_shared_local_alias_heap_false | 0.73 | 0.66 |
| sc_shared_local_alias_heap_false (64-bit) | 2.06 | 0.89 |
| sc_shared_local_alias_heap_safe | 1.03 | 0.99 |
| sc_shared_local_alias_heap_safe (64-bit) | 2.72 | 1.28 |
| sc_shared_heap_forward_false | 1.24 | 1.62 |
| sc_shared_heap_forward_safe | 8.52 | 2.14 |
| sc_shared_heap_bounds_unknown | 0.44 | 0.50 |
| 32_floppy | 38.60 | 38.58 |
| github_223 | 88.84 | 75.46 |
| incremental-26 | 173.17 | 189.90 |

All verdicts matched. The incremental-26 solve time is unchanged
(150.35 against 151.37 seconds); its wall time is 10% higher.

Follow-up issues: none
