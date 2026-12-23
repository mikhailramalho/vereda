# Separate original runtime string addresses from fresh heap bases

On 5fea9a754 the #2393 example reported FALSE_REACH with the unreach-call
wrapper at both widths. The first nine argv slots have modelled objects.
Later slots draw their initial pointer bytes from a symbolic word array.
Decoding those bytes after malloc could give the new object's base.

A symbolic set of addresses contains each non-null runtime string start.
Each successful heap allocation excludes its base from that set when
the layout is used. This choice leaves all address bits available and
allows repeated entries. Filtering the original words before byte
extraction preserves the property through copies and leaves later
program stores alone. The same rule covers envp. This models distinct
starts only. It does not establish bounds for unmodelled strings or
exclude arbitrary interior offsets.

The wrapper now reports TRUE for the example and for a symbolic slot
saved before allocation at both widths. Explicitly writing the new
pointer to argv[10] still gives FALSE_REACH. Checks for a null terminator
passed, and two runtime slots could still compare equal. All 154 focused
CTest cases passed, including two native provenance tests run separately.

For deref_garbage_argv with --unwind 2 --multi-property, median verifier
time over nine alternating pairs on the same bitcode went from 0.348 s
to 0.394 s at 32 bits and from 0.793 s to 0.915 s at 64 bits. The extra
array lookup applies even when the program never calls malloc.

Follow-up issues: none
