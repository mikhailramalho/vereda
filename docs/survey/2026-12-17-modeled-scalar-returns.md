# Scalar returns in callback frames (#1754)

A loop can store a library result in a callback argument without giving
the callback a new route to unrelated objects. The induction header
already checks all stores before using a finite closure. For a call
result that check used to stop at almost every declaration.

The check now asks which operands can supply an object tag. A fresh
value, a choice of constants such as the C locale flag, and a formatted
input assignment count have no such source. Input conversions still
write their destinations. Output lengths can forward a width or
precision, so the check follows every variadic operand. Both format
rules require the loader's constant-format library contract.

For numeric intrinsics, use LLVM's intrinsic memory contract and follow
all data arguments through the same worklist as defined returns and
formal parameters. An address cast to an integer can survive a maximum.
A pointer operand, a load, an object extent or an unclassified model
keeps the conservative header. None of these decisions reduces the
writes of the call itself.

## Checks

Compare 891a4e39 with the change rebased on 7dff0608c. Run the new
unreach-call tests with k-induction at both pointer widths. Each row
gave the same results at both widths.

| Stored value or check | Bound limit | Baseline | Change |
| --- | ---: | --- | --- |
| Population count returned through a helper | 3 | UNKNOWN | Proved at 1 |
| scanf assignment count | 3 | UNKNOWN | Proved at 1 |
| printf count with variable width | 3 | UNKNOWN | Proved at 1 |
| Callback overwrite observed in iteration four | 6 | FAILED | FAILED |
| Maximum with an integer address operand | 3 | UNKNOWN | UNKNOWN |

The address case checks that the analysis declines the narrow frame.
The base walk did not demonstrate a write through the integer link.
The separate delayed failure checks a direct callback write.

For a driver comparison, run the 32_1 and 43_1a cs5535-clockevt inputs
from ldv-linux-3.4-simple at 64 bits with entry main, unreach-call,
k-induction and a bound limit of three. Both versions returned SUCCESSFUL
on both inputs. The second input used induction at one.

Follow-up issues: none
