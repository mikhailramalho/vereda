# Older allocations at port transfers and library calls

## What the calls do

The twelve unresolved entries in the historical unreach-call list comprise
four port transfers, four aggregate operations, and four other calls.
VEREDA_TRACE_QUERIES printed the following instructions on 31c2b91ec.

* sym53c500_cs, smc91c92_cs, w6692 and isicom use x86 REP INSL,
  INSW, INSB and OUTSW respectively. The functions have definitions.
  The uncovered calls are inline assembly inside those definitions.
* Both poseidon revisions call snprintf in usb_make_path (lines 5390
  and 5389). The formatter was linked. A no-prototype declaration of
  __VERIFIER_nondet_uint won symbol resolution over the model prototype.
  LLVM's exact function type test then failed on zero-argument calls.
  Resolve that case as the walker does, retaining the declaration,
  result type, argument and builtin checks in the formatter audit.
* atl2_probe line 8659 calls the linked strncpy with length 15. Its
  byte loop and memset padding can use normal historical operations.
  stpncpy has the same effects and returns the end pointer.
* ppp_ioctl line 8202 calls __get_user_4 via inline assembly. This has
  a separate kernel ABI with tied pointer and status registers. Keep
  the refusal. Treating arbitrary calls as overwriting only their direct
  pointer arguments would miss writes through memory reachable from them.

## Port transfers

The previous register-only treatment missed a write. At both widths the
new negative test gave TRUE by complete unwinding at 7 on main. INSW
can put 42 in the second byte of an older node while the adjacent
generation still holds zero. This reaches the error.

The C models supply an independent nondeterministic byte for each input
byte and read output bytes through volatile accesses. Iterating by unit
avoids a wrapped byte count. For x86 forward string transfers lower the
tied address and count form to a private copy of the model so a function
named insw can contain the instruction itself. The outgoing index advances
by the transfer length and the outgoing count is zero. Only native-width
address and count registers with the matching direction are accepted.
Historical loads and stores in the body follow the same rules as ordinary
code. No general opaque memory rule is enabled.

## Measurements

The two lists ran through vereda-wrapper.py with unreach-call, incremental
BMC and k-induction, query tracing, the task's architecture, two CPUs
per task and 60 s of wall time. The last bound includes base checks
between step retries. A coverage query need not have finished when the
process timed out. The final column records the last query under way or
the verdict.

| Task | Wall s, main → patch | Last k, main → patch | Coverage, main → patch | Final query or verdict |
| --- | ---: | ---: | --- | --- |
| algorithm33 | 60.27 → 60.11 | 1 → 1 | insertvalue → insertvalue (refused) | step #1 |
| vector23 | 60.17 → 60.18 | 1 → 1 | insertvalue (refused) → insertvalue (refused) | step #1 |
| vector25 | 60.17 → 60.19 | 1 → 1 | insertvalue (refused) → insertvalue (refused) | step #1 |
| sym53c500_cs | 60.27 → 60.29 | 3 → 3 | call (refused) → none | base solve |
| smc91c92_cs | 60.27 → 60.28 | 1 → 3 | call → none | base #1 |
| serio_raw | 60.18 → 60.18 | 1 → 1 | extractvalue → extractvalue | step #1 |
| w6692 | 60.19 → 60.38 | 1 → 3 | call → none | base #1 |
| ppp_generic | 60.18 → 60.17 | 1 → 1 | call → call | step #1 |
| poseidon A | 60.18 → 60.17 | 3 → 3 | call (refused) → none | base #5 |
| poseidon B | 60.17 → 60.17 | 3 → 3 | call (refused) → none | base #7 |
| atl2 | 60.29 → 60.57 | 1 → 3 | call → none | base #1 |
| isicom | 60.17 → 60.38 | 1 → 3 | call → none | base #1 |
| algorithm92 | 60.17 → 60.17 | 1 → 1 | insertvalue → insertvalue | step #2 |
| vector6 | 60.17 → 60.17 | 1 → 1 | insertvalue (refused) → insertvalue (refused) | step #1 |
| it87_wdt | 2.30 → 1.60 | 3 → 3 | call (refused) → call (refused) | FALSE_REACH |
| pc87413_wdt | 4.41 → 3.81 | 5 → 5 | call (refused) → call (refused) | FALSE_REACH |

Poseidon A is the 4a349aa-1 input and B is 4a349aa. The last four
entries are the previously solved list. Both builds got the two watchdog
violations right. The two previously solved cir2c cases and all twelve
unresolved cases timed out on both builds. No verdict got worse.

On the seven newly covered calls the step exhausted its existing retained
storage budget and returned to BMC. Four tasks reached k = 3 from k = 1.
This additional work has a cost. Peak RSS on atl2 rose from 1.32 GiB to
3.26 GiB. No new transfer bound or scheduling rule was added.

The port and strncpy twins, no-prototype formatter and register and
boundary test passed at both widths. In particular both new safe twins
prove at k = 1 and both negative twins reach the error.
The broader selection of 507 heap induction, history, assembly, port and
string regressions passed in 42.30 s.

Follow-up issues: none.
