; RUN: --unwind 2 --termination --prune-const-writes
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; A Boolean-looking load annotation cannot justify a stored byte of two.
define i32 @main() {
entry:
  %slot = alloca i8
  store i8 2, ptr %slot
  br label %head
head:
  %x = phi i32 [0, %entry], [%next, %body]
  %byte = load i8, ptr %slot, !range !0, !noundef !1
  %b = trunc i8 %byte to i1
  %target = zext i1 %b to i32
  %run = icmp ne i32 %x, %target
  br i1 %run, label %body, label %exit
body:
  %next = add i32 %x, 2
  br label %head
exit:
  ret i32 0
}
!0 = !{i8 0, i8 2}
!1 = !{}
