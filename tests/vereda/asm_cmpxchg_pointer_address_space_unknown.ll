; EXPECT: ^VERIFICATION UNKNOWN:
; Nondefault pointer address spaces are outside this native asm rule.
target datalayout = "e-p:64:64-p1:64:64"
@slot = global ptr addrspace(1) null

define i32 @main() {
  %old = call ptr addrspace(1) asm sideeffect "lock; cmpxchgq $2,$1", "={ax},=*m,r,0,*m,~{memory}"(ptr elementtype(i64) @slot, ptr addrspace(1) null, ptr addrspace(1) null, ptr elementtype(i64) @slot)
  ret i32 0
}
