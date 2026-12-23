#include "witness/witness.h"

#include <llvm/ADT/APFloat.h>
#include <llvm/ADT/Hashing.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/ADT/StringSet.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/MemoryBuffer.h>
#include <llvm/Support/Path.h>
#include <llvm/Support/SHA256.h>
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <llvm/ADT/DenseMap.h>
#include <map>
#include <random>
#include <set>
#include <unordered_map>

using namespace llvm;

namespace vereda::witness {

WitnessModuleInfo extractModuleInfo(const Module &m) {
  WitnessModuleInfo info;
  info.pointerBitWidth = m.getDataLayout().getPointerSizeInBits();
  for (const DICompileUnit *cu : m.debug_compile_units()) {
    SmallString<128> path(cu->getFilename());
    sys::path::make_absolute(cu->getDirectory(), path);
    info.inputFiles.emplace_back(cu->getFilename().str(), std::string(path));
  }
  for (const Function &f : m) {
    if (!f.isDeclaration())
      continue;
    WitnessModuleInfo::NondetRet ret;
    Type *rt = f.getReturnType();
    if (rt->isPointerTy())
      ret.kind = WitnessModuleInfo::RetKind::Pointer;
    else if (rt->isHalfTy())
      ret.kind = WitnessModuleInfo::RetKind::Half;
    else if (rt->isFloatTy())
      ret.kind = WitnessModuleInfo::RetKind::Float;
    else if (rt->isDoubleTy())
      ret.kind = WitnessModuleInfo::RetKind::Double;
    else if (rt->isX86_FP80Ty())
      ret.kind = WitnessModuleInfo::RetKind::LongDouble;
    else if (rt->isFP128Ty())
      ret.kind = WitnessModuleInfo::RetKind::Float128;
    else if (rt->isIntegerTy())
      ret.kind = WitnessModuleInfo::RetKind::Integer;
    ret.hasSExt = f.hasRetAttribute(Attribute::SExt);
    ret.hasZExt = f.hasRetAttribute(Attribute::ZExt);
    info.nondetReturns.try_emplace(f.getName(), ret);
  }
  return info;
}

static void writeQuoted(raw_ostream &os, StringRef s) {
  os << '"';
  size_t start = 0;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '"' || s[i] == '\\' || s[i] == '\n') {
      os << s.slice(start, i) << '\\' << (s[i] == '\n' ? 'n' : s[i]);
      start = i + 1;
    }
  }
  os << s.drop_front(start) << '"';
}

// A version 4 UUID (RFC 4122).
static std::string uuid() {
  std::random_device rd;
  uint8_t b[16];
  for (uint8_t &x : b)
    x = rd();
  b[6] = (b[6] & 0x0f) | 0x40;
  b[8] = (b[8] & 0x3f) | 0x80;
  std::string hex = toHex(b, /*LowerCase=*/true);
  return hex.substr(0, 8) + "-" + hex.substr(8, 4) + "-" + hex.substr(12, 4) + "-" +
         hex.substr(16, 4) + "-" + hex.substr(20);
}

// An input file's text and where each of its lines starts: a long trace
// has a waypoint per iteration, and scanning the file for each one's line
// took seconds on a file of thousands of lines.
namespace {
struct Source {
  std::unique_ptr<MemoryBuffer> buf;
  std::vector<size_t> starts; // per line, the offset of its first character

  explicit Source(std::unique_ptr<MemoryBuffer> b) : buf(std::move(b)), starts{0} {
    StringRef text = buf->getBuffer();
    for (size_t i = 0; i < text.size(); ++i)
      if (text[i] == '\n')
        starts.push_back(i + 1);
  }
  StringRef text() const { return buf->getBuffer(); }
  // Line n, counted from 1, without its '\n'.
  StringRef line(unsigned n) const {
    return text().slice(starts[n - 1], n < starts.size() ? starts[n] - 1 : text().size());
  }
};
} // namespace

// The task's source files with their contents, by the name debug
// locations use; a file that cannot be read is left out.
static std::map<std::string, Source> inputFiles(const WitnessModuleInfo &info) {
  std::map<std::string, Source> files;
  for (const auto &[name, path] : info.inputFiles) {
    if (auto buf = MemoryBuffer::getFile(path))
      files.insert_or_assign(name, Source(std::move(*buf)));
  }
  return files;
}

// Whether text holds a call: a name followed by '(' that is not a keyword.
static bool hasCall(StringRef text) {
  static const StringSet<> keywords = {"if", "while", "for", "switch", "return", "sizeof"};
  for (size_t i = 0; i < text.size(); ++i) {
    if (!isAlpha(text[i]) && text[i] != '_')
      continue;
    size_t end = i;
    while (end < text.size() && (isAlnum(text[end]) || text[end] == '_'))
      ++end;
    if (text.drop_front(end).ltrim().starts_with("(") && !keywords.contains(text.slice(i, end)))
      return true;
    i = end;
  }
  return false;
}

// The column of a function_return waypoint for the call to callee at loc,
// or 0 to leave it out. The format puts it at the ')' that closes the call,
// but UAutomizer 0.3.2 has no call there: it matches the waypoint at the end
// of the statements around the call, which is that ')' for an assignment
// or a condition but the ';' of a declaration. Without a column both
// validators take the line, CPAchecker 4.3 at its first call, so the column
// is left out unless another call comes before this one on the line. It is
// left out too when the source there is not that call on one line, as for
// a call a macro expands to, whose location is the macro's name.
static unsigned returnColumn(const Source &file, const ir::SourceLoc &loc, StringRef callee) {
  if (loc.line > file.starts.size() || !loc.col)
    return 0;
  StringRef line = file.line(loc.line);
  if (!hasCall(line.take_front(loc.col - 1)))
    return 0;
  StringRef rest = line.drop_front(loc.col - 1);
  if (!rest.consume_front(callee))
    return 0;
  rest = rest.ltrim();
  int depth = 0;
  for (size_t i = line.size() - rest.size(); i < line.size(); ++i) {
    if (line[i] == '(')
      ++depth;
    else if (!depth) // the name was a prefix of another identifier
      return 0;
    else if (line[i] == ')' && --depth == 0)
      return i + 1;
  }
  return 0;
}

// Where format 2.0 puts the branching waypoint of a branch step: at the
// keyword of its statement. A loop's step is there already; an if's is at
// the start of its condition, after "if (". None when the text is not that,
// as for a statement a macro expands to.
static std::optional<std::pair<unsigned, unsigned>> keyword(const Source &file, unsigned line,
                                                            unsigned col) {
  StringRef text = file.text();
  if (line > file.starts.size() || !col)
    return std::nullopt;
  size_t pos = file.starts[line - 1] + col - 1;
  if (pos >= text.size())
    return std::nullopt;
  auto isIdent = [](char c) { return isAlnum(c) || c == '_'; };
  StringRef word = text.drop_front(pos).take_while(isIdent);
  if (word == "while" || word == "for" || word == "do")
    return std::pair<unsigned, unsigned>{line, col};
  StringRef before = text.take_front(pos).rtrim();
  if (!before.consume_back("("))
    return std::nullopt;
  before = before.rtrim();
  if (!before.ends_with("if") || (before.size() > 2 && isIdent(before[before.size() - 3])))
    return std::nullopt;
  size_t start = before.size() - 2;
  auto next = std::upper_bound(file.starts.begin(), file.starts.end(), start);
  return std::pair<unsigned, unsigned>{static_cast<unsigned>(next - file.starts.begin()),
                                       static_cast<unsigned>(start - next[-1] + 1)};
}

// The SV-COMP nondet functions whose sign C fixes; pthread_t, sector_t and
// the like depend on the program's typedefs.
static const StringSet<> signedTypes = {"char", "short", "int", "long", "longlong", "loff_t",
                                        "int128"};
static const StringSet<> unsignedTypes = {"uchar", "ushort", "uint", "unsigned", "ulong",
                                          "ulonglong", "u8", "u16", "u32", "u64",
                                          "size_t", "uint128"};

// \result == v, v read in the given sign, or empty when v needs more than
// 64 bits: C has no wider constant, and a constant expression that builds
// one, such as ((unsigned __int128)hi << 64 | lo), is not ACSL.
static std::string equals(const APInt &v, bool isSigned) {
  if (isSigned ? !v.isSignedIntN(64) : !v.isIntN(64))
    return "";
  if (!isSigned) {
    uint64_t u = v.getZExtValue();
    // A decimal constant above INT64_MAX needs the suffix to have a type.
    return "\\result == " + std::to_string(u) + (u > INT64_MAX ? "U" : "");
  }
  int64_t i = v.getSExtValue();
  // The lowest value has no decimal constant, its magnitude does not fit;
  // a missing waypoint would shift the later ones at its call site (#76).
  return "\\result == " + (i == INT64_MIN ? "-9223372036854775807 - 1" : std::to_string(i));
}

// A hexadecimal floating constant, which is exact where a decimal one is
// rounded.
static std::string hex(const APFloat &x) {
  char buf[64];
  x.convertToHexString(buf, 0, /*UpperCase=*/false, APFloat::rmNearestTiesToEven);
  return buf;
}

// The constraint a function_return waypoint puts on the model's value of a
// call step, of the form \result <op> <constant> that format 2.0 allows, or
// empty when none holds of that value alone.
static std::string constraint(solver::Model &model, const walker::Trace &trace,
                              const walker::Step &step, const WitnessModuleInfo &info) {
  const APInt *value = model.value(step.value);
  if (!value)
    return "";
  if (step.value.isBool()) // a _Bool
    return std::string("\\result == ") + (value->isOne() ? "1" : "0");
  const APInt &v = *value;
  const std::string &stepText = trace.text(step);
  auto it = info.nondetReturns.find(stepText);
  if (it == info.nondetReturns.end())
    return "";
  const WitnessModuleInfo::NondetRet &ret = it->second;
  // A pointer is an object and an offset, and no constant names an object;
  // \result != 0 still keeps the waypoint at its call (#76).
  if (ret.kind == WitnessModuleInfo::RetKind::Pointer)
    return v.isZero() ? "\\result == 0" : "\\result != 0";
  using Kind = WitnessModuleInfo::RetKind;
  if (ret.kind == Kind::Half || ret.kind == Kind::Float || ret.kind == Kind::Double ||
      ret.kind == Kind::LongDouble || ret.kind == Kind::Float128) {
    // No constant compares equal to a NaN, and an infinity is beyond the
    // largest finite value. The sign of a zero does not show: -0.0 == 0.0.
    const fltSemantics &sem = ret.kind == Kind::Half         ? APFloat::IEEEhalf()
                              : ret.kind == Kind::Float      ? APFloat::IEEEsingle()
                              : ret.kind == Kind::Double     ? APFloat::IEEEdouble()
                              : ret.kind == Kind::LongDouble ? APFloat::x87DoubleExtended()
                                                             : APFloat::IEEEquad();
    APInt bits = v;
    if (ret.kind == WitnessModuleInfo::RetKind::LongDouble && bits.getBitWidth() == 79) {
      // Native FP terms for x86_fp80 omit the explicit integer bit; restore it
      // (0 for zero/subnormal, 1 otherwise) for APFloat::x87DoubleExtended.
      APInt signExp = bits.extractBits(16, 63);
      APInt exp = bits.extractBits(15, 63);
      APInt intBit(1, !exp.isZero());
      bits = signExp.concat(intBit).concat(bits.extractBits(63, 0));
    }
    APFloat x(sem, bits);
    if (x.isNaN())
      return "";
    const char *suffix = ret.kind == Kind::LongDouble ? "L" : ret.kind == Kind::Float128 ? "Q" : "";
    if (x.isInfinity())
      return std::string("\\result ") + (x.isNegative() ? "< " : "> ") +
             hex(APFloat::getLargest(x.getSemantics(), x.isNegative())) + suffix;
    return "\\result == " + hex(x) + suffix;
  }
  // The ABI returns an __int128 as { i64, i64 }, whose packed bits, the
  // first field lowest, are the integer's.
  StringRef type = stepText;
  type.consume_front("__VERIFIER_nondet_");
  if (ret.kind != WitnessModuleInfo::RetKind::Integer && !signedTypes.contains(type) &&
      !unsignedTypes.contains(type))
    return "";
  // C promotes a type narrower than int before the comparison, so 200 and
  // -56 differ for a char. The name gives the sign, or else the extension
  // the ABI asks of a narrow result. A value whose top bit is clear reads
  // the same in either sign; one whose top bit is set, of a type whose
  // sign neither tells (pthread_t), gets no constraint.
  if (signedTypes.contains(type) || ret.hasSExt)
    return equals(v, true);
  if (unsignedTypes.contains(type) || ret.hasZExt || v.isNonNegative())
    return equals(v, false);
  return "";
}

// An entry's type and metadata for the selected property.
static void header(raw_ostream &w, StringRef entryType, const std::map<std::string, Source> &files,
                   const WitnessModuleInfo &info, StringRef entry,
                   Specification specification = Specification::UnreachCall) {
  bool race = specification == Specification::NoDataRace && entryType == "violation_sequence";
  bool cleanup = specification == Specification::ValidMemCleanup && entryType == "violation_sequence";
  char now[32];
  std::time_t t = std::time(nullptr);
  std::strftime(now, sizeof now, "%Y-%m-%dT%H:%M:%SZ", std::gmtime(&t));
  w << "- entry_type: ";
  writeQuoted(w, entryType);
  w << "\n"
    << "  metadata:\n"
    << "    format_version: \"" << (race ? "2.4" : cleanup ? "2.3" : "2.0")
    << "\"\n"
    << "    uuid: ";
  writeQuoted(w, uuid());
  w << "\n"
    << "    creation_time: ";
  writeQuoted(w, now);
  w << "\n"
    << "    producer:\n"
    << "      name: \"Vereda\"\n"
    << "      version: ";
  writeQuoted(w, VEREDA_VERSION);
  w << "\n"
    << "    task:\n"
    << "      input_files:\n";
  for (auto &[name, source] : files) {
    w << "      - ";
    writeQuoted(w, name);
    w << "\n";
  }
  w << "      input_file_hashes:\n";
  for (auto &[name, source] : files) {
    w << "        ";
    writeQuoted(w, name);
    w << ": ";
    writeQuoted(w, toHex(SHA256::hash(arrayRefFromStringRef(source.text())), /*LowerCase=*/true));
    w << "\n";
  }
  // The property file's text: valid-memsafety has a CHECK line per formula.
  SmallVector<StringRef, 3> formulas;
  switch (specification) {
  case Specification::UnreachCall: formulas = {"G ! call(reach_error())"}; break;
  case Specification::NoDataRace: formulas = {"G ! data-race"}; break;
  case Specification::NoOverflow: formulas = {"G ! overflow"}; break;
  case Specification::Termination: formulas = {"F end"}; break;
  case Specification::ValidMemSafety:
    formulas = {"G valid-free", "G valid-deref", "G valid-memtrack"};
    break;
  case Specification::ValidMemCleanup: formulas = {"G valid-memcleanup"}; break;
  }
  std::string text;
  for (StringRef formula : formulas) {
    if (!text.empty())
      text += '\n';
    text += ("CHECK( init(" + entry + "()), LTL(" + formula + ") )").str();
  }
  w << "      specification: ";
  writeQuoted(w, text);
  w << "\n"
    << "      data_model: "
    << (info.pointerBitWidth == 32 ? "\"ILP32\"" : "\"LP64\"") << "\n"
    << "      language: \"C\"\n";
}

static void waypoint(raw_ostream &os, StringRef type, StringRef file, unsigned line, unsigned col,
                     StringRef function, StringRef constraint, bool raceTarget = false) {
  if (!raceTarget)
    os << "  - segment:\n";
  os << "    - waypoint:\n"
     << "        type: ";
  writeQuoted(os, type);
  os << "\n"
     << "        action: \"follow\"\n";
  if (raceTarget)
    os << "        thread_id: any\n";
  if (!constraint.empty()) {
    os << "        constraint:\n"
       << "          value: ";
    writeQuoted(os, constraint);
    os << "\n";
    if (type != "branching") // whose constraint is a value, not an expression
      os << "          format: \"acsl_expression\"\n";
  }
  os << "        location:\n"
     << "          file_name: ";
  writeQuoted(os, file);
  os << "\n"
     << "          line: " << line << "\n";
  if (col)
    os << "          column: " << col << "\n";
  os << "          function: ";
  writeQuoted(os, function);
  os << "\n";
}

// Select the innermost full expression or statement containing an access.
// With IR alone, leave the optional column out. Debug columns can point
// to the assignment operator, which is not a valid target position.
static ir::SourceLoc raceSite(const ir::SourceLoc &access) {
  ir::SourceLoc site = access;
  site.col = 0;
  const char *path = std::getenv("VEREDA_RACE_SITES");
  if (!path || !access.col)
    return site;
  std::ifstream input(path);
  std::pair<unsigned, unsigned> start, end, best, pos{access.line, access.col};
  std::string file;
  while (input >> start.first >> start.second >> end.first >> end.second &&
         std::getline(input >> std::ws, file))
    if (file == access.file && start <= pos && pos <= end && best < start)
      best = start;
  if (best.first) {
    site.line = best.first;
    site.col = best.second;
  }
  return site;
}

Error violationWitness(solver::Model &model, const walker::Trace &trace,
                       const checks::Checks &checks, unsigned violated,
                       const WitnessModuleInfo &info, StringRef entry,
                       function_ref<void(function_ref<void(raw_ostream &)>)> emit,
                       Specification specification) {
  bool cleanup = specification == Specification::ValidMemCleanup;
  if (cleanup && checks[violated].property != checks::Property::MemoryLeak)
    return createStringError("the violation is not a cleanup failure");
  auto files = inputFiles(info);
  if (checks[violated].property == checks::Property::DataRace) {
    auto peer = trace.racePeers.find(violated);
    if (peer == trace.racePeers.end())
      return createStringError("missing second data race location");
    ir::SourceLoc sites[] = {raceSite(checks[violated].loc), raceSite(peer->second)};
    for (const auto &site : sites)
      if (!site.line || !files.count(site.file))
        return createStringError("data race outside the input sources at " + site.display());
    // Two separate segments would order the accesses. Version 2.4 permits
    // any thread at a target, avoiding a dependence on dynamic spawn order.
    emit([&](raw_ostream &w) {
      header(w, "violation_sequence", files, info, entry, Specification::NoDataRace);
      w << "  content:\n  - segment:\n";
      for (const auto &site : sites)
        waypoint(w, "target", site.file, site.line, site.col, site.function, "",
                 /*raceTarget=*/true);
    });
    return Error::success();
  }
  // Memoize source-text lookups per site: a long loop repeats the same
  // branch and nondet call sites thousands of times.
  struct KeywordKey {
    const Source *src;
    unsigned line;
    unsigned col;
    bool operator==(const KeywordKey &) const = default;
  };
  struct KeywordHash {
    size_t operator()(const KeywordKey &k) const {
      return hash_combine(k.src, k.line, k.col);
    }
  };
  std::unordered_map<KeywordKey, std::optional<std::pair<unsigned, unsigned>>, KeywordHash>
      keywordCache;

  struct RetColKey {
    const Source *src;
    unsigned line;
    unsigned col;
    uint32_t textId;
    bool operator==(const RetColKey &) const = default;
  };
  struct RetColHash {
    size_t operator()(const RetColKey &k) const {
      return hash_combine(k.src, k.line, k.col, k.textId);
    }
  };
  std::unordered_map<RetColKey, unsigned, RetColHash> retColCache;

  // A waypoint must point into an input file: a call in a header or in a
  // library model gets none, and so does a value with no C constant.
  std::string content;
  raw_string_ostream os(content);
  std::optional<walker::Step> target;
  std::optional<ir::SourceLoc> unreplayedScalar;
  size_t lastBranching = std::string::npos; // where the last waypoint starts, if branching
  // The input file of each interned location, or null.
  DenseMap<uint32_t, const Source *> sourceByLoc;
  StringSet<> omitted;
  // A later branch at a skipped site must not constrain an earlier visit.
  // Calls are handled by replaying their full required prefix instead.
  StringSet<> skippedSites;
  auto site = [&](const walker::Step &step) {
    const auto &loc = trace.loc(step);
    unsigned line = loc.line;
    // A multi-line condition is serialized at its keyword, rather than at
    // the IR expression's line. Compare the sites the validator will see.
    if (step.kind == walker::Step::Branch) {
      auto file = files.find(loc.file);
      if (file != files.end()) {
        auto [it, fresh] = keywordCache.try_emplace(KeywordKey{&file->second, loc.line, loc.col});
        if (fresh)
          it->second = keyword(file->second, loc.line, loc.col);
        if (it->second)
          line = it->second->first;
      }
    }
    return std::to_string(line) + ":" + loc.file;
  };
  auto omit = [&](const walker::Step &step, StringRef reason) {
    std::string key =
        std::to_string(step.loc) + ":" + std::to_string(step.text) + ":" + reason.str();
    if (!omitted.insert(key).second)
      return;
    const auto &loc = trace.loc(step);
    errs() << "vereda: omitting witness waypoint at " << loc.file << ":" << loc.line
           << ":" << loc.col << " (" << trace.text(step) << "): " << reason << "\n";
  };
  auto visit = [&](const walker::Step &step) {
    if (step.kind == walker::Step::ScalarSummary) {
      const APInt *entered = model.value(step.guard);
      if (!entered || !entered->isZero()) {
        unreplayedScalar = trace.loc(step);
        return true;
      }
      return false;
    }
    bool isCheck = step.kind == walker::Step::Check;
    if ((isCheck && step.check != violated) || step.kind == walker::Step::Assignment ||
        step.kind == walker::Step::Blocked || step.kind == walker::Step::Assumption)
      return false;
    const APInt *reached = model.value(step.guard);
    if (!reached) {
      omit(step, "cannot recover path guard");
      return false;
    }
    if (!reached->isOne())
      return false;
    if (isCheck) {
      target = step;
      return true;
    }
    const ir::SourceLoc &stepLoc = trace.loc(step);
    auto [src, fresh] = sourceByLoc.try_emplace(step.loc);
    if (fresh) {
      auto file = files.find(stepLoc.file);
      src->second = file == files.end() ? nullptr : &file->second;
    }
    if (!src->second || !stepLoc.line)
      return false;
    const Source &source = *src->second;
    if (step.kind == walker::Step::Branch) {
      if (skippedSites.contains(site(step)))
        return false;
      auto [it, fresh] =
          keywordCache.try_emplace(KeywordKey{&source, stepLoc.line, stepLoc.col});
      if (fresh)
        it->second = keyword(source, stepLoc.line, stepLoc.col);
      if (it->second) {
        skippedSites.clear();
        lastBranching = content.size();
        waypoint(os, "branching", stepLoc.file, it->second->first, it->second->second,
                 stepLoc.function, trace.text(step));
      }
      return false;
    }
    std::string value = constraint(model, trace, step, info);
    if (value.empty())
      omit(step, "cannot represent call result");
    if (!value.empty()) {
      skippedSites.clear();
      lastBranching = std::string::npos;
      auto [it, fresh] =
          retColCache.try_emplace(RetColKey{&source, stepLoc.line, stepLoc.col, step.text});
      if (fresh)
        it->second = returnColumn(source, stepLoc, trace.text(step));
      waypoint(os, "function_return", stepLoc.file, stepLoc.line, it->second, stepLoc.function,
               value);
    }
    return false;
  };
  // Freeze observations before substitutions introduce extra array reads.
  std::map<size_t, std::vector<encode::Term>> reads;
  for (const auto &summary : trace.summaryRanges())
    for (size_t i = summary.begin; i < summary.end; ++i)
      if (trace[i].kind == walker::Step::Call)
        reads[i] = model.replayReads(trace[i].value, summary.index);

  // Summary ends advance monotonically. Index the suffix only when a
  // partial replay needs it. A violated check bounds each search window.
  std::map<uint32_t, size_t> lastCall;
  size_t windowEnd = 0;
  auto reused = [&](size_t begin, uint32_t loc) {
    if (begin > windowEnd || !windowEnd) {
      lastCall.clear();
      for (windowEnd = begin; windowEnd < trace.size(); ++windowEnd) {
        const auto &step = trace[windowEnd];
        if (step.kind == walker::Step::Check && step.check == violated &&
            model.reaches(step.guard))
          break;
        if (step.kind == walker::Step::Call && model.reaches(step.guard))
          lastCall[step.loc] = windowEnd;
      }
    }
    auto it = lastCall.find(loc);
    return it != lastCall.end() && it->second >= begin;
  };

  size_t range = 0;
  for (size_t pos = 0; pos < trace.size() && !target && !unreplayedScalar;) {
    const auto &ranges = trace.summaryRanges();
    if (range >= ranges.size() || ranges[range].begin != pos) {
      visit(trace[pos++]);
      continue;
    }
    const auto &summary = ranges[range++];
    const APInt *entered = model.value(summary.guard);
    const APInt *count = entered && entered->isOne() ? model.value(summary.trips) : nullptr;
    if (count) {
      APInt trips = *count;
      const APInt *lower = summary.lower ? model.value(summary.lower) : nullptr;
      APInt first = lower ? *lower : APInt(trips.getBitWidth(), 0);
      // A return waypoint binds the next call at its site. Replay the prefix
      // through the last observed choice, including intervening calls. Reads
      // outside this range cannot affect its summarized memory. Unobserved
      // suffixes stay existential and cost no per-iteration work.
      APInt end = first;
      for (size_t i = summary.begin; i < summary.end && end != trips; ++i) {
        if (trace[i].kind == walker::Step::Call) {
          for (auto read : reads[i]) {
            const APInt *v = model.value(read);
            if (!v) { end = trips; break; }
            APInt at = v->zextOrTrunc(trips.getBitWidth());
            if (at.uge(first) && at.ult(trips) && at.uge(end))
              end = at + 1;
          }
          // Reusing a call site after the loop needs all preceding calls at
          // that site, even when their return values are otherwise unused.
          if (end != trips && reused(summary.end, trace[i].loc))
            end = trips;
        }
        if (trace[i].kind == walker::Step::Check && trace[i].check == violated &&
            model.reaches(trace[i].guard)) {
          const APInt *at = model.value(summary.index);
          if (!at) end = trips;
          else if (at->uge(first) && at->ult(trips) && at->uge(end)) end = *at + 1;
        }
      }
      for (APInt iteration = first; iteration.ult(end) && !target && !unreplayedScalar;
           ++iteration) {
        for (size_t i = summary.begin; i < summary.end; ++i) {
          walker::Step step = trace[i];
          if (step.kind == walker::Step::Assignment || step.kind == walker::Step::Blocked || step.kind == walker::Step::Assumption ||
              (step.kind == walker::Step::Check && step.check != violated))
            continue;
          step.guard = model.atIteration(step.guard, summary.index, iteration);
          if (step.value)
            step.value = model.atIteration(step.value, summary.index, iteration);
          if (visit(step))
            break;
        }
      }
      if (end.ult(trips) && !target)
        for (size_t i = summary.begin; i < summary.end; ++i)
          if (trace[i].kind == walker::Step::Branch)
            skippedSites.insert(site(trace[i]));
    } else if (!entered || !entered->isZero()) {
      for (size_t i = summary.begin; i < summary.end; ++i)
        if (trace[i].kind == walker::Step::Call || trace[i].kind == walker::Step::Branch)
          omit(trace[i], "cannot recover summary iteration count");
        else if (trace[i].kind == walker::Step::Check && trace[i].check == violated)
          visit(trace[i]);
    }
    pos = summary.end;
  }
  if (unreplayedScalar)
    return createStringError("cannot write a violation witness across an unreplayed "
                             "scalar loop summary at " +
                             unreplayedScalar->display());
  if (!target)
    return createStringError("cannot locate the violated check in the trace");
  if (!cleanup && trace.text(*target) != "reach_error")
    return createStringError("the violation (" + checks[violated].comment +
                             ") is not a call to reach_error");
  ir::SourceLoc targetLoc = trace.loc(*target);
  if (!files.count(targetLoc.file))
    return createStringError(std::string(cleanup ? "the cleanup target" : "the call to reach_error") +
                             " is in " + targetLoc.file + ", not in an input file");
  if (!targetLoc.line)
    return createStringError("missing target source line");
  if (cleanup) {
    // The target is the terminating statement. A closing brace names
    // only implicit fallthrough, not a jump there from an explicit return.
    auto token = [&](const ir::SourceLoc &loc) -> StringRef {
      auto file = files.find(loc.file);
      if (file == files.end() || !loc.line || !loc.col || loc.line > file->second.starts.size())
        return {};
      StringRef line = file->second.line(loc.line);
      return loc.col <= line.size() ? line.drop_front(loc.col - 1) : StringRef();
    };
    if (token(targetLoc).starts_with("}")) {
      auto edges = trace.returnEdges.find(target->loc);
      if (edges != trace.returnEdges.end())
        for (const auto &edge : edges->second) {
          if (!token(edge.from).starts_with("return"))
            continue;
          const APInt *taken = model.value(edge.guard);
          if (!taken)
            return createStringError("cannot recover the terminating return");
          if (taken->isOne()) {
            targetLoc = edge.from;
            break;
          }
        }
    }
  }
  // A branching waypoint right before the target says little the target
  // does not: mostly it is the if around the call to reach_error. With it,
  // CPAchecker 4.3's refinement fails on some tasks it confirms without it
  // (MathSAT cannot interpolate).
  if (lastBranching != std::string::npos)
    content.resize(lastBranching);
  waypoint(os, "target", targetLoc.file, targetLoc.line, targetLoc.col, targetLoc.function, "");

  emit([&](raw_ostream &w) {
    header(w, "violation_sequence", files, info, entry, specification);
    w << "  content:\n" << content;
  });
  return Error::success();
}

Error correctnessWitness(const WitnessModuleInfo &info, StringRef entry, raw_ostream &os,
                         ArrayRef<LoopInvariant> invariants, Specification specification) {
  auto files = inputFiles(info);
  if (files.empty())
    return createStringError("no input file can be read");
  header(os, "invariant_set", files, info, entry, specification);
  // Only unreach-call collects source annotations yet.
  if (specification != Specification::UnreachCall)
    invariants = {};
  std::string content;
  raw_string_ostream out(content);
  std::set<std::tuple<std::string, unsigned, unsigned, std::string>> seen;
  for (const auto &invariant : invariants) {
    const auto &loc = invariant.location;
    auto file = files.find(loc.file);
    if (file == files.end() || !loc.line)
      continue;
    auto point = keyword(file->second, loc.line, loc.col);
    if (!point)
      continue;
    StringRef word = file->second.line(point->first).drop_front(point->second - 1)
                         .take_while([](char c) { return isAlnum(c) || c == '_'; });
    if ((word != "for" && word != "while" && word != "do") ||
        !seen.emplace(loc.file, point->first, point->second,
                                invariant.expression).second)
      continue;
    out << "    - invariant:\n        type: loop_invariant\n        location:\n          file_name: ";
    writeQuoted(out, loc.file);
    out << "\n          line: " << point->first << "\n          column: " << point->second
        << "\n          function: ";
    writeQuoted(out, loc.function);
    out << "\n        value: ";
    writeQuoted(out, invariant.expression);
    out << "\n        format: c_expression\n";
  }
  if (content.empty())
    os << "  content: []\n";
  else
    os << "  content:\n" << content;
  return Error::success();
}

} // namespace vereda::witness
