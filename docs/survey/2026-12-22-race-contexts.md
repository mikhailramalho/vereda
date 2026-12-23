# Reuse successful race scans

A helper reached with the same function, spawn and protection has the
same accesses. Main additionally needs the outer call site for dominance
and reachability. Workers use the spawn for both order checks. Keep the
active recursion refusal and memoize only completed scans. Deduplicate
per-object accesses with their complete protection and byte interval.
Repeated spawns still pair writes with themselves.

Sorted inline owner and child bindings keep control keys independent of
schedule insertion order. Thread identifiers start at one, leaving zero
for absent keys. Finite membership uses pointer identity. I omitted the
pointer intersection cache because the protocol step accepts only direct
accesses and the number of pairs can grow quadratically.

Three paired Release runs against 76baac707 gave the following medians.

| Direct analysis | Main | Patch |
|---|---:|---:|
| One worker with 8,000 writes to the same global | 136 ms | 3.86 ms |
| A worker calling a depth-13 binary helper DAG | 144 ms | 0.12 ms |
| Two protocol proofs with ten short-lived workers | 111 ms | 77.9 ms |

All three controls retained their proofs. Adding an unordered write in
main to the helper case made both builds decline the proof. All 289 local
focused CTests passed.

Follow-up issues: none.
