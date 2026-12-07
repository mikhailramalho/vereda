// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The loop cycles a field of a struct global, which the proof does not admit.
struct pair { unsigned a, b; } s = {1, 0};
int main(void) {
  while (s.a)
    s.a ^= 2;
  return (int)s.b;
}
