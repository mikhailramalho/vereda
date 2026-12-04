# Return the bytes that determine strcmp

The framebuffer regression compares a symbolic command-line argument with
several option strings. The old loop branched on the two bytes and then
loaded the result bytes through the pointers at the loop exit. Returning the
difference inside the loop lets the comparison and subtraction use the same
unsigned values. On equal nonzero bytes both pointers advance. A mismatch or
a zero left byte determines the result without reading the next byte.

Against ebbd4b6d on the benchmark machine, the framebuffer test returned
the same FAILED verdict. Wall time fell from 43.61 to 31.99 s, solving from
42.67 to 31.19 s, and reported peak memory from 1042 to 755 MB. The local
screen showed 141.93 to 94.79 s. Tracked 32_floppy took 27.88 to 27.62 s
and 33_s3_srvr_blast_04 took 50.11 to 50.79 s on the benchmark machine.

All 17 archived ReachSafety tasks gave their expected verdict in the
200-second paired benchmark. Each CPU time changed by at most 0.20 s.
The eighteenth case, uthash with unlimited k steps, was SUCCESSFUL on both
builds. Swapping cores gave wall times of 49.10 and 48.92 s on main and
49.16 and 49.32 s with the model change.
