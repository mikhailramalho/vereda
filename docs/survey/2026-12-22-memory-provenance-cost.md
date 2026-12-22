# Memory provenance work and rollback

Compared against d6bb3f0c3 on LLVM 23.1.6 using three paired release runs
with -m64 --property valid-memsafety. The leak_bytes_exit_intact fixture
with the global byte array enlarged to 32768 bytes went from 47 to 44 ms
median verifier time at 46 MB. A loop allocating 32 eight-byte blocks,
returning on allocation failure and copying the pointer bytes to successive
aligned slots of an 8192-byte global before exit, took 4.953 and 4.986 s
at 124 MB median. Both stayed safe. These are small local measurements.

An earlier version combined symbolic provenance guards before the address
guard, moving the loop median from 5.153 to 6.199 s. The final version
rejects constant mismatches first and keeps guard order for symbolic bytes.
It builds the word once if any target remains possible.

Candidate IDs use the same inline capacity as their cached representation.
At provenance forks the first arm copies its overwritten set only when it
creates a new nonempty entry. Object rollback releases table byte maps so
a speculative path cannot retain their trie nodes via this cache.

The leak, memtrack, provenance, rollback, pointer table, copy source,
memcpy and memmove selection passed 499 tests with the two existing
leak_bytes_uintptr skips.

Follow-up issues: none
