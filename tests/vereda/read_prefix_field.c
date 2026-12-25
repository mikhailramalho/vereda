// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The elements are one field of an array of structs.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
struct pair { int key; int value; } a[100000];
int main(void) {
  for (int i = 0; i < 100000; ++i)
    a[i].value = __VERIFIER_nondet_int();
  int m = a[0].value;
  for (int i = 0; i < 100000; ++i)
    if (a[i].value > m)
      m = a[i].value;
  for (int i = 0; i < 100000; ++i)
    if (a[i].value > m)
      reach_error();
}
