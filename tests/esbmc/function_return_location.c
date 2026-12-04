int Foo(int F_a, int F_b)
{
  int F_res = F_a + F_b;
  return F_res;
}

int main()
{
  int M_x, M_y, M_z;
  M_z = Foo(M_x, M_y);
  __VERIFIER_assert(M_z == M_x + M_y + 1); // result
}
// Imported from ESBMC regression/esbmc/function_return_location
// EXPECT: ^\s*FAILED\s+\[main\.assertion\.\d+\]\s+line +11\s
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: (?s)\A(?!.*line +4 column 3 function Foo.*\n.*\n.*M_z =)
// RUN: --ub-div-by-zero-check=false
