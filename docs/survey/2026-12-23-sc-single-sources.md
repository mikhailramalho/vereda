# Single-source reads and aligned interference

One possible writer leaves no intervening writer to exclude. An enabled
aliasing write supplies the value if it precedes the read. Otherwise the
initial-value match must hold, which is false for uninitialized storage.
Synchronization objects retain their explicit initial alternatives. A
single store also qualifies for the existing common-value encoding.

Equal power-of-two spans whose offsets have enough trailing zero bits
overlap exactly at equal offsets. Record that alignment once per access,
without relying on assumed source alignment. Keep byte interval overlap
for unequal widths or insufficient evidence.

Local LLVM 23.1.6 probes against ccaf8b637 used 64-bit unsigned arrays.
A worker storing one to each of 256 volatile elements while main reads
them reduced the SMT dump from 623857 to 540656 bytes and eliminated
all source clock symbols. Walk timings were noisy under concurrent load.
For 16 stores per thread indexed by independent nondeterministic unsigned
values masked with 511, the race dump fell from 119909 to 80485 bytes.
Three alternating pairs preserved the failing race. Median solve time
fell from 168 to 121 ms and peak memory from 65 to 55 MB.

All 1123 focused tests passed including the forwarding test built and
rerun separately. Direct clock checks cover disabled and unordered
stores, missing initialization and a filtered second source.

Follow-up issues: none.
