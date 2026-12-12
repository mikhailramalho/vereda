; RUN: --multi-property
; EXPECT: ^VERIFICATION FAILED$
; EXPECT: ^Properties: 1 checked, 0 passed, 1 failed, 0 not checked$
; A declaration's nonnull holds for a call through a pointer too (#1536).
declare i32 @external(ptr nonnull)
define i32 @main() {
  %slot = alloca ptr
  store ptr @external, ptr %slot
  %fp = load ptr, ptr %slot
  %result = call i32 %fp(ptr null)
  ret i32 0
}
