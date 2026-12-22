# A live header pointer in loops with releases

The lifetime argument in #2434 applies to all allocations from a loop
without releases. In a loop that frees objects, a single site can have
both live and dead generations. Here the induction invariant applies to
one SSA value at the header. That value is null or a live heap base.

Entry must supply null. Each backedge must supply null or a direct
loop-local allocation with the common constant extent already required
by the bounds proof. Every possible release in the loop and its callees
must be a direct free of the old header value in this loop. Therefore
a replacement allocated before the free is distinct from the still-live
old object. A replacement allocated after the free can reuse its address
and still starts a new lifetime. Either way the backedge restores the
invariant.

At an observation, walk forward from all releases without crossing the
header. Reject an earlier free in the same block or any path back to the
observation, including a cycle back to the same free. This works for
conditional releases without assuming any branch predicate. The free
check requires the header base itself. Scalar accesses can use constant
offsets and keep their null and bounds checks. No summary tag is marked
dead and no claim about another alias follows from tag equality.

A helper that frees through a formal, a reallocation, or a pointer
loaded through a link does not qualify. For example, in VerifyThis
linked-list-removal the traversal in removeBetter reads a link through
a pointer to a field and would need a separate argument about the list.
Follow-up issues: #1734.

## Validation

At both ILP32 and LP64 the new safe regression changed from UNKNOWN
on 3ac63565c to TRUE at k=1. It allocates the next object before writing
the previous one's last byte and releasing it. The step refused the
dereference after a conditional free through an alias and the one after
a backedge retained the freed pointer. It also refused a second free.
The base returned FALSE_DEREF, FALSE_DEREF and FALSE_FREE respectively.
Native GCC ASan with leak detection disabled and a driver returning true
on the first four nondeterministic calls reached the explicit abort for
the safe program and diagnosed both use-after-free cases and the double
free at both widths.

The induction and history CTest selection had no failures in 1,723 runs
with 11 skips. After adding the retained-pointer twin I ran all eight
new cases again and all passed.

## Paired measurements

I ran both valid-memsafety lists with the wrapper, incremental BMC and
k-induction, a 60 s wall limit, a 16 GiB address-space limit and two
CPUs per job. Five jobs ran concurrently. The baseline and candidate
were Release builds. Some baseline runs overlapped compilation and
regression tests, so single-run timing and depth differences do not
establish a speedup.

All 148 solved controls agreed, with 66 TRUE, 67 FALSE_MEMTRACK,
9 FALSE_DEREF, 4 FALSE_FREE and the same two timeouts. On the unresolved
list both builds completed the same 12 uthash test7 tasks by full
unwinding at 1001 and timed out on 136. Neither build returned a wrong
verdict. Only BusyBox uudecode-1 logged different observations. Main
reached a store while the candidate timed out before reporting the
result for the first bound. On a paired repeat both builds completed
bound 1, refused the same store and timed out during bound 3. The
table retains the original measurements.

The free in LDV memleaks_test17_2-2 reads `array[j]` on
the error path after the allocation loop, outside the invariant.

The last completed bound was unchanged on 142 tasks, higher on 3 and
lower on 3. The table records a completed bound only when the driver
reported the bound too small or proved the property at that bound.
Zero means neither appeared before timeout. A dash means no historical
refusal was logged. A named callee identifies a call.

| Unresolved input | First historical observation (main / candidate if different) | Main | Candidate |
|---|---|---:|---:|
| `array-memsafety-realloc/array-realloc-2.yml` | `realloc` | 29 | 31 |
| `verifythis/linked-list-removal.yml` | `__vereda_check_deref` | 9 | 9 |
| `ldv-memsafety/memleaks_test17_2-2.yml` | `free` | 7 | 7 |
| `ldv-memsafety/memleaks_test23_1.yml` | `hid_register_report` | 3 | 3 |
| `ldv-memsafety/memleaks_test23_3.yml` | `hid_register_report` | 3 | 3 |
| `list-ext-properties/list-ext.yml` | `__vereda_check_deref` | 7 | 7 |
| `list-ext-properties/list-ext_1.yml` | `__vereda_check_deref` | 7 | 7 |
| `list-ext-properties/list-ext_flag_1.yml` | `__vereda_check_deref` | 15 | 15 |
| `list-ext-properties/simple-ext_1.yml` | `__vereda_check_deref` | 15 | 15 |
| `list-ext-properties/test-0214_1.yml` | `create_item` | 1 | 1 |
| `list-ext-properties/test-0217_1.yml` | `__vereda_check_offset` | 1 | 1 |
| `list-ext-properties/test-0232_1-2.yml` | `store` | 9 | 9 |
| `list-ext-properties/test-0513_1.yml` | `load` | 3 | 3 |
| `memsafety-cve/json-parserFixed.yml` | `__vereda_check_deref` | 9 | 9 |
| `memsafety-cve/zchunkFixed.yml` | `realloc` | 7 | 7 |
| `memsafety-ext/dll_extends_pointer.yml` | `store` | 9 | 9 |
| `memsafety-ext/skiplist_2lvl.yml` | `__vereda_check_deref` | 3 | 3 |
| `memsafety-ext/skiplist_3lvl.yml` | `__vereda_check_deref` | 3 | 3 |
| `memsafety-ext/tree_cnstr.yml` | `-` | 1 | 1 |
| `memsafety-ext/tree_dsw.yml` | `__vereda_check_deref` | 1 | 3 |
| `memsafety-ext/tree_of_cslls.yml` | `__vereda_check_deref` | 1 | 1 |
| `memsafety-ext/tree_parent_ptr.yml` | `store` | 1 | 1 |
| `memsafety-ext/tree_stack.yml` | `store` | 3 | 3 |
| `memsafety-ext2/length_test03-1.yml` | `store` | 15 | 15 |
| `memsafety-ext2/optional_data_creation_test04-2.yml` | `store` | 3 | 3 |
| `memsafety-ext2/split_list_test05-2.yml` | `store` | 1 | 1 |
| `memsafety/lockfree-3.0.yml` | `store` | 9 | 9 |
| `memsafety/test-0102-1.yml` | `__list_add` | 3 | 3 |
| `memsafety/test-0134.yml` | `__list_add` | 1 | 1 |
| `memsafety/test-0214.yml` | `create_item` | 1 | 1 |
| `memsafety/test-0217.yml` | `__vereda_check_offset` | 1 | 1 |
| `memsafety/test-0218.yml` | `__vereda_check_offset` | 1 | 1 |
| `memsafety/test-0219.yml` | `store` | 1 | 1 |
| `memsafety/test-0234-1.yml` | `store` | 1 | 1 |
| `memsafety/test-0232-2.yml` | `store` | 9 | 9 |
| `memsafety/test-0235-2.yml` | `store` | 1 | 1 |
| `memsafety/test-0236.yml` | `store` | 1 | 1 |
| `memsafety/test-0237.yml` | `store` | 1 | 1 |
| `memsafety/test-0504.yml` | `-` | 3 | 3 |
| `memsafety/test-0513.yml` | `load` | 3 | 3 |
| `forester-heap/dll-01-2.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/dll-circular-2.yml` | `__vereda_check_deref` | 9 | 9 |
| `forester-heap/dll-optional-1.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/dll-queue-1.yml` | `__vereda_check_deref` | 15 | 15 |
| `forester-heap/dll-rb-cnstr_1-1.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/dll-rb-sentinel-2.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/dll-reverse.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/dll-sorted-2.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/dll-token-1.yml` | `__vereda_check_deref` | 11 | 11 |
| `forester-heap/sll-01-1.yml` | `__vereda_check_deref` | 7 | 7 |
| `forester-heap/sll-buckets-1.yml` | `__vereda_check_deref` | 1 | 1 |
| `forester-heap/sll-circular-1.yml` | `__vereda_check_deref` | 9 | 9 |
| `forester-heap/sll-optional-1.yml` | `__vereda_check_deref` | 7 | 7 |
| `forester-heap/sll-queue-1.yml` | `__vereda_check_deref` | 15 | 15 |
| `forester-heap/sll-rb-cnstr_1-1.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/sll-rb-sentinel-1.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/sll-reverse_simple.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/sll-sorted-2.yml` | `__vereda_check_deref` | 5 | 5 |
| `forester-heap/sll-token-2.yml` | `__vereda_check_deref` | 9 | 9 |
| `heap-manipulation/bubble_sort_linux-1.yml` | `__list_add` | 1 | 1 |
| `heap-manipulation/merge_sort-2.yml` | `store` | 1 | 1 |
| `heap-manipulation/sll_to_dll_rev-2.yml` | `store` | 3 | 3 |
| `list-ext3-properties/sll_length_check-2.yml` | `store` | 7 | 7 |
| `list-ext3-properties/sll_nondet_insert-2.yml` | `store` | 3 | 3 |
| `list-ext3-properties/sll_of_sll_nondet_append-1.yml` | `__vereda_check_deref` | 3 | 3 |
| `list-properties/alternating_list-1.yml` | `__vereda_check_deref` | 15 | 15 |
| `memsafety-broom/dll-backwards.yml` | `store` | 5 | 7 |
| `memsafety-broom/dll-fst-data.yml` | `store` | 9 | 9 |
| `memsafety-broom/dll-fst-shared.yml` | `store` | 11 | 11 |
| `memsafety-broom/dll-lst-data.yml` | `store` | 9 | 9 |
| `memsafety-broom/dll-lst-shared.yml` | `store` | 11 | 11 |
| `memsafety-broom/dll-middle-data.yml` | `store` | 9 | 9 |
| `memsafety-broom/dll-middle-shared.yml` | `store` | 11 | 11 |
| `memsafety-broom/dll.yml` | `store` | 13 | 13 |
| `memsafety-broom/linux-hlist-fst-data.yml` | `store` | 3 | 3 |
| `memsafety-broom/linux-hlist-lst-data.yml` | `store` | 3 | 3 |
| `memsafety-broom/linux-hlist-middle-data.yml` | `store` | 3 | 3 |
| `memsafety-broom/linux-list-fst-data.yml` | `__list_add` | 5 | 5 |
| `memsafety-broom/linux-list-lst-data.yml` | `__list_add` | 5 | 5 |
| `memsafety-broom/linux-list-middle-data.yml` | `__list_add` | 3 | 3 |
| `memsafety-broom/sll-fst-data.yml` | `store` | 9 | 9 |
| `memsafety-broom/sll-fst-shared.yml` | `store` | 9 | 9 |
| `memsafety-broom/sll-lst-data.yml` | `store` | 9 | 9 |
| `memsafety-broom/sll-lst-shared.yml` | `store` | 9 | 9 |
| `memsafety-broom/sll-middle-data.yml` | `store` | 9 | 9 |
| `memsafety-broom/sll-middle-shared.yml` | `store` | 7 | 7 |
| `memsafety-broom/sll-nested-linux-list.yml` | `__list_add` | 1 | 1 |
| `memsafety-broom/sll-nested-sll-inline.yml` | `__vereda_check_deref` | 3 | 3 |
| `memsafety-broom/sll-nested-sll-lst-data.yml` | `__vereda_check_deref` | 3 | 3 |
| `memsafety-broom/sll-nested-sll-twice.yml` | `__vereda_check_deref` | 3 | 3 |
| `memsafety-broom/sll-nested-sll.yml` | `__vereda_check_deref` | 3 | 3 |
| `memsafety-broom/sll-shared-after.yml` | `store` | 7 | 7 |
| `memsafety-broom/sll-shared-before.yml` | `store` | 11 | 11 |
| `memsafety-broom/sll-shared-sll-after.yml` | `store` | 5 | 5 |
| `memsafety-broom/sll-shared-sll-before.yml` | `store` | 7 | 7 |
| `memsafety-broom/sll-shared-sll.yml` | `__vereda_check_deref` | 7 | 7 |
| `memsafety-broom/sll.yml` | `store` | 13 | 13 |
| `hacl-star/Hacl_Bignum256_32_arithmetic_dynamic.yml` | `store` | 7 | 7 |
| `hacl-star/Hacl_Bignum256_32_arithmetic_fixed.yml` | `store` | 15 | 15 |
| `hacl-star/Hacl_Bignum256_arithmetic_dynamic.yml` | `store` | 3 | 3 |
| `hacl-star/Hacl_Bignum256_arithmetic_fixed.yml` | `store` | 15 | 7 |
| `hacl-star/Hacl_MAC_Poly1305_stream_dynamic.yml` | `store` | 1 | 1 |
| `hacl-star/Hacl_MAC_Poly1305_stream_fixed.yml` | `store` | 3 | 3 |
| `argv-c/plexinc_plex-home-theater-public_getdelim.yml` | `ptrtoint` | 15 | 15 |
| `busybox-1.22.0/basename-2.yml` | `__vereda_check_deref` | 3 | 3 |
| `busybox-1.22.0/chroot-incomplete-2.yml` | `xchroot` | 15 | 15 |
| `busybox-1.22.0/cut-3.yml` | `store` | 1 | 1 |
| `busybox-1.22.0/dirname-1.yml` | `__vereda_check_deref` | 15 | 15 |
| `busybox-1.22.0/expand-2.yml` | `store` | 1 | 1 |
| `busybox-1.22.0/head-2.yml` | `__vereda_check_deref` | 1 | 1 |
| `busybox-1.22.0/hostid.yml` | `memstream_sync` | 15 | 15 |
| `busybox-1.22.0/logname-1.yml` | `store` | 7 | 7 |
| `busybox-1.22.0/mkfifo-incomplete-1.yml` | `mkfifo` | 3 | 3 |
| `busybox-1.22.0/printf-2.yml` | `__vereda_check_deref` | 1 | 1 |
| `busybox-1.22.0/realpath-1.yml` | `xmalloc_realpath` | 1 | 1 |
| `busybox-1.22.0/sync-2.yml` | `bb_warn_ignoring_args` | 15 | 15 |
| `busybox-1.22.0/uname-2.yml` | `store` | 7 | 7 |
| `busybox-1.22.0/uniq-2.yml` | `store` | 1 | 1 |
| `busybox-1.22.0/usleep-2.yml` | `xatou` | 15 | 7 |
| `busybox-1.22.0/uudecode-1.yml` | `store / -` | 1 | 0 |
| `busybox-1.22.0/wc-2.yml` | `reinit_unicode` | 1 | 1 |
| `busybox-1.22.0/whoami-incomplete-2.yml` | `store` | 7 | 7 |
| `busybox-1.22.0/yes-2.yml` | `__vereda_check_deref` | 3 | 3 |
| `coreutils-v8.31/split_3args_ok.yml` | `-` | 0 | 0 |
| `uthash-2.0.2/uthash_BER_test7-1.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_BER_test7-2.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_BER_test9-2.yml` | `-` | 999 | 999 |
| `uthash-2.0.2/uthash_FNV_test7-1.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_FNV_test7-2.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_FNV_test9-2.yml` | `-` | 999 | 999 |
| `uthash-2.0.2/uthash_JEN_nondet_test2-2.yml` | `-` | 1 | 1 |
| `uthash-2.0.2/uthash_JEN_nondet_test3-2.yml` | `-` | 1 | 1 |
| `uthash-2.0.2/uthash_JEN_nondet_test4-3.yml` | `-` | 1 | 1 |
| `uthash-2.0.2/uthash_JEN_test7-1.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_JEN_test7-2.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_JEN_test9-2.yml` | `-` | 999 | 999 |
| `uthash-2.0.2/uthash_OAT_test7-1.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_OAT_test7-2.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_OAT_test9-2.yml` | `-` | 999 | 999 |
| `uthash-2.0.2/uthash_SAX_test7-1.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_SAX_test7-2.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_SAX_test9-2.yml` | `-` | 999 | 999 |
| `uthash-2.0.2/uthash_SFH_nondet_test2-2.yml` | `-` | 1 | 1 |
| `uthash-2.0.2/uthash_SFH_nondet_test3-2.yml` | `-` | 1 | 1 |
| `uthash-2.0.2/uthash_SFH_nondet_test4-3.yml` | `-` | 1 | 1 |
| `uthash-2.0.2/uthash_SFH_test7-1.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_SFH_test7-2.yml` | `-` | 1001 | 1001 |
| `uthash-2.0.2/uthash_SFH_test9-2.yml` | `-` | 999 | 999 |
