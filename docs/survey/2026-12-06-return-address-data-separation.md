# Return addresses never name a data object (#921)

`Walk::call` modelled `llvm.returnaddress` as an unconstrained integer, stable
within an activation, converted through `Memory::fromAddress` (#924). That
let it alias any exposed data object, so `p = __builtin_return_address(0);
assert(p != (void *)&global);` gave FAILED with `p == &global`, although the
native program passes (also under ASan and UBSan).

`Memory::fromCodeAddress` now constrains each return address away from the
base and every byte of each data object that exists, and `Memory::allocate`
does the same for objects allocated later, each under the object's existence
guard. Functions become objects of a new `Code` kind, which these
constraints skip; everywhere else they behave as static objects did. A
return address may still be null or equal a function's address, and two
activations' addresses are neither forced equal nor forced distinct. No code
layout is fixed, and pointer/integer round trips, dereference and free
checks are unchanged. A fixed shared address, a nonnull assumption and
skipping memory checks on such pointers were rejected: each narrows the
model beyond the code/data distinction.

`return_address_data_safe` (global, array interior, local and later heap
addresses, stability, volatile pointer and `uintptr_t` round trips) fails on
main and passes now at `-m32` and `-m64`; `return_address_data_false` adds
the opposite assertion and stays FAILED. The example takes 0.2 to 0.26 s
with either binary. The own suite passes (2,459), and so do the imported
pointer, builtin, inttoptr and ptrtoint tests (252 passed, 185 skipped).
