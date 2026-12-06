; EXPECT: ^VERIFICATION UNKNOWN:
target datalayout = "e-p:64:64"
target triple = "x86_64-unknown-linux-gnu"
@byte = global i8 0
@input = global i32 4660

define i32 @main() {
  %v = load volatile i32, ptr @input
  call void asm sideeffect "movb ${1:b},%gs:${0:b}", "=*m,q,*m,~{memory}"(ptr elementtype(i8) @byte, i32 %v, ptr elementtype(i8) @byte)
  ret i32 0
}
