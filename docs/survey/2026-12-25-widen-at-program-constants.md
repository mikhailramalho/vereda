# Widen driver ranges at the program's constants

The range proof for private scalars (#2590) joined ranges exactly 8 times,
went to the extrema until the 16th join and then gave up on the value. Both
numbers were picked by hand, so a counter to 100 was lost and one to 5 was not.

A range that grows now stops at the next constant the value may be given or is
compared with, or that constant plus or minus one. A scalar is given its
initial and stored constants, an argument those of the calls, a result those
returned. Comparisons are found through arithmetic, casts, phis and selects
inside the function. The constants are finite, so every chain of joins ends
without a count.

Proof step alone on 2,302 driver tasks, 90 s limit, 36 at a time:

| | TRUE proved of 2,110 | FALSE proved of 192 | CPU s |
| --- | ---: | ---: | ---: |
| 8 and 16 joins | 1,968 | 0 | 725 |
| Every constant of the program | 1,960 | 0 | 3,319 |
| Constants the value meets | 1,968 | 0 | 720 |

The last row gains one proof and loses one (the 43_1a bit vector task of b44).
Using every constant made a counter climb through thousands of steps.
Following values through calls and stores as well proved the same tasks and
made some of them slower, so it is left out.
