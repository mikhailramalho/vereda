# Proving standalone condition lifetimes

The review of #2771 found that activating the synchronization ledger for
condition variables could lose proofs on valid programs. Merging #2775
restored the object extent of allocated conditions, including fields of
heap records. Heap storage stays with that checked model.

For direct objects in a closed sequential entry function, the existing
ownership analysis now also propagates condition and attribute lifetimes.
It unions possible states on each incoming edge and checks every possible
state before removing any synchronization call. A zero-initialized global
POSIX condition can have a first static use or an explicit initialization.
An automatic condition needs explicit initialization. Destroy ends that
lifetime and permits a new initialization. A default attribute must be
live at initialization, and destroying the attribute later leaves the
condition valid. The certificate requires unobserved attribute statuses
and refuses setters, raw accesses, escaping objects and waits.

A signal or broadcast on a proven live condition cannot have a waiter in
this setting. Removing the certified calls allows ordinary loop proofs
without projecting unknown synchronization state across a loop header.
The memory-safety proof copy admits only conditions and attributes.
Programs with worker threads keep their existing model.

## Measurements

On LLVM 23.1.6 with incremental BMC and k-induction up to bound four, the
review examples gave these verdicts at both 32 and 64 bits. The baseline
is 9af4f73d7 merged with main 38405e05a.

| Program | Property | Merged baseline | With certificate |
| --- | --- | --- | --- |
| Explicit default attributes | unreach-call and valid-memsafety | UNKNOWN | TRUE |
| Destroy then initialize again | unreach-call and valid-memsafety | UNKNOWN | TRUE |
| Signal loop | valid-memsafety | UNKNOWN | TRUE |
| Signal loop | unreach-call | TRUE | TRUE |
| Heap condition, signal status used or discarded | both | TRUE | TRUE |

The automatic condition reuse test and the heap field test also pass.
A signal after a conditional destroy, a destroyed attribute, an undersized
heap allocation and a second initialization of a live condition still
give UNKNOWN. The error after successful broadcast remains reachable.
Native 32-bit and 64-bit runs of the new defined controls returned zero,
and the false twin exited with 42. The 64-bit runs used ASan and UBSan.

Follow-up issues: none.
