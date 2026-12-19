; RUN: --ub-pointer-check=false
; EXPECT: ^VERIFICATION FAILED$
; A relation annotation left by earlier IR preparation is not a pruning check
; when pointer checking is disabled. Its reverse order must remain reachable.
; First exercise each address in declaration order; all assumptions allow offset 1.
target datalayout = "e-p:64:64"
target triple = "x86_64-unknown-linux-gnu"

@a = global i32 0
@b = global i32 0
@c = global i32 0

declare void @__VERIFIER_assert(i32)
declare void @__VERIFIER_assume(i32)
declare i64 @__VERIFIER_nondet_ulong()

define i32 @main() {
entry:
  %offset = call i64 @__VERIFIER_nondet_ulong()
  %ap = getelementptr i8, ptr @a, i64 %offset
  %ao = icmp ult ptr @a, %ap, !vereda.checked-pointer-relation !0
  %ai = zext i1 %ao to i32
  call void @__VERIFIER_assume(i32 %ai)
  %bp = getelementptr i8, ptr @b, i64 %offset
  %bo = icmp ult ptr @b, %bp, !vereda.checked-pointer-relation !0
  %bi = zext i1 %bo to i32
  call void @__VERIFIER_assume(i32 %bi)
  %cp = getelementptr i8, ptr @c, i64 %offset
  %co = icmp ult ptr @c, %cp, !vereda.checked-pointer-relation !0
  %ci = zext i1 %co to i32
  call void @__VERIFIER_assume(i32 %ci)
  %cb = icmp ult ptr @c, @b, !vereda.checked-pointer-relation !0
  %ba = icmp ult ptr @b, @a, !vereda.checked-pointer-relation !0
  %reverse = and i1 %cb, %ba
  %safe = xor i1 %reverse, true
  %condition = zext i1 %safe to i32
  call void @__VERIFIER_assert(i32 %condition)
  ret i32 0
}

!0 = !{}
