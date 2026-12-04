# Checking call targets in the lowering's fallback

#838 first checked every indirect call's target before the chain of `p == @f` tests that `lowerCalls` builds. On `esbmc-unix2/26_exStbKey`, bound 2 then solved in 97 s instead of main's 0.9 s, with peak memory of 1,713 MB instead of 146 MB.

The three calls in `getRCInput` (`dfb->CreateInputEventBuffer`, `eventBuffer->WaitForEvent` and `eventBuffer->GetEvent`) have no compatible function in the program. Before #838, the lowering sent them straight to `__vereda_unknown_target`, and LLVM deleted the loads of the pointers. The check kept those loads. The walker then read three fields through objects of unknown origin and checked those reads: that alone cost 23 s. The checks on the loaded values cost the rest, most of it in `invalidCode`'s comparison of a raw address with every exposed object (97 s down to 32 s without it).

**Adopted.** The check sits in the fallback branch, the one the chain reaches when the pointer is no compatible function of the program. A pointer loaded only to be called is not read there: the check sees null, which is also what ESBMC reports for a pointer it knows nothing about. A pointer to a function of another type is still called, with extra arguments dropped and missing ones unconstrained. So where the chain skipped such a function, the check reads the pointer, and a pointer holding one passes. Where the value is at hand anyway (a constant, or already loaded for the chain's tests), null, data objects and function offsets get ESBMC's messages as before.

| `26_exStbKey`, bound 2 | Checks | Solve | Peak |
|---|---|---|---|
| main | 11 | 0.9 s | 146 MB |
| check before the chain | 30 | 97 s | 1,713 MB |
| check in the fallback | 2 | 0.4–0.6 s | 110 MB |

Its first violation is now the NULL call at line 467.

**Not adopted.** Two alternatives were considered:
- Skipping the check where the only target is unknown would drop the null check that ESBMC makes.
- Making every address-taken function a candidate, so the fallback means "no function at all", would lengthen the chain at every call through an unknown pointer.

Answering UNKNOWN when the fallback is reachable under properties it does not violate (unreach-call, no-overflow) is not done here.
