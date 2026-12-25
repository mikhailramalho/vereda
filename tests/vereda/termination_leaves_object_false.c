// RUN: -m32 --property termination --max-k-step 1 -DCASE=1
// RUN: -m64 --property termination --max-k-step 1 -DCASE=1
// RUN: -m32 --property termination --max-k-step 1 -DCASE=2
// RUN: -m64 --property termination --max-k-step 1 -DCASE=2
// RUN: -m32 --property termination --max-k-step 1 -DCASE=3
// RUN: -m64 --property termination --max-k-step 1 -DCASE=3
// EXPECT: ^(FALSE_TERMINATION|UNKNOWN)$
// EXPECT-NOT: ^TRUE$
// Each scan can go on for ever inside the array: its step may be zero, its
// narrow index wraps before it leaves the array, or it moves only sometimes.
typedef __SIZE_TYPE__ size_t;
extern int __VERIFIER_nondet_int(void);
struct entry { int key, value; };

static size_t find(const struct entry *e, int key) {
#if CASE == 1
  size_t step = __VERIFIER_nondet_int() ? 1 : 0, i = 0;
  while (e[i].key != key)
    i += step;
#elif CASE == 2
  unsigned char i = 0;
  while (e[i].key != key)
    i++;
#else
  size_t i = 0;
  while (e[i].key != key)
    if (__VERIFIER_nondet_int())
      i++;
#endif
  return i;
}

int main(void) {
  struct entry a[257];
  for (int i = 0; i < 257; i++)
    a[i].key = a[i].value = 0;
  a[256].key = 42;
  return find(a, 42) + find(a, 42) > 512;
}
