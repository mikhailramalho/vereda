// Evaluate exported C predicates against the candidate's bitvector semantics.
#undef NDEBUG
#include "analysis/source_invariant.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>
#include <iostream>

using namespace llvm;
using namespace vereda::analysis;

int main() {
  std::cout << "#include <assert.h>\nint main(void) {\n";
  for (unsigned width : {8u, 16u, 32u, 64u}) {
    for (bool uns : {false, true}) {
      LLVMContext context;
      std::string text = R"(
@i = internal global iWIDTH 0, !dbg !0
@j = internal global iWIDTH 0, !dbg !1
define void @f(i1 %more) !dbg !5 {
entry:
  br label %head
head:
  br i1 %more, label %body, label %exit, !dbg !8
body:
  br label %head
exit:
  ret void
}
!llvm.dbg.cu = !{!2}
!llvm.module.flags = !{!9}
!0 = !DIGlobalVariableExpression(var: !10, expr: !DIExpression())
!1 = !DIGlobalVariableExpression(var: !11, expr: !DIExpression())
!2 = distinct !DICompileUnit(language: DW_LANG_C11, file: !3, producer: "test", isOptimized: true, runtimeVersion: 0, emissionKind: FullDebug, globals: !12)
!3 = !DIFile(filename: "test.c", directory: "/")
!4 = !DIBasicType(name: "integer", size: WIDTH, encoding: ENCODING)
!5 = distinct !DISubprogram(name: "f", scope: !3, file: !3, line: 3, type: !6, scopeLine: 3, spFlags: DISPFlagDefinition, unit: !2)
!6 = !DISubroutineType(types: !7)
!7 = !{null}
!8 = !DILocation(line: 4, column: 3, scope: !5)
!9 = !{i32 2, !"Debug Info Version", i32 3}
!10 = distinct !DIGlobalVariable(name: "i", scope: !2, file: !3, line: 1, type: !4, isLocal: true, isDefinition: true)
!11 = distinct !DIGlobalVariable(name: "j", scope: !2, file: !3, line: 2, type: !4, isLocal: true, isDefinition: true)
!12 = !{!0, !1}
)";
      auto replace = [&](StringRef from, const std::string &to) {
        size_t pos;
        while ((pos = text.find(from.str())) != std::string::npos)
          text.replace(pos, from.size(), to);
      };
      replace("WIDTH", std::to_string(width));
      replace("ENCODING", uns ? "DW_ATE_unsigned" : "DW_ATE_signed");
      SMDiagnostic diagnostic;
      auto module = parseAssemblyString(text, diagnostic, context);
      assert(module);
      auto *head = &*std::next(module->getFunction("f")->begin());
      auto *i = module->getGlobalVariable("i", true);
      auto *j = module->getGlobalVariable("j", true);
      Candidate c{head, {{i, APInt(width, 1)}},
                  {ConstantRange(APInt(width, 0), APInt(width, 1))}, APInt(width, 3)};
      auto expression = sourceInvariant(c);
      assert(expression);
      // An ordinary singleton still uses the established short spelling.
      auto ordinary = c;
      ordinary.modulus.reset();
      assert(sourceInvariant(ordinary)->second ==
             (uns ? "(i == 0ULL)" : "(i == 0LL)"));
      auto invalid = c;
      invalid.modulus = APInt(width, 0);
      assert(!sourceInvariant(invalid));
      invalid.modulus = APInt(width == 8 ? 16 : 8, 3);
      assert(!sourceInvariant(invalid));
      const char *type = width == 8 ? "char" : width == 16 ? "short" :
                         width == 32 ? "int" : "long long";
      auto literal = [&](const APInt &v) {
        if (uns)
          return std::to_string(v.getZExtValue()) + "ULL";
        if (v.getSExtValue() == INT64_MIN)
          return std::string("(-9223372036854775807LL - 1LL)");
        return std::to_string(v.getSExtValue()) + "LL";
      };
      for (bool multi : {false, true}) {
        if (multi)
          c.terms = {{i, APInt(width, 2)}, {j, APInt::getAllOnes(width)}};
        for (bool wrapped : {false, true}) {
          c.allowed = {wrapped ? ConstantRange(APInt(width, -2, true), APInt(width, 2)) :
                                 ConstantRange(APInt(width, 0), APInt(width, 1))};
          for (uint64_t modulus : {1u, 3u, 7u}) {
            c.modulus = APInt(width, modulus);
            expression = sourceInvariant(c);
            assert(expression);
            for (uint64_t a : std::initializer_list<uint64_t>{0, 1, 2, 3, 6, 9,
                               uint64_t(1) << (width - 1), UINT64_MAX}) {
              for (uint64_t b : std::initializer_list<uint64_t>{0, 1, 6, UINT64_MAX}) {
                APInt av = APInt(64, a).zextOrTrunc(width);
                APInt bv = APInt(64, b).zextOrTrunc(width);
                APInt sum = multi ? av * 2 - bv : av;
                bool expected = c.allowed.front().contains(sum.urem(*c.modulus));
                std::cout << "{ " << (uns ? "unsigned " : "signed ") << type
                          << " i = " << literal(av) << ", j = " << literal(bv)
                          << "; assert((" << expression->second << ") == "
                          << expected << "); }\n";
              }
            }
          }
        }
      }
    }
  }
  std::cout << "return 0; }\n";
}
