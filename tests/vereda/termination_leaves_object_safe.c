// RUN: -m32 --property termination --max-k-step 1 -DCASE=1
// RUN: -m64 --property termination --max-k-step 1 -DCASE=1
// RUN: -m32 --property termination --max-k-step 1 -DCASE=2
// RUN: -m64 --property termination --max-k-step 1 -DCASE=2
// RUN: -m32 --property termination --max-k-step 1 -DCASE=3
// RUN: -m64 --property termination --max-k-step 1 -DCASE=3
// RUN: -m32 --property termination --max-k-step 1 -DCASE=4
// RUN: -m64 --property termination --max-k-step 1 -DCASE=4
// EXPECT: ^TRUE$
// EXPECT: Object-offset orbits and loop bounds prove termination
// Every trip reads the array at a new offset, so the scan ends at the key or
// would leave the array. The element size, the number of calls, the loop
// around the scan and a step only known not to be zero do not matter.
typedef __SIZE_TYPE__ size_t;
extern int __VERIFIER_nondet_int(void);
struct entry { int key, value; };

#if CASE == 1
static size_t find(const struct entry *e, int key) {
  const struct entry *p = e;
  while (p->key != key)
    p++;
  return p - e;
}
#elif CASE == 2
static size_t find(const struct entry *e, int key) {
  size_t i = 0;
  while (e[i].key != key)
    i++;
  return i;
}
#elif CASE == 3
static size_t find(const struct entry *e, int key) {
  const struct entry *p = e + 7;
  while (p->key != key)
    p--;
  return p - e;
}
#else
static size_t find(const struct entry *e, int key) {
  size_t step = __VERIFIER_nondet_int() ? 7 : 1, i = 0;
  while (e[i].key != key)
    i += step;
  return i;
}
#endif

int main(void) {
  struct entry a[8];
  for (int i = 0; i < 8; i++)
    a[i].key = a[i].value = __VERIFIER_nondet_int();
  a[CASE == 3 ? 0 : 7].key = 42;
  size_t sum = 0;
  for (int i = 0; i < 3; i++)
    sum += find(a, 42);
  return sum + find(a, 42) > 28;
}
