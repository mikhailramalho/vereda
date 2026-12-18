# Proving handle storage after shared reads

The symbolic handle support in #2137 checks a private array at pthread_create.
If the index comes from a global, the SC read is still unconstrained at that
point. Even storing a value masked to one bit just before reading the index
left a two-element handle array unprovable (#2116).

Check alignment and private storage validity in the state at creation.
For any condition that cannot yet be proved, check the guarded violation
again after the SC encoding has constrained the reads. A possible violation still refuses
the encoding. Assuming validity would discard executions with bad indices.

At both 32 and 64 bits the three sc_shared_index_create tests originally
returned UNKNOWN. The masked index now gives SUCCESSFUL for the assertion
that the joined worker set x and FAILED for its converse. With two bits
of index and two cells, the result stays UNKNOWN. Native ASan and UBSan
replays of the assertion pair exited with 0 and 42 at both widths.

Deferring every handle check also moved simple proofs behind the full SC
encoding. In three alternating local runs of pthread_keys_exhaust, keeping
the early proof reduced median solve time from 17.042 s to 0.496 s, wall
time from 18.00 s to 1.09 s and peak memory from 196 MB to 73 MB. All six
runs gave SUCCESSFUL.
