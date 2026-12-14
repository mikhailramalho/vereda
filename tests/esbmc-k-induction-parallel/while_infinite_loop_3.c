
int x=0;

void eval(void) 
{
  while (1) {
      x=1;
      break;
  }
  return;
}


int main() {

  while(1)
  {
    eval();
    assert(x==0);    
  }

  assert(x!=0);

  return 0;
}

// Imported from ESBMC regression/k-induction-parallel/while_infinite_loop_3
// RUN: --k-induction-parallel
// EXPECT: ^VERIFICATION FAILED$
