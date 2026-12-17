# Guarded pointer stores and joined base addresses (#1837)

At 1ee3c4ce3, the first-page checks can survive even when no constant
address reaches the load. In memtrack_list_linked, a malloc result gains
a field offset before the store. Its null arm now looks like an integer
address. The store only happens on success, yet its provenance still
includes the integer case. The later load builds an address conversion
and a first-page check for that arm.

Use the store context when it proves which of two constant object IDs
is stored. Use that ID for both the provenance and the base in the
address. The offset and the no-object mark still come from the original
value. An experiment folding repeated guards in the general term builder
also shrank the bound-three formula, but did little for the full run.
It left a conditional base inside the field address.

In shared_mem1 the load chooses among several whole objects. The IDs
and addresses follow the same guards, yet subtracting a symbolic base
table lookup leaves an unknown offset. Subsequent loads then have to
consider unrelated bytes and their integer or environment provenance.
Walk the two choices together and fold the offset to zero only when every
ID is known and paired with its exact base. Keep the base lookup for
layout constraints and use the original subtraction if the proof fails.

At --unwind 3 and -m64 the SMT text from set-logic through exit shrank
from 39,021 to 2,217 bytes for memtrack_list_linked and from 65,739 to
64,696 bytes for shared_mem1.

Release builds with LLVM 23.1.6 and camada 0.27, valid-memsafety, default
incremental bounds. Mean verifier total seconds from three paired runs,
base then change. The two heap-data inputs are the preprocessed .i files.
All verdicts agreed.

| Input | Width | Base | Change | Verdict |
| --- | ---: | ---: | ---: | --- |
| shared_mem1 | 64 | 2.087 | 0.318 | FALSE_MEMTRACK |
| shared_mem1 | 32 | 0.283 | 0.238 | FALSE_MEMTRACK |
| memtrack_list_linked | 64 | 4.863 | 4.072 | TRUE |
| memtrack_list_linked | 32 | 1.736 | 1.233 | TRUE |
| hash_fun | 64 | 4.784 | 1.943 | FALSE_MEMTRACK |
| hash_fun | 32 | 2.060 | 1.129 | FALSE_MEMTRACK |

Follow-up issues: none
