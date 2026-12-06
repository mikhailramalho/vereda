; EXPECT: ^VERIFICATION UNKNOWN:
target datalayout = "e-p:64:64"
target triple = "x86_64-unknown-linux-gnu"
@byte = global i8 0
@input = global ptr null

define i32 @main() {
  %v = load volatile ptr, ptr @input
  call void asm sideeffect "movb ${1:b},%gs:$0", "=*m,q,*m,~{memory}"(ptr elementtype(i8) @byte, ptr %v, ptr elementtype(i8) @byte)
  ret i32 0
}
