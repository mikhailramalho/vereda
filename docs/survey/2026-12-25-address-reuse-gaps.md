# Address reuse seen through pointer bytes, and inside freed blocks (#1677)

Four kinds of program fail natively because an address is used again. On main
at a48347015, a local with the same address in two calls and a block over two
joined freed ones, at the first one's start, already failed as they should.
The others still gave SUCCESSFUL.

## Pointer bytes read as integers

`Memory::reuseFreed` was set only from `ptrtoint`. A union, `memcmp` or a loop
over a pointer's bytes reads an address without one. The memory model already
gave those reads the right value; only the flag was missing.

`analysis::observesPointerBytes` now sets it too. It looks for integer reads,
and `memcmp`-like calls, whose value meets another value in a comparison or
goes where the analysis cannot follow it. The flag is set if such a read may
overlap bytes holding a pointer to a heap block, by the points-to analysis with
offsets and array strides. Copies pass pointer bytes on but do not observe
them. A program that frees nothing is not analysed.

An unknown place counts as any place. Pointers that IR preparation gives to
uninitialised locals are left out, since an access through one is undefined.
With them counted as unknown, 12 of the 48 sampled tasks that reached the
walker turned the flag on; without them 7 did, five from uthash. In the first
count each trigger was an access through a pointer with unknown targets.

InstCombine also turned two integer reads that follow pointer stores into a
comparison of pointers, which compares objects. Those reads now become
conversions before `keepAddressCompares` looks at the program.

## Blocks inside freed ones

A new block could start only where a freed one did. Two arrays in the state
kept the freed starts and the live blocks at each. They are gone: one Boolean
says whether the path has freed a heap block, and after that a new block may
go anywhere that misses the live objects. The pairwise constraints that check
this were already there. A freely placed block also needs a nonzero start,
which it used to inherit. The threaded walker takes the same rule.

## Measurements

62 tasks (heap and lists, drivers, memory safety and libraries), 60 s each,
main against the change:

| | Main | Change |
| --- | ---: | ---: |
| SUCCESSFUL | 33 | 33 |
| FAILED | 13 | 13 |
| Timeout | 16 | 16 |
| Instructions, tasks solved by both | 192.0 G | 192.7 G |

No task changed its verdict. Regression programs, in instructions:

| Program | Main | Change |
| --- | ---: | ---: |
| mem_reuse_live_address | 2.44 G | 1.22 G |
| mem_reuse_chain | 0.50 G | 0.33 G |
| kinduction_history_reuse_false | 3.62 G | 2.44 G |
| thread_heap_reuse_live | 1.19 G | 0.89 G |
| thread_heap_reuse_decode | 4.54 G | 5.69 G |

Follow-up issues: none
