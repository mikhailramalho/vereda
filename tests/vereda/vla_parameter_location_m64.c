// RUN: -m64 --unwind 1 --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: file .*vla_parameter_location_m64\.c line 9 column 20 function f
// EXPECT: VLA array dimension must be greater than zero
// EXPECT-NOT: <unknown>
// EXPECT-NOT: line 0
// EXPECT: no witness: the violation .* is not a call to reach_error
extern int __VERIFIER_nondet_int(void);
int f(int n, int a[n]) { return n; }
int main(void) { int x[1]; return f(__VERIFIER_nondet_int() & 0, x); }
