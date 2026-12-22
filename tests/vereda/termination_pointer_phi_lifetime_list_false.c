// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The reachable cycle prevents a strict link rank.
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
