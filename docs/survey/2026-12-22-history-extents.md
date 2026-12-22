# Fixed allocation extents in memory-safety induction

A historical allocation tag can stand for many distinct allocations. To answer
a size observation, walk back through the SSA choices and PHIs from the base
of a constant displacement. Require every non-null origin to be a direct
malloc or calloc with the same constant byte extent. Check the calloc product
for overflow at the pointer width. This establishes a fact for every generation
without reusing another generation's bytes, address or lifetime. If origins
disagree or any size varies, the observation still stops the step.

A pointer equality with null can guard a query. Other pointer equalities use
the existing independent history comparison abstraction. The step still
refuses lifetime checks, frees and memory contents. The bounds part of
an unused load and the size query used by the realloc model can consume the
extent separately.

## Validation

The safe regression uses the previous iteration's allocation size to guard
an out-of-bounds write. It advances from UNKNOWN to TRUE by induction at k=1
on both ILP32 and LP64. Reversing the guard gives FALSE_DEREF on both.
A varying-size twin allocates eight bytes and then seven at the same site.
The step refuses the size observation and the base finds the invalid write.
The 313 focused heap, history, object-size and exit checks passed, as did
the two runs of the additional varying-size twin.

For native checks I built the first two programs with GCC and ASan at
-m32 and -m64, supplied four loop iterations, and implemented the model size
query with __sanitizer_get_allocated_size. Leak checking was disabled.
Both safe builds reached the explicit abort without sanitizer diagnostics.
Both false builds reported a one-byte heap-buffer-overflow.

## Nightly sample

The input lists came from run 50969192448. I ran the wrapper on 34e6b7644
plus this change using --incremental-bmc --k-induction, 60 seconds per case,
two CPUs per task, 16 GiB address space and LLVM 23.1.6. Both C model bitcodes
were present. Earlier incomplete builds were excluded.

The fixed-size change alone solved **0 of 148** previously unresolved TRUE
tasks. All timed out. The first remaining observations were 62 dereference
checks, 35 stores, 24 other calls and one pointer-to-integer conversion.
Twenty-six runs had no historical refusal before timeout, including all
24 uthash cases. The list below records each task by its first refusal.

The 148 previously solved controls gave identical verdicts on local main and
this change. There were 66 TRUE, 67 FALSE_MEMTRACK, 9 FALSE_DEREF and 4
FALSE_FREE, all correct. Both builds timed out on memsafety/lockfree-3.3 and
the ldv-validator s3c-hwmon driver. The sum of control wall seconds was
402 on main and 398 with the change. No wrong verdicts occurred.

## First remaining observations

### `__vereda_check_deref` (62)

- `busybox-1.22.0/basename-2`
- `busybox-1.22.0/dirname-1`
- `busybox-1.22.0/head-2`
- `busybox-1.22.0/printf-2`
- `busybox-1.22.0/yes-2`
- `forester-heap/dll-01-2`
- `forester-heap/dll-circular-2`
- `forester-heap/dll-optional-1`
- `forester-heap/dll-queue-1`
- `forester-heap/dll-rb-cnstr_1-1`
- `forester-heap/dll-rb-sentinel-2`
- `forester-heap/dll-reverse`
- `forester-heap/dll-sorted-2`
- `forester-heap/dll-token-1`
- `forester-heap/sll-01-1`
- `forester-heap/sll-buckets-1`
- `forester-heap/sll-circular-1`
- `forester-heap/sll-optional-1`
- `forester-heap/sll-queue-1`
- `forester-heap/sll-rb-cnstr_1-1`
- `forester-heap/sll-rb-sentinel-1`
- `forester-heap/sll-reverse_simple`
- `forester-heap/sll-sorted-2`
- `forester-heap/sll-token-2`
- `list-ext-properties/list-ext`
- `list-ext-properties/list-ext_1`
- `list-ext-properties/list-ext_flag_1`
- `list-ext-properties/simple-ext_1`
- `list-ext-properties/test-0513_1`
- `list-ext3-properties/sll_of_sll_nondet_append-1`
- `list-properties/alternating_list-1`
- `memsafety-broom/dll`
- `memsafety-broom/dll-backwards`
- `memsafety-broom/dll-fst-data`
- `memsafety-broom/dll-fst-shared`
- `memsafety-broom/dll-lst-data`
- `memsafety-broom/dll-lst-shared`
- `memsafety-broom/dll-middle-data`
- `memsafety-broom/dll-middle-shared`
- `memsafety-broom/sll`
- `memsafety-broom/sll-fst-data`
- `memsafety-broom/sll-fst-shared`
- `memsafety-broom/sll-lst-data`
- `memsafety-broom/sll-lst-shared`
- `memsafety-broom/sll-middle-data`
- `memsafety-broom/sll-middle-shared`
- `memsafety-broom/sll-nested-sll`
- `memsafety-broom/sll-nested-sll-inline`
- `memsafety-broom/sll-nested-sll-lst-data`
- `memsafety-broom/sll-nested-sll-twice`
- `memsafety-broom/sll-shared-after`
- `memsafety-broom/sll-shared-before`
- `memsafety-broom/sll-shared-sll`
- `memsafety-broom/sll-shared-sll-after`
- `memsafety-broom/sll-shared-sll-before`
- `memsafety-cve/json-parserFixed`
- `memsafety-ext/skiplist_2lvl`
- `memsafety-ext/skiplist_3lvl`
- `memsafety-ext/tree_dsw`
- `memsafety-ext/tree_of_cslls`
- `memsafety/test-0513`
- `verifythis/linked-list-removal`

### `store` (35)

- `busybox-1.22.0/cut-3`
- `busybox-1.22.0/expand-2`
- `busybox-1.22.0/logname-1`
- `busybox-1.22.0/uname-2`
- `busybox-1.22.0/uniq-2`
- `busybox-1.22.0/uudecode-1`
- `busybox-1.22.0/whoami-incomplete-2`
- `coreutils-v8.31/split_3args_ok`
- `hacl-star/Hacl_Bignum256_32_arithmetic_dynamic`
- `hacl-star/Hacl_Bignum256_32_arithmetic_fixed`
- `hacl-star/Hacl_Bignum256_arithmetic_dynamic`
- `hacl-star/Hacl_Bignum256_arithmetic_fixed`
- `hacl-star/Hacl_MAC_Poly1305_stream_dynamic`
- `hacl-star/Hacl_MAC_Poly1305_stream_fixed`
- `heap-manipulation/merge_sort-2`
- `heap-manipulation/sll_to_dll_rev-2`
- `list-ext-properties/test-0232_1-2`
- `list-ext3-properties/sll_length_check-2`
- `list-ext3-properties/sll_nondet_insert-2`
- `memsafety-broom/linux-hlist-fst-data`
- `memsafety-broom/linux-hlist-lst-data`
- `memsafety-broom/linux-hlist-middle-data`
- `memsafety-ext/dll_extends_pointer`
- `memsafety-ext/tree_parent_ptr`
- `memsafety-ext/tree_stack`
- `memsafety-ext2/length_test03-1`
- `memsafety-ext2/optional_data_creation_test04-2`
- `memsafety-ext2/split_list_test05-2`
- `memsafety/lockfree-3.0`
- `memsafety/test-0219`
- `memsafety/test-0232-2`
- `memsafety/test-0234-1`
- `memsafety/test-0235-2`
- `memsafety/test-0236`
- `memsafety/test-0237`

### No historical refusal (26)

- `memsafety-ext/tree_cnstr`
- `memsafety/test-0504`
- `uthash-2.0.2/uthash_BER_test7-1`
- `uthash-2.0.2/uthash_BER_test7-2`
- `uthash-2.0.2/uthash_BER_test9-2`
- `uthash-2.0.2/uthash_FNV_test7-1`
- `uthash-2.0.2/uthash_FNV_test7-2`
- `uthash-2.0.2/uthash_FNV_test9-2`
- `uthash-2.0.2/uthash_JEN_nondet_test2-2`
- `uthash-2.0.2/uthash_JEN_nondet_test3-2`
- `uthash-2.0.2/uthash_JEN_nondet_test4-3`
- `uthash-2.0.2/uthash_JEN_test7-1`
- `uthash-2.0.2/uthash_JEN_test7-2`
- `uthash-2.0.2/uthash_JEN_test9-2`
- `uthash-2.0.2/uthash_OAT_test7-1`
- `uthash-2.0.2/uthash_OAT_test7-2`
- `uthash-2.0.2/uthash_OAT_test9-2`
- `uthash-2.0.2/uthash_SAX_test7-1`
- `uthash-2.0.2/uthash_SAX_test7-2`
- `uthash-2.0.2/uthash_SAX_test9-2`
- `uthash-2.0.2/uthash_SFH_nondet_test2-2`
- `uthash-2.0.2/uthash_SFH_nondet_test3-2`
- `uthash-2.0.2/uthash_SFH_nondet_test4-3`
- `uthash-2.0.2/uthash_SFH_test7-1`
- `uthash-2.0.2/uthash_SFH_test7-2`
- `uthash-2.0.2/uthash_SFH_test9-2`

### `__list_add` (7)

- `heap-manipulation/bubble_sort_linux-1`
- `memsafety-broom/linux-list-fst-data`
- `memsafety-broom/linux-list-lst-data`
- `memsafety-broom/linux-list-middle-data`
- `memsafety-broom/sll-nested-linux-list`
- `memsafety/test-0102-1`
- `memsafety/test-0134`

### `__vereda_check_offset` (3)

- `list-ext-properties/test-0217_1`
- `memsafety/test-0217`
- `memsafety/test-0218`

### `realloc` (2)

- `array-memsafety-realloc/array-realloc-2`
- `memsafety-cve/zchunkFixed`

### `hid_register_report` (2)

- `ldv-memsafety/memleaks_test23_1`
- `ldv-memsafety/memleaks_test23_3`

### `create_item` (2)

- `list-ext-properties/test-0214_1`
- `memsafety/test-0214`

### `free` (1)

- `ldv-memsafety/memleaks_test17_2-2`

### `ptrtoint` (1)

- `argv-c/plexinc_plex-home-theater-public_getdelim`

### `xchroot` (1)

- `busybox-1.22.0/chroot-incomplete-2`

### `memstream_sync` (1)

- `busybox-1.22.0/hostid`

### `mkfifo` (1)

- `busybox-1.22.0/mkfifo-incomplete-1`

### `xmalloc_realpath` (1)

- `busybox-1.22.0/realpath-1`

### `bb_warn_ignoring_args` (1)

- `busybox-1.22.0/sync-2`

### `xatou` (1)

- `busybox-1.22.0/usleep-2`

### `reinit_unicode` (1)

- `busybox-1.22.0/wc-2`

Follow-up issues: none
