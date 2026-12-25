// RUN: --property-file %S/properties/unreach-call.prp --unwind 40
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The join result is read as an integer. Its address comes from what the worker
// returned and not from the base of each of the 64 thread functions.
#include <pthread.h>
#include "../concurrency_native.h"
#define check(c) do { if (!(c)) reach_error(); } while (0)
#define W(k) void *f##k(void *a) { return (void *)(long)k; }
W(0) W(1) W(2) W(3) W(4) W(5) W(6) W(7)
W(8) W(9) W(10) W(11) W(12) W(13) W(14) W(15)
W(16) W(17) W(18) W(19) W(20) W(21) W(22) W(23)
W(24) W(25) W(26) W(27) W(28) W(29) W(30) W(31)
W(32) W(33) W(34) W(35) W(36) W(37) W(38) W(39)
W(40) W(41) W(42) W(43) W(44) W(45) W(46) W(47)
W(48) W(49) W(50) W(51) W(52) W(53) W(54) W(55)
W(56) W(57) W(58) W(59) W(60) W(61) W(62) W(63)
void *(*table[64])(void *) = {
    f0, f1, f2, f3, f4, f5, f6, f7, f8, f9, f10, f11, f12, f13, f14, f15,
    f16, f17, f18, f19, f20, f21, f22, f23, f24, f25, f26, f27, f28, f29,
    f30, f31, f32, f33, f34, f35, f36, f37, f38, f39, f40, f41, f42, f43,
    f44, f45, f46, f47, f48, f49, f50, f51, f52, f53, f54, f55, f56, f57,
    f58, f59, f60, f61, f62, f63};
int main(void) {
  int i = __VERIFIER_nondet_int();
  if (i < 0 || i > 1) return 0;
  pthread_t t;
  void *r;
  if (pthread_create(&t, 0, table[i], 0)) return 0;
  pthread_join(t, &r);
  check((long)r == i);
  return 0;
}
