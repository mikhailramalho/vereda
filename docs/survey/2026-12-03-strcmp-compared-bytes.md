# Return the bytes that determine strcmp

The framebuffer test, `esbmc-unix2/27_exStbFb`, compares a symbolic
command-line argument with several option strings. The old loop branched on
two bytes and then loaded the result bytes through the pointers at the loop
exit. Returning the difference inside the loop lets the comparison and
subtraction use the same unsigned values. On equal nonzero bytes both
pointers advance. A mismatch or a zero left byte determines the result.

The `vereda/lib_strcmp_mismatch` test checks unsigned byte ordering. It
passes with both models. The framebuffer test measures the performance effect.

Against ebbd4b6d on the benchmark machine, the framebuffer test returned
FAILED on both builds. Wall time fell from 43.61 to 31.99 s, solving from
42.67 to 31.19 s, and peak memory from 1042 to 755 MB. On the same machine,
`esbmc/32_floppy` took 27.88 s on main and 27.62 s with the change.
`esbmc-nonz3/33_s3_srvr_blast_04` took 50.11 and 50.79 s respectively.

All 17 archived ReachSafety tasks gave their expected verdict in the
200-second paired benchmark. Each CPU time changed by at most 0.20 s.
The eighteenth case, `uthash_SFH_test9-2.i --unlimited-k-steps`, returned
SUCCESSFUL on both builds. With the cores swapped between runs, uthash
took 49.10 and 48.92 s on main and 49.16 and 49.32 s with the change.
