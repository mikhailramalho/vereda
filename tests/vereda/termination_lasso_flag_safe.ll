; RUN: -m32 --unwind 6 --termination --prune-const-writes
; RUN: -m64 --unwind 6 --termination --prune-const-writes
; EXPECT: repeated loop-header state
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: ^FAILED CHECK: non-termination$
; The second header differs only in this flag. The next call exits.
; A gate of one would permit an unreachable cycle, so a ranking
; proof over an arbitrary header cannot discharge this control. Keep the
; gate written in the callee too, so a memory invariant in main cannot
; bypass the repeated-state query this regression exercises.
@gate = global i32 0, align 4
@slot = global ptr @gate, align 8
@flag = global i1 true, align 1
define i1 @flip() {
  %g = load i32, ptr @gate, align 4
  %g2 = mul i32 %g, %g
  store i32 %g2, ptr @gate, align 4
  %old = load i1, ptr @flag, align 1
  %next = xor i1 %old, true
  store i1 %next, ptr @flag, align 1
  ret i1 %old
}
define i32 @main() {
entry:
  br label %loop
loop:
  %old = call i1 @flip()
  %p = load ptr, ptr @slot, align 8
  %n = load i32, ptr %p, align 4
  %sq = mul i32 %n, %n
  store i32 %sq, ptr %p, align 4
  %one = icmp eq i32 %n, 1
  %go = or i1 %one, %old
  br i1 %go, label %loop, label %exit
exit:
  ret i32 0
}
