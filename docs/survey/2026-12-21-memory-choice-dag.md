# Sharing the memory choice traversal

Six queries now use one iterative left-first postorder walk with a
caller-owned memo. Known identities precede splitting. The null check
can cache an empty term and still combine a sibling's special identity
with a direct null comparison. A missing optional instead abandons
the entire expansion for a size lookup or an incomplete known-byte load.

Size and garbage follow projected choices. Loads retain their constant
offset and field checks. Alignment, null and low-address checks split
ordinary pointer choices. The nonNull walk keeps its own logic because
it can discard an arm before traversing it.

## Checks against 4b0b214ee

A new test builds 16,384 choices, each sharing the preceding two
subgraphs. Linked against each Release library it passed with both
pointer widths under a 512 KiB stack limit. It checks size, alignment,
garbage, low addresses, cached empty null answers and a known-byte load.

Both binaries produced byte-identical SMT-LIB dumps on all 40 runs
using --unwind 3 --multi-property --dump-smt-only and each of -m32
and -m64. Inputs under tests/vereda, with the .c suffix omitted, were

- mem_nested_pointer_choice{,_false,_struct}, mem_advance_choice_fields
- mem_pointer_choice_{safe,false}, mem_outside_pointer_choice{,_true}
- deref_garbage_{null,sign}, mem_elem_memcpy_unaligned{,_fail}
- mem_uintptr_choice_{safe,false}, mem_roundtrip_table_{safe,fail}
- choice_bytes_load_{safe,false}, guarded_pointer_slot_load_false, null_libcall_choice_fail

Follow-up issues: none
