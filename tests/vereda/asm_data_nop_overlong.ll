; EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may call or jump into the program at
; EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
target triple = "x86_64-unknown-linux-gnu"
define i32 @main() {
  call void asm sideeffect ".byte 0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x90", ""()
  ret i32 0
}
