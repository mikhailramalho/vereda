# Statistics from Vereda's BenchExec logs

`contrib/benchexec/stats.py RESULTS` reads the logs BenchExec keeps of
Vereda's runs, in parallel, and prints a Markdown report per category:
where the runs without a verdict stopped, the bound each run reached, how
the walk and the solve time of a step grew with the bound, the functions
without a body, and where the CPU time went. It reuses `ci.py`'s verdict
kinds and leaves the verdict counts and unknown reasons to `ci.py summary`.

The growth of a step is the power p in time ~ k^p, from a least-squares fit
of the log of the cumulative time on the log of the bound, over the steps
past 0.1 s of cumulative time (smaller ones are the log's rounding to
milliseconds), with at least four of them over a doubling of the bound.

## What the logs cannot tell

The driver flushes its output after each walk only, and the time limit's
SIGKILL loses the rest. A run that timed out therefore ends on the last
walk's line whether the limit stopped it solving that bound or walking the
next, and a run that ends without a solve line may still have finished the
first solve. Bounds too small name their loop by number only (`unwinding
assertion loop 0`), without the function, so the script does not count
which loops kept raising the bound.

## The full run of 2 December (46948623690, Vereda at 8c062ba8)

The report takes 11 s with 20 processes for the 37,870 runs (36,643 logs with
Vereda's output, 20.5 million steps).

- 16,701 runs stopped without a verdict. 334 never finished a walk (257 of
  them in ReachSafety-DeviceDriversLinux64, 26 in Cir2c); 1,573 show no
  solve.
- Every uthash run in all five categories (900 runs) stopped after bound
  3's walk, with the solves before it taking no time and the unfinished
  step the whole 60 s: one step, solving bound 3 or walking bound 5, never
  ends.
- ReachSafety-Hardness spends 84% of its 6,207 CPU minutes solving; its
  6,194 timeouts reached bound 45 at the median, and most grow linearly in
  the solve. ReachSafety-Hardware has 263 runs whose solve time grows faster
  than the cube of the bound.
- Juliet's socket functions (`socket`, `recv`, `htons`, ...) have no body
  in 1,368 NoOverflows-Juliet tasks: the 684 `_bad` ones are correct FALSE,
  and the 684 `_good` ones are all of that category's timeouts. Without a
  body, `recv` returns any value, so `inputBuffer[recvResult] = '\0'` may
  miss the buffer and `atoi`'s loop has no end. With a `recv` that returns
  -1 to n and writes that many bytes, appended to
  `CWE190_Integer_Overflow__int_connect_socket_add_04_good.i`, main
  (b20eaa5d) answers TRUE at bound 15, where it still times out without.
- Every function without a body in a wrong verdict of this run (`ntohs`,
  `ntohl`, `htonl`, `wmemchr`, `pthread_once`, the barrier functions,
  `fflush`, `getenv`) has had a model since (#761, #762, #777). The
  fortified copies coreutils calls (`__memset_chk`, `__memcpy_chk`,
  `__memmove_chk`, `__strcpy_chk`, `__mempcpy_chk`) still have none.
- Runs stepping through millions of bounds with small steps reach k in the
  tens of millions (ReachSafety-Loops' timeouts up to 26 million).

Follow-up issues: #815 (flush after each progress line), #816 (name the
loop's function in "Bound k too small").
