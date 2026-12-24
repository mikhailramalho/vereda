; RUN: --property termination --unwind 1
; EXPECT: ^VERIFICATION UNKNOWN: unsupported: call to __vereda_unknown_target
; An input annotation is not a loader certificate.
; Matching byte size does not make an i63 store a complete 64-bit pointer copy.
target datalayout = "e-p:64:64-i64:64-n8:16:32:64-S128"
@source = private constant [1 x ptr] [ptr @stop]
@table = internal global [1 x ptr] [ptr @stop]
define internal void @stop() {
  ret void
}
define i32 @main() {
  %bits = load i63, ptr @source
  store i63 %bits, ptr @table
  %f = load ptr, ptr @table
  call void %f(), !vereda.closed.targets !0
  ret i32 0
}

!0 = !{ptr @stop}
