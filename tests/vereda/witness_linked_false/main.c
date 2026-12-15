// Linked declarations retain identity despite same-named internal objects/functions.
// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/../properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/../properties/unreach-call.prp --witness -
// FILES: worker.c other.c
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: loop_invariant
unsigned s;
extern void drive(void);
extern void other(void);
int main(void) { drive(); other(); }
