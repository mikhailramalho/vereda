# Pointer compare-exchange during thread suspension

While rechecking #2116 at 665880a50, both libvsync/mcslock and
libvsync/rec_mcslock aborted in the ILP32 valid-memsafety walk at bound
three. The SC walker packs the old pointer and the success flag into one
bit vector. If a thread can stop before it extracts the pointer, the leak
check needs to unpack that pair to find the live pointer. It tried to use
the extracted one-bit vector as a Boolean condition.

Zero-extending the packed flag gives the same byte representation as
converting a scalar Boolean. A regression suspends a worker between
removing an allocation from a shared slot and freeing the returned pointer.
It previously reproduced the sort error and now verifies. Omitting the
free in a local control reported FALSE_MEMTRACK.

The symbolic handle and byte-transfer models from #2161 and #2137 are
unchanged. The linked-list and heap-table handle cases are covered
separately by #2152.

With the fix both ILP32 runs reached the 60-second limit during the
bound-three walk without a sort error. Neither produced a verdict.
