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
// would leave the array. Each trip reads less than a record, so the proof uses
// the array's size. The way the address moves, the loop around the scan and a
// step only known not to be zero do not matter.
typedef __SIZE_TYPE__ size_t;
extern int __VERIFIER_nondet_int(void);
struct entry { int key, value; };

int main(void) {
  struct entry a[8];
  for (int i = 0; i < 8; i++)
    a[i].key = a[i].value = __VERIFIER_nondet_int();
  a[CASE == 3 ? 0 : 7].key = 42;
  size_t sum = 0;
  for (int n = 0; n < 3; n++) {
#if CASE == 1
    const struct entry *p = a;
    while (p->key != 42)
      p++;
    sum += p - a;
#elif CASE == 2
    size_t i = 0;
    while (a[i].key != 42)
      i++;
    sum += i;
#elif CASE == 3
    const struct entry *p = a + 7;
    while (p->key != 42)
      p--;
    sum += p - a;
#else
    size_t step = __VERIFIER_nondet_int() ? 7 : 1, i = 0;
    while (a[i].key != 42)
      i += step;
    sum += i;
#endif
  }
  return sum > 21;
}
