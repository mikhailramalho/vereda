# Proving handle storage after shared reads

The symbolic handle support in #2137 checks a private array at pthread_create.
If the index comes from a global, the SC read is still unconstrained at that
point. Even storing a value masked to one bit just before reading the index
left a two-element handle array unprovable (#2116).

Capture alignment and private storage validity in the state at creation.
Check the guarded violation after the SC encoding has constrained the reads,
alongside the other admission checks. A possible violation still refuses
the encoding. Assuming validity would discard executions with bad indices.

At both 32 and 64 bits the three sc_shared_index_create tests originally
returned UNKNOWN. The masked index now gives SUCCESSFUL for the assertion
that the joined worker set x and FAILED for its converse. With two bits
of index and two cells, the result stays UNKNOWN. Native ASan and UBSan
replays of the assertion pair exited with 0 and 42 at both widths.
