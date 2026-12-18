# Threaded output with variable read lengths

The threaded output model for #2150 previously required a constant byte
count for fwrite and rejected string arguments to formatted output.
Both lengths can depend on values that become known only when the
sequentially consistent memory events are linked.

For fwrite, guard each byte by the requested size times count. Saturate an
overflowing product so wrapping cannot remove a read. Keep zero-length
results at zero and allow short writes through the requested count.
For a narrow string, the guard also requires every earlier byte to have
been nonzero. This includes the terminator itself and excludes bytes at or
past a nonnegative precision. LLVM can fold simple formats to puts or fputs,
so the linked models for those calls use the same read rule. The stream
check includes implicit stdout.

Use the existing string bounds of 4096 bytes for known extents and 32 for
unknown extents. Include the first invalid byte for smaller objects so the
usual memory checks see overruns. Where the object may continue, require
the completed event graph to rule out reads beyond the bound. An unresolved
continuation gives UNKNOWN. The model still excludes wide strings, %n,
dynamic formats, used printf and fprintf results, and modified streams.

The 18 ILP32 property runs for the reorder_2, reorder_5 and twostage_3
families on base 68272671f with this change reached __isoc99_sscanf and
returned UNKNOWN. Threaded input is handled separately in #2172.
