# Scalar ranks from weighted exit expressions

This addresses the scalar-coefficient part of #1057. The old rank family has
individual header phis and their sums or differences, with coefficients +/-1.
A loop whose branches change `(x,y)` by `(-1,+2)` or `(+1,-4)` needs `3*x+y`.

The new candidates come from existing direct exit comparisons containing
`k*phi +/- other_phi`, with a positive constant k. Duplicates are removed.
Ordinary candidates retain their widths and query order. New candidates extend
the operands before arithmetic to W+B+2 bits, where W is the largest operand
width and B the coefficient's active bits. The mathematical value fits that
signed domain. Original program updates keep their modular semantics, and the
same exact transition query checks strict descent or ascent.

Six source configurations (signed/unsigned coefficient 3 and unsigned 17 at
both data models) change UNKNOWN to TRUE. Six zero-decrease, cycle and byte-wrap
controls remain UNKNOWN. Direct proof tests cover 8-, 32- and 64-bit values,
subtraction orientations, duplicate queries and unsupported expression shapes.
Native sanitizer checks cover three finite sweeps of 30,976 traces and two
constructive cycle closures.

The focused tests pass all 13 configurations. The full own suite passes 3,723
tests with five existing skips; 30 active scalar-loop imports pass under their
original assertion flags. These imports do not test the termination property.

Two diagnostic coefficient-65535 cases (32 and 64 bits) reached a ten-second
cap without a result. They are excluded from the regression unit; no runtime
coefficient cutoff was added. Query cost remains tracked by #1247.

Issue #1057 remains open for other rank forms. In particular, the existing
opcode audit still refuses the Shl form Clang produces for coefficient 2.
