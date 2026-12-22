# Sharing the Rust standard library across regression shards

The drift report in #2311 compares 6fe6edd88 with e858b2250.
rust_vec_push_assert went from 0.217 to 12.509 seconds, even though its
walk and solve took about 0.028 seconds combined. The earlier run had
already paid 9.09 seconds for rust_heap_assert. Independent runners since
60dc6291a (#1941) make the first Rust test on each shard pay for extracting
and linking the standard library. Concurrent cold starts can also repeat
that work on the same machine.

Build the cache in pack with the frontend's own extraction routine. Include
the exact module in the archive digest inventory. After checking both
compiler versions, restore calls the same routine. Normally it finds the
module immediately. Moving a downloaded compiler changes its real path,
so in that case restore prepares the replacement before running tests.
No test ordering or time accounting changes.

## Local validation

With LLVM 23.1.6 and rustc 1.100.0, three independent rust_vec_push_assert
runs with empty caches took 1.002, 1.004 and 0.995 seconds. Immediate
repeats took 0.255, 0.256 and 0.256 seconds. This explains a source of noise
without attributing all runner latency to linking.

Packed a four-shard plan with 15,975 registrations including the new
distance tests from #2420. Restored it to two distinct directories.
Both passed digest and inventory verification. Each first Rust run gave
the expected assertion failure in 0.520 and 0.339 seconds respectively,
leaving the module's inode, timestamp and hash unchanged. The module
was 3,162,136 bytes before compression. A wrapper at a new real path
with the same rustc version produced a separate key and a subsequent hit.

Follow-up issues: #2311
