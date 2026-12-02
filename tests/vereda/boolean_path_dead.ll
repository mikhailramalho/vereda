; RUN: --unwind 4
; RUN: --max-k-step 4
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT-NOT: inline asm that may write memory
; A Boolean assumption makes a callee's compound branch infeasible, including
; when incremental BMC resumes the caller's loop with fresh Boolean symbols.
declare i1 @__VERIFIER_nondet_bool()
declare void @__VERIFIER_assume(i1)

define void @helper(i1 %p, i1 %q) noinline {
entry:
  %either = or i1 %p, %q
  br i1 %either, label %done, label %bad
bad:
  call void asm sideeffect "unknown_instruction", "~{memory}"()
  br label %done
done:
  ret void
}

define i32 @main() {
entry:
  br label %loop
loop:
  %i = phi i32 [ 0, %entry ], [ %next, %loop ]
  %p = call i1 @__VERIFIER_nondet_bool()
  %q = call i1 @__VERIFIER_nondet_bool()
  call void @__VERIFIER_assume(i1 %p)
  call void @helper(i1 %p, i1 %q)
  %next = add i32 %i, 1
  %more = icmp ult i32 %next, 3
  br i1 %more, label %loop, label %done
done:
  ret i32 0
}
