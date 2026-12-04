# open_memstream's buffer moves at fflush and fclose (#409)

glibc grows an open_memstream buffer at an fflush that finds it full
(`_IO_mem_sync`) and reallocates it at every fclose (`_IO_mem_finish`), so a
pointer to the buffer kept from before may point to freed memory. The model
allocated the buffer once and never moved it, so such a use went unseen; and
with a buffer of any size, 0 included, a read of its first byte gave a false
"array bounds violated".

The model now keeps the stream, its `ptr` and `size` arguments and its
buffer in globals, since a bodyless call that gets the stream rewrites every
field of the FILE. At fflush it may move the buffer to a new allocation of
at least one byte, freeing the old one, and sets `*ptr` and `*size`; at
fclose it keeps the buffer, moves it, or fails (`*ptr` null, the old buffer
freed). Only the most recent stream is recorded; an earlier one's buffer
never moves.

The first version stored the new buffer through the global `memstream`,
which is null on the paths where the open failed. A store through that
pointer, whose object is not one constant, made every pointer in the stream
unknown to `Memory::pointers`, and the next bodyless call on the stream
(`fflush_unlocked`) overwrote `*ptr`'s variable: `p` could be null after an
fflush. The walker's exact reach (`pointers(st, false, true)`) fixed that but
cost 26_exStbKey 3.4 s to 78 s and 27_exStbFb 121 s to 329 s. The model
instead stores through the stream fflush got, and open_memstream clears the
record before it can fail, so the global is this stream or null. The walker
gap is #809.

Results: `lib_open_memstream_moves_fflush_fail.c` and `_fclose_fail.c` report
the use after free at line 19 (main: "array bounds violated" there);
`lib_open_memstream_moves_ok.c` (main: a false FAILED) and
`lib_open_memstream_two_ok.c` pass in default mode and under valid-memsafety.
Vereda's suite (1,522) passes. Against main ebbd4b6d, on the 85 tests that
call bodyless library functions and the 40 imported ESBMC tests that use
fflush, fclose or the memstream functions (101 in all), no time, memory or
verdict changed besides the new tests.

Follow-up issues: #809.
