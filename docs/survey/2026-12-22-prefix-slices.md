# Constant addresses and masked slices

Compare a concatenated index's constant high bits with the same bits of
a full address before keeping a store. Equal prefixes still require the
low bits to match. The direct test covers 96-bit indices in both orders.
Constant and ordinary extraction share the same decisions for uniform
mask slices. Bitwise complement reverses each signed or unsigned range,
and a symbolic AND is bounded by either operand's unsigned upper bound.

At d6bb3f0c3, LLVM 23.1.6 Release, three-run median verifier times were
unchanged for funnel_shift (40 ms), struct_fields_copy_return (12 ms)
and mem_provenance_select (24 ms). These are regression controls.
The direct term test checks removal of the disjoint stores and masks.
All 198 focused Vereda tests passed.

Follow-up issues: none
