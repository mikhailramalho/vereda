// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A local read after its block ended, through a pointer kept in a field of another local.
struct box {
  int tag;
  int *p;
};
static int get(struct box *b) { return *b->p; }
int main(void) {
  struct box b = {0, 0};
  {
    int l = 1;
    b.p = &l;
  }
  return get(&b) - 1;
}
