# Heap addresses below the first page boundary

The old layout started every object at 4096 or above. In the two
s3c-hwmon variants a successful allocation must have an address no
greater than 2012. The old layout therefore removed that path.

A symbolic boundary separates two increasing sequences of fresh objects.
Only heap objects can start below 4096. The boundary can move above
4095 so a low allocation can extend into later pages without overlapping
ordinary objects. Choosing 4095 and placing every object in the ordinary
sequence retains all previous placements. Both sequences exclude zero,
preserve alignment and reserve the one-past address. Reusing a freed slot
advances neither sequence. A low integer loaded as a pointer can denote
a heap object, so the invalid-address check now consults its decoded
object. The environment still generates null or ordinary addresses.

The boundary is the unsigned maximum of 4095 and a symbolic value.
An unconditional lower-bound assertion changed the constraint epoch
even for induction walks that never observe addresses. Taking the
maximum admits the same boundaries and leaves those walks unchanged.

## DeviceDriversLinux64

Of the 31 expected FALSE tasks solved only by ESBMC in the 49d1f9767
comparison, five define the 2012 bound. The other commit-tester task
and all nine linux-3.4-simple tasks use unsigned -4095, which admits
ordinary addresses. The table counts expected FALSE verdicts with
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
After switching to the maximum expression, both variants again reached
the same errors at the same bounds in 0.81 and 25.95 seconds respectively.
The other three low-bound cases reached bound 3 and timed out. The
ten unsigned -4095 controls kept nine timeouts and one UNKNOWN for an
unsupported global alias.

Follow-up issues: none
