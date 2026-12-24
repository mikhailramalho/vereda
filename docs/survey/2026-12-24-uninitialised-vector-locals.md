# Uninitialised vector locals

A local that nothing wrote holds an unknown value. The loader gave one to each
scalar local and each scalar field of a struct, and marked arrays so that they
stay in memory. A vector got neither. SROA made its load undefined, a branch on
an element was dropped, and a reachable error gave `VERIFICATION SUCCESSFUL`:

```c
typedef int v4 __attribute__((vector_size(16)));
int main(void) { v4 a, *p = &a; if ((*p)[0] == 5) reach_error(); }
```

A `bfloat` (`__bf16` in C) had the same fault, and so had `i1` and a vector of
`i1`, which clang does not use for a local but other IR may.

Each element of a vector now gets a value of its own, as a struct field does,
when the elements are scalars and lie in memory like those of an array. SROA
can still take such a local apart. Any other type without a value is marked as
an array is.

A vector, like a scalar, gets nothing when a write comes before every read. So
a program that writes its vectors first keeps its formula: one with 4 rounds of
integer vector arithmetic through helper functions and a struct of two vectors
gives the same SMT-LIB output before and after, at both widths. The two unused
vectors of the struct add 8 symbols that no formula mentions.

Follow-up issues: none
