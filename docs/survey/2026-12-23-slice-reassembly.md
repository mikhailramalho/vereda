# Reassemble low slices after dropping aligned terms

The low byte of base + 256 simplifies to the low byte of base. Rejoining
that byte with the upper bytes of the sum used to leave a concatenation
whose subtraction of base no longer folded to 256. This turned the ctype
table access into a symbolic lookup at every iteration. Disabling the
aligned operand fold alone recovered the constant lookup. Disabling the
neighbouring concatenation or matching shift folds did not.

When adjacent extracts refer to different sources, try the low slice rule
on the high source. If it drops an aligned operand to yield the low source,
reassemble the original slice. Direct tests check this identity at five
widths.

Against 09aa64c87 with GCC Release and LLVM 23.1.6, three paired wall
time medians for isspace, isxdigit, isspace_bug, isxdigit_bug and isgraph
were 150 to 160 ms on both builds, with about 47 MiB peak RSS. All five
SMT dumps matched main from the bound marker onward. The unfixed isspace
run used about 189 MiB and produced a 142 KB dump instead of an assertion
of false.

Follow-up issues: none.
