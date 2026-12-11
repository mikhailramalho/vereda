// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// A loaded successor remains unsupported: a cycle must not be proved terminating.
struct node { struct node *next; };
int main(void) {
  struct node a[20] = {
    {&a[1]},
    {&a[2]},
    {&a[3]},
    {&a[4]},
    {&a[5]},
    {&a[6]},
    {&a[7]},
    {&a[8]},
    {&a[9]},
    {&a[10]},
    {&a[11]},
    {&a[12]},
    {&a[13]},
    {&a[14]},
    {&a[15]},
    {&a[16]},
    {&a[17]},
    {&a[18]},
    {&a[19]},
    {&a[7]}
  };
  struct node *p = a;
  while (p) {
    volatile int tmp[1];
    tmp[0] = 0;
    p = p->next;
  }
  return 0;
}
