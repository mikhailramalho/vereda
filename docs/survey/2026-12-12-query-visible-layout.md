# When a query can omit an allocation layout

The address space has a first occupied endpoint of 1. A layout row places a
base strictly above the preceding endpoint, aligns the base and requires the
sum of the base and the object size to fit in the pointer width. A conditional
row only advances the endpoint when its allocation guard holds.

## An unread successor can constrain a read base

The hidden-successor regression converts the address of a one-byte global to
an integer and stores the address of a second one-byte global. The LP64 dump
on the comparison revision has two layout assertions. The error check asks
whether the first base equals 2⁶⁴ − 2. Its own row permits that value. The
first endpoint would then equal 2⁶⁴ − 1, so the second row has no possible
base. Main proves the check safe at both widths. Changing the comparison
from equality to inequality reaches the error at both widths.

This also gives a reason to preserve the **order in which the existing
encoder placed objects**. Reordering objects by the first check that mentions
each base could change the integer comparisons the program can satisfy.

## A sufficient condition for postponing the rows

Suppose no semantic assertion, checked expression or model read inspects any
base. If the sum of each constant allocation size plus its alignment, starting
at 1, fits the existing reservation bound, all placements have a simultaneous
solution. Start each object at the next strictly greater aligned address and
reserve space even for allocations whose guards are false. A real endpoint on
any path is at most the endpoint in this construction. The bound also covers
an unfavorable layout order. This extends any assignment of the independent
query without changing a value it reads.

The experiment buffers the existing rows in their original order. A base
under an asserted term or a checked expression publishes the chain, including
its unread successors. Symbolic sizes, an exhausted reservation bound and
address reuse also publish it. An opaque expression whose operands the term
builder cannot inspect takes the eager path. A base-table equality is itself
an assertion and may require publication. The proof does not establish that
an arbitrary subset of a chain with an observed base may be removed.

The walk registers pending placements in the constraint epoch so a suffix
which changed the layout still invalidates its rollback checkpoint. Published
rows go through the ordinary global constraint list for solver renewal.
Trace guards, assignment values, offsets and summary replay inputs are
inspected before obtaining a model. The inductive step retains eager rows
because it adds backend refinement equations in temporary solver scopes.

## What reaches the solver

The same-revision LP64 control generated 16, 32, 64 and 128 base declarations
at the four survey sizes. The candidate generated zero at each size. Both
binaries reported FAILED at every size. Expanding solver definitions and
local lets gives the identical final query on each pair. The candidate
has one assertion at each size, compared with N + 1 in the control.
At 128 objects the dump shrank from
448,274 to 399,937 bytes. The control reported 1.159 seconds solving and
111 MB peak verifier memory. With deferred layout those figures were
0.266 seconds and 82 MB.

The bound-one zr36016 dump retained 124 bases, 124 non-wrapping layout
assertions, 122 base-table equalities and 261 assertions including the final
check, on both same-revision builds. Of the 124 placements, 108 are guarded.
Following named definitions from the final disjunction on the candidate
reaches 6,594 definitions, including references to 60 distinct literal
base symbols. In 98 reached expressions there is a select from the base
table. The final check already reads addresses before adding any layout
implications as roots. Expanding the named definitions and local lets and
interning each expression by its operator and ordered operands gives the
same multiset of all 261 assertions and the same final query on both builds.

The regression suite includes the 128-object probe, the hidden-successor
twins at ILP32 and LP64, and a unit test that checks an independent guard
before observing a base and after solver renewal. Both ctest halves ran
2,611 entries with zero failures and five skips each. The native LP64
ASan+UBSan runs exited normally for the safe twin and aborted at reach_error
for the two violation tests. The i386 sanitizer executables gave the same
outcomes under qemu-i386. Direct i386 execution hit the sandbox's SIGSYS
restriction.

## Comparison method

The older comparison binary is bd20445e. The change sits on
4e5a0621a, 80 commits later. The same-revision control above was compiled
from the latter revision without the change. The timing runs used the
change's front end and Clang 23. The original survey probe inputs ran with default flags. The three named drivers and seeded inputs ran at LP64
with incremental BMC and k-induction. Using sv-benchmarks at 7512b3bc770, sort the task YAML filenames in
ldv-linux-3.4-simple and use Python random.Random(1334).sample(paths, 40).
Use unreach-call when listed and otherwise the YAML's sole property. The
sample has 37 true unreach-call tasks, one false valid-memsafety task and two
false def-behavior tasks.

The cap covers compilation and verification, 60 seconds except for 300 on
zr36016. At most two timed invocations ran together. Peak RSS is the largest
per-process high-water mark including compiler and solver children. Some
wall-clock measurements overlapped builds and regression tests on the same
cores.

## Verdicts and resources

All 40 seeded outcomes matched. Both builds proved 14 tasks, reached the cap
on 24 and rejected the two def-behavior properties before verification. The
14 proofs agree with their reachability expectations. The three named drivers
also reached their caps on both builds. A capped run gives no verdict.

The only change in outcome against bd20445e was at N = 256,
where the candidate found the expected violation. 4e5a0621a without the change
already found it, in 1.768 seconds solving with 177 MB peak verifier memory.
The candidate took 0.458 seconds and 123 MB. The measurements support
keeping the change for its effect on the obj probe. The driver comparison
does not establish an improvement on zr36016.

The table reports FALSE for a found violation and TRUE for a proof. Walk
and solve columns sum reported base and step phases. An approximation sign
includes wall time in the phase interrupted by the cap. A dash means the
verifier printed no phase timing. The seeded row numbers follow the sample
order.

| Task | Main verdict | MiB | Walk s | Solve s | Candidate verdict | MiB | Walk s | Solve s |
|---|---|---:|---:|---:|---|---:|---:|---:|
| obj16 | FALSE | 47.3 | 0.022 | 0.049 | FALSE | 47.3 | 0.005 | 0.04 |
| obj32 | FALSE | 73.9 | 0.058 | 0.29 | FALSE | 49.2 | 0.019 | 0.131 |
| obj64 | FALSE | 105.1 | 0.124 | 0.614 | FALSE | 60.3 | 0.06 | 0.257 |
| obj128 | FALSE | 167.6 | 0.207 | 1.677 | FALSE | 82.7 | 0.11 | 0.266 |
| obj256 | cap | 2156.5 | 0.848 | ≈59.174 | FALSE | 123.1 | 0.13 | 0.458 |
| zr36016 | cap | 9409.8 | 17.037 | ≈282.901 | cap | 5104.4 | 3.769 | ≈295.761 |
| usb-storage | cap | 2145.3 | 27.39 | ≈31.164 | cap | 2222.9 | 8.372 | ≈50.253 |
| znet | cap | 4628.2 | 2.97 | ≈57.053 | cap | 1593.4 | 0.357 | ≈59.473 |
| s01 rfc1051 | unsupported | 18.7 | - | - | unsupported | 18.7 | - | - |
| s02 leds-pca9633 | cap | 3156.1 | 1.248 | ≈58.445 | cap | 4017.2 | 0.863 | ≈58.968 |
| s03 hid-topseed | cap | 502.4 | 0.233 | ≈59.626 | cap | 750.3 | 0.228 | ≈59.611 |
| s04 mtdblock_ro | cap | 2241.1 | ≈47.296 | 12.698 | cap | 2242.2 | 52.837 | ≈7.153 |
| s05 ste10Xp | TRUE | 54.9 | 0.571 | 0.051 | TRUE | 56.1 | 0.06 | 0.039 |
| s06 rc-pixelview-mk12 | TRUE | 48.5 | 0.007 | 0.006 | TRUE | 49.1 | 0.001 | 0.001 |
| s07 penmount | cap | 840.1 | 0.822 | ≈58.626 | cap | 810.2 | 0.408 | ≈59.068 |
| s08 8255 | cap | 1132.3 | ≈59.020 | 0.825 | cap | 1373.8 | ≈59.603 | 0.254 |
| s09 hid-ezkey | cap | 345.5 | 0.209 | ≈59.649 | cap | 376.4 | 0.236 | ≈59.584 |
| s10 tps6507x | cap | 2094.5 | ≈49.477 | 10.42 | cap | 832.7 | 4.04 | ≈55.793 |
| s11 sym53c500_cs | cap | 1326.6 | 1.468 | ≈57.809 | cap | 2607.8 | 4.459 | ≈54.796 |
| s12 cma3000_d0x_i2c | cap | 785.0 | ≈20.446 | 39.41 | cap | 1268.1 | ≈52.682 | 7.192 |
| s13 stmpe-ts | cap | 1995.9 | 0.524 | ≈59.359 | cap | 1279.7 | 0.39 | ≈59.475 |
| s14 max1586 | cap | 2682.5 | 2.006 | ≈57.828 | cap | 1857.4 | 0.955 | ≈58.872 |
| s15 rc-avermedia-cardbus | TRUE | 49.8 | 0.002 | 0.004 | TRUE | 49.7 | 0.002 | 0.001 |
| s16 rc-real-audio-220-32-keys | TRUE | 49.1 | 0.001 | 0.002 | TRUE | 49.2 | 0.001 | 0.001 |
| s17 hampshire | cap | 860.1 | 0.582 | ≈58.855 | cap | 1275.6 | 0.778 | ≈58.524 |
| s18 test_power | cap | 5042.8 | 20.53 | ≈39.585 | cap | 4329.9 | 20.454 | ≈39.588 |
| s19 moto_modem | TRUE | 51.6 | 0.002 | 0.003 | TRUE | 51.7 | 0.0 | 0.001 |
| s20 dvb-usb-ttusb2 | cap | 3022.9 | ≈59.911 | - | cap | 1385.4 | ≈59.763 | - |
| s21 w1_ds2780 | cap | 1377.1 | ≈54.518 | 5.354 | cap | 1336.2 | ≈48.569 | 11.319 |
| s22 rc-encore-enltv2 | TRUE | 49.8 | 0.016 | 0.01 | TRUE | 49.8 | 0.002 | 0.001 |
| s23 cdc_subset | TRUE | 56.0 | 0.002 | 0.003 | TRUE | 56.1 | 0.002 | 0.003 |
| s24 mtdblock | cap | 773.5 | 0.428 | ≈59.404 | cap | 574.8 | ≈22.563 | 37.101 |
| s25 virtual | cap | 942.1 | 1.293 | ≈58.566 | cap | 1053.5 | 0.409 | ≈59.456 |
| s26 cxd2099 | cap | 1293.8 | 2.174 | ≈57.655 | cap | 1151.5 | 1.005 | ≈58.832 |
| s27 pcspkr | cap | 434.4 | ≈58.469 | 1.375 | cap | 434.7 | ≈58.397 | 1.448 |
| s28 b1pcmcia | TRUE | 53.5 | 0.012 | 0.03 | TRUE | 53.5 | 0.011 | 0.029 |
| s29 i2o_bus | cap | 878.8 | 40.222 | ≈19.641 | cap | 712.2 | ≈42.311 | 17.557 |
| s30 rc-asus-pc39 | TRUE | 49.1 | 0.001 | 0.002 | TRUE | 49.1 | 0.001 | 0.001 |
| s31 icplus | TRUE | 56.1 | 0.024 | 0.017 | TRUE | 56.2 | 0.008 | 0.017 |
| s32 speakup_txprt | TRUE | 55.2 | 0.005 | 0.05 | TRUE | 51.6 | 0.005 | 0.001 |
| s33 newtonkbd | cap | 775.4 | 0.552 | ≈58.908 | cap | 674.7 | ≈6.634 | 52.436 |
| s34 rc-tbs-nec | TRUE | 49.7 | 0.002 | 0.004 | TRUE | 49.2 | 0.002 | 0.001 |
| s35 touchwin | cap | 547.8 | 0.264 | ≈59.251 | cap | 581.8 | ≈0.372 | 58.95 |
| s36 max8903_charger | cap | 2178.0 | 1.297 | ≈58.602 | cap | 2119.9 | 0.538 | ≈59.341 |
| s37 fit2 | cap | 294.1 | ≈59.322 | 0.406 | cap | 275.3 | ≈58.749 | 0.818 |
| s38 sbc_epx_c3 | TRUE | 56.0 | 0.013 | 0.071 | TRUE | 56.6 | 0.012 | 0.057 |
| s39 rc-avermedia | TRUE | 49.1 | 0.001 | 0.004 | TRUE | 49.1 | 0.001 | 0.001 |
| s40 pps-ldisc | unsupported | 18.7 | - | - | unsupported | 18.7 | - | - |

Follow-up issues: #1663.
