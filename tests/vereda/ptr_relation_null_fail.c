// A null pointer points into no object, so ordering it against a pointer
// into one is a same-object violation.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.same-object-violation\.1\]  line 9  Relational comparison
// EXPECT: ^  SAME-OBJECT\(p, q\)$

int main(void) {
  int x, *p = 0, *q = &x;
  return p >= q;
}
