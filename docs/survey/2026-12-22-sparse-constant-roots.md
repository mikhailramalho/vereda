# Sparse integer constants and mixed leak roots

For a dense LLVM integer constant array containing a long zero run, fill
the extent once and store only nonzero elements. This still scans the
input linearly. The number of element stores follows the nonzero count.
Keep padded elements on the recursive path.

For non-field roots with uniform integer provenance underneath the byte
overlay, only aligned known first bytes can start a heap word. Keep
declared slots separate and retain the full scan for other backing arrays.
Stop reading a word on definite non-heap provenance.

Three alternating pairs against 76baac707 in a local Release build on
LLVM 23.1.6 used an explicit LLVM array of 100,000 i32 elements starting
with 1, 2, 3 and ending in zeros. A volatile load of the final element
verified in 196 versus 29 ms median with reported peak memory 85 versus
38 MB. Clang may already split such C initializers into smaller constants.
The mixed root has a correctness test only. Of 189 selected C fixtures,
188 passed and one skipped.

Follow-up issues: none.
