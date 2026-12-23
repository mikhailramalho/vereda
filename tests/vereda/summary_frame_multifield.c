// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Summarised 1 array loop
extern void __VERIFIER_assert(int);
struct entry { unsigned offset, size; } entries[8];
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    entries[i].offset = i;
    entries[i].size = i + 17;
  }
  __VERIFIER_assert(entries[7].offset == 7 && entries[7].size == 24);
  return 0;
}
