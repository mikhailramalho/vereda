# Checking call targets in the lowering's fallback

#838 first checked every indirect call's target before the chain of `p == @f` tests that `lowerCalls` builds. On `esbmc-unix2/26_exStbKey`, bound 2 then solved in 97 s instead of main's 0.9 s, with peak memory of 1,713 MB instead of 146 MB.

The three calls in `getRCInput` (`dfb->CreateInputEventBuffer`, `eventBuffer->WaitForEvent` and `eventBuffer->GetEvent`) have no compatible function in the program. Before #838, the lowering sent them straight to `__vereda_unknown_target`, and LLVM deleted the loads of the pointers. The check kept those loads. The walker then read three fields through objects of unknown origin and checked those reads: that alone cost 23 s. The checks on the loaded values cost the rest, most of it in `invalidCode`'s comparison of a raw address with every exposed object (97 s down to 32 s without it).

**Adopted.** The check sits in the fallback branch, the one the chain reaches when the pointer is no compatible function of the program. Where the value is at hand anyway (a constant, or a load the chain's tests or the program also use), null, data objects and function offsets get ESBMC's messages as before. A pointer loaded only to be called is not checked, as on main, so its load is still deleted and nothing is read for it. ESBMC reports such a call as a NULL call; Vereda does not.

| `26_exStbKey`, bound 2 | Checks | Solve | Peak |
|---|---|---|---|
| main | 11 | 0.9 s | 146 MB |
| check before the chain | 30 | 97 s | 1,713 MB |

With the check in the fallback, the whole test (`--max-k-step 8`) takes 2.8 s against main's 4.0 s on the same machine.

**Not adopted.**
- Passing null to the check in place of a pointer loaded only to be called kept the load out, and gave ESBMC's NULL report. But the check then ignored the program's own tests of the pointer. `if (callback) callback(1)`, with an external `callback`, failed as a NULL call inside the `if`. ESBMC gives the same false alarm there.
- Checking that load as it is brings back the cost: `26_exStbKey` took 163 s. The guarded call above then fails as "Data object accessed with code type", because an unknown external pointer may hold any exposed object.
- Making every address-taken function a candidate, called with missing arguments unconstrained, so that the fallback means "no function at all", brings back #775. A pointer read from memory nothing initialised then reaches functions of any type, and `fnptr_void_mismatch` (reduced from an LDV task that is expected true) answers FALSE_REACH. SV-COMP's rules say a task that checks reachability has no undefined behaviour, so on such tasks the type filter loses nothing.
- With pointer checks off, ending the paths that call through null, as the crash of a real run does, would mean reading the pointer that this change avoids reading. It would also be the one check that the property does not count but that still prunes paths. Under the same rules, it changes no answer on a valid task.

Answering UNKNOWN when the fallback is reachable under properties it does not violate (unreach-call, no-overflow) is not done here.
