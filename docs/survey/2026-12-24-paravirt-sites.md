# Keeping the answer for a paravirt call's global

An asm `call *$n` through a global the program only declares runs a function
outside the program. To prove that, `callsOutside` in `src/ir/load.cpp` scans
the module for asm text that names the global and for uses that could write
it. It did this again at every call site.

It now keeps the globals it has proved. The proof does not depend on the
site. Lowering an asm removes its text, or replaces the asm by one with the
same text, so it adds no name. The only uses of a proved global it adds are
the modelled calls, which the proof allows. So a proof stays true. A refusal
may not: a read of the global by asm refuses it until that asm becomes a
load. Refusals are therefore still computed at each site.

## Measurements

Loading only, user-space instructions and user CPU time. The i915 row gives
means of six interleaved runs each, the synthetic row of two.

| Module | Sites | Before | After |
|---|---:|---:|---:|
| i915, Linux 4.2-rc1 | 33 | 46.3 G, 28.0 s | 45.9 G, 26.6 s |
| synthetic, one function per site | 1600 | 112 G, 29.8 s | 1.7 G, 0.7 s |

Over 124 Linux drivers a checking build reused the answer 220 times, in 53 of
them, and computed it again each time: none differed. The loaded IR was
the same as before on all 124. On 150 regression tests with inline asm the
IR and the SMT dump were both the same.

## Not adopted: the matching of facts to claims in the float boxes

An audit proposed an index from inputs to facts for `refuteByBoxes`, and a
visit stamp instead of a set in `Formula::cone`. Over 242 floating-point and
neural-network tasks the matching took 0.03 s in all, by a timer. The cones matter most
on `tanh_w16_r3_case_0_safe`: 1.14% of all instructions, 0.98% with the
stamp. The task times out either way. Neither was kept.

Follow-up issues: none
