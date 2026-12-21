# A lambda's definition keeps its own select

sv-benchmarks' aws-c-common/aws_byte_buf_write_from_whole_buffer_harness
(unreach-call, expected TRUE) gave FALSE from #2229 on. The counterexample
uses no layout fact. Its formula has b.buffer and src.buffer as objects 3
and 4, disjoint, and the copy loop in memcpy_impl summarised as a lambda
over object 3. The final read in assert_bytes_match indexes the lambda at
ite(malloc succeeded, (3, len + i), (0, len + i)), since b.buffer still
carries malloc's null arm in the index term.

Terms::uncached asserts select(L, j) == def(j) the first time a read through
stores or choices reaches lambda L at index j. That equation went through
Terms::eq, which pushes a comparison with an ite into its arms and simplifies
the other side under each arm's guard (pushed and given). Under the guard
"malloc succeeded and j is in the written range", the index folded to
(3, len + i), and the select there reduced to the lambda's own definition.
The arm then equated the definition with itself, and nothing constrained the
summary's element at j, so the solver picked a byte that differed from the
source. #2229 changed the terms the layout gives, which exposed it; the fold
dates from #539.

The definition is now built as a plain equality, so its select stays
literal. A select that is its own definition (havoc inside its range) still
adds nothing.

tests/vereda/lambda_definition_guarded_index.c keeps the harness's shape: a
copy loop through malloc'd buffers, a ptrtoint compare that makes them
observed, and a read through the summary. It gives FAILED at #2229 and
SUCCESSFUL with this change, and runs clean natively under ASan and UBSan.

Follow-up issues: none
