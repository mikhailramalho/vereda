; EXPECT: ^VERIFICATION UNKNOWN:
; Clang rejects this source width for q on i386 before producing IR.
target datalayout = "e-p:32:32"
target triple = "i386-unknown-linux-gnu"
@byte = global i8 0
@input = global i64 4660

define i32 @main() {
  %v = load volatile i64, ptr @input
  call void asm sideeffect "movb ${1:b},%gs:$0", "=*m,q,*m,~{memory}"(ptr elementtype(i8) @byte, i64 %v, ptr elementtype(i8) @byte)
  ret i32 0
}
