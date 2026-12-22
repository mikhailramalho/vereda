// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Even an acyclic list can be walked forever when a back edge resets p.
struct node { struct node *next; };
int main(void) {
  struct node a[4] = {{&a[1]}, {&a[2]}, {&a[3]}, {0}};
  struct node *p = a;
  while (p)
    p = p == &a[3] ? a : p->next;
  return 0;
}
