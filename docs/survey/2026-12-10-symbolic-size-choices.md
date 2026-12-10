# Sizes of objects reached through integers (#1274)

Restricting the choice of sizes to constant sizes (to spare the tracker
`esbmc-unix2/27_exStbFb.c`) cost the table probe of #1237 its gain: 22 s at
N = 32 against 0.4 s. Its objects all have the constant size of `struct node`.
What fell back was another leaf: bytes that hold an integer rather than a
pointer carry the provenance 0xffffffff, which names no object, so a table
cell read from them had size `select(sizes, 0xffffffff)`. That is a read at
a constant index, not a symbolic size, and it made `size()` drop the whole
choice for one array read at a symbolic object.

Such a leaf now keeps its constant-index read inside the choice. Objects with
a really symbolic size, as the tracker's image buffers, still keep the one
read of the array for the whole pointer. Solve seconds (median of three, on
the loaded main machine):

| probe | before | after |
|---|---:|---:|
| table, N = 16 | 6.4 | 0.14 |
| table, N = 32 | 22.1 | 0.41 |
| table, N = 64 | 96.4 | 0.84 |
| obj, N = 128 | 0.64 | 0.61 |
| tracker 27_exStbFb | 69 | 73-80 |

The tracker's runs, two side by side on the same cores, are 5 to 15 per cent
slower than with the restriction alone, but within main's range on the same
machine (67-82 s); allowing every symbolic size still takes it past 300 s.
`tests/vereda/mem_size_foreign_choice.c` reads through a table whose cells
mix constant-size objects, null and a pointer made from an integer, whose
size must stay unknown; `tests/memory_addresses.cpp` gains the same case.

Follow-up issues: none.
