// Linked declarations retain identity despite same-named internal objects/functions.
// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/../properties/unreach-call.prp --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/../properties/unreach-call.prp --witness - --no-scalar-reachability
// FILES: worker.c other.c
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: value: "\(s == 7ULL\)"
// EXPECT-NOT: function: "count\.
unsigned s;
extern void drive(void);
extern void other(void);
int main(void) { drive(); other(); }
