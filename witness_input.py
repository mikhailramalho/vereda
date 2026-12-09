"""Read YAML loop claims and splice them using clang's source ranges.

Clang parses both the program and the claim. The splice is shared front-end
machinery for invariant candidates and future correctness-witness validation.
"""
import json
import os
import subprocess


MARKER = "__VERIFIER_loop_invariant"


def info(message):
    print("[INFO] Skipped witness invariant: " + message, flush=True)


def read_invariants(path):
    try:
        import yaml
        with open(path, encoding="utf-8") as stream:
            entries = yaml.safe_load(stream)
        if not isinstance(entries, list):
            raise ValueError("expected a sequence of witness entries")
        result = []
        for entry in entries:
            if not isinstance(entry, dict):
                info("invalid witness entry")
                continue
            if str(entry.get("metadata", {}).get("format_version")) not in ("2.0", "2.1"):
                info("expected witness format 2.0 or 2.1")
                continue
            if entry.get("entry_type") != "invariant_set":
                continue
            for item in entry.get("content", []):
                claim = item.get("invariant", {})
                if claim.get("type") == "loop_invariant" and claim.get("format") == "c_expression":
                    result.append(claim)
        return result
    except (ImportError, OSError, ValueError, TypeError, AttributeError) as error:
        info(str(error))
    except Exception as error:
        # PyYAML's exception type is unavailable when the import itself fails.
        info("cannot read YAML: " + str(error))
    return []


def nodes(node):
    yield node
    for child in node.get("inner", []):
        yield from nodes(child)


def extent(node):
    begin, end = node["range"]["begin"], node["range"]["end"]
    # Macro expansions cannot be spliced at their spelling locations.
    return begin["offset"], end["offset"] + end["tokLen"]


def pure_expression(node):
    """Admit total scalar integer expressions, using clang's parsed AST.

    Eager Boolean operands make a single header DAG. This is safe only after
    every operand passes the totality audit, including normally unevaluated
    operands. Memory indirection, volatile reads and potentially undefined
    arithmetic are refused rather than changing the program's behavior.
    """
    kind = node.get("kind")
    ty = " ".join(node.get("type", {}).get(key, "")
                  for key in ("qualType", "desugaredQualType"))
    if any(word in ty for word in ("volatile", "_Atomic", "*", "float", "double")):
        raise ValueError("expression is not a total scalar integer expression")
    children = node.get("inner", [])
    if kind in ("ParenExpr", "ImplicitCastExpr", "CStyleCastExpr"):
        if node.get("castKind") not in (None, "LValueToRValue", "IntegralCast", "NoOp", "IntegralToBoolean"):
            raise ValueError("unsupported expression cast")
    elif kind == "DeclRefExpr":
        if node.get("referencedDecl", {}).get("kind") not in ("VarDecl", "ParmVarDecl", "EnumConstantDecl"):
            raise ValueError("expression refers to a function")
    elif kind in ("IntegerLiteral", "CharacterLiteral"):
        pass
    elif kind == "UnaryOperator":
        op = node.get("opcode")
        literal_minus = (op == "-" and children[0].get("kind") == "IntegerLiteral")
        if op not in ("!", "~", "+", "-") or (op == "-" and "unsigned" not in ty and not literal_minus):
            raise ValueError("side effect or potentially undefined unary operation")
    elif kind == "BinaryOperator":
        op = node.get("opcode")
        if op not in ("==", "!=", "<", "<=", ">", ">=", "&", "|", "^", "&&", "||", "+", "-", "*"):
            raise ValueError("side effect or potentially undefined binary operation")
        if op in ("+", "-", "*") and "unsigned" not in ty:
            raise ValueError("potentially overflowing signed arithmetic")
    else:
        raise ValueError("unsupported or side-effecting expression: " + str(kind))
    rendered = [pure_expression(child) for child in children]
    # Emit only audited AST nodes. Copying gaps between their source ranges
    # would also copy preprocessing operators such as _Pragma, which have no
    # expression node and could change how the rest of the source compiles.
    cast_type = node.get("type", {}).get("desugaredQualType",
                                         node.get("type", {}).get("qualType", ""))
    if kind in ("IntegerLiteral", "CharacterLiteral"):
        return f"(({cast_type})({node['value']}))"
    if kind == "DeclRefExpr":
        return node["referencedDecl"]["name"]
    if kind in ("CStyleCastExpr", "ImplicitCastExpr"):
        return f"(({cast_type})({rendered[0]}))"
    if kind == "ParenExpr":
        return f"({rendered[0]})"
    if kind == "UnaryOperator":
        return f"({node['opcode']}({rendered[0]}))"
    op = node["opcode"]
    if op in ("&&", "||"):
        op = "&" if op == "&&" else "|"
        return f"((!!({rendered[0]})) {op} (!!({rendered[1]})))"
    return f"(({rendered[0]}) {op} ({rendered[1]}))"


def splice_invariants(source, claims, command, directory, source_name=None):
    """Return a compilable copy and debug mapping, or the unchanged source.

    command holds clang and the source compilation flags, without an input or
    output. Each claim is trial-compiled independently, so a bad claim cannot
    disable another one or fail the verification run.
    """
    source_name = source_name or source
    if not claims:
        return source, []
    try:
        with open(source, encoding="utf-8") as stream:
            text = stream.read()
    except (OSError, ValueError) as error:
        info(str(error))
        return source, []
    copy = os.path.join(directory, "witness-" + os.path.basename(source) + ".c")
    quoted = ["-iquote", os.path.dirname(os.path.abspath(source))]

    def ast(path):
        proc = subprocess.run(command + quoted + ["-fsyntax-only", "-Xclang", "-ast-dump=json", path],
                              capture_output=True, text=True, check=False)
        if proc.returncode:
            raise ValueError("clang rejected the expression or source")
        tree = json.loads(proc.stdout)
        with open(path, encoding="utf-8") as stream:
            spelling = stream.read()
        # Clang reports byte offsets; Python slices Unicode code points.
        positions = {}
        byte = 0
        for index, character in enumerate(spelling):
            positions[byte] = index
            byte += len(character.encode("utf-8"))
        positions[byte] = len(spelling)

        def offsets(value):
            if isinstance(value, dict):
                if "offset" in value:
                    begin = value["offset"]
                    end = begin + value.get("tokLen", 0)
                    if begin in positions and end in positions:
                        value["offset"] = positions[begin]
                        if "tokLen" in value:
                            value["tokLen"] = positions[end] - positions[begin]
                for child in value.values():
                    offsets(child)
            elif isinstance(value, list):
                for child in value:
                    offsets(child)
        offsets(tree)
        return tree

    try:
        tree = ast(source)
    except (ValueError, KeyError, RecursionError) as error:
        info(str(error))
        return source, []
    edits = {}
    for claim in claims:
        try:
            loc = claim["location"]
            name = loc["file_name"]
            if not (os.path.realpath(name) == os.path.realpath(source_name) or
                    (not os.path.isabs(name) and name == os.path.basename(source_name))):
                continue
            line, column = loc["line"], loc["column"]
            lines = text.splitlines(keepends=True)
            if (type(line) is not int or type(column) is not int or
                    not (1 <= line <= len(lines)) or
                    not (1 <= column <= len(lines[line - 1].encode("utf-8")))):
                raise ValueError("invalid line or column")
            prefix = lines[line - 1].encode("utf-8")[:column - 1].decode("utf-8")
            offset = sum(len(s) for s in lines[:line - 1]) + len(prefix)
            target = None
            for node in nodes(tree):
                kind = node.get("kind")
                if kind not in ("WhileStmt", "ForStmt"):
                    continue
                if "includedFrom" in node.get("range", {}).get("begin", {}):
                    continue
                children = node["inner"]
                cond = children[-2] if kind == "WhileStmt" else children[2]
                try:
                    begin, end = extent(cond)
                    loop_begin = extent(node)[0]
                except KeyError:
                    continue
                if offset == loop_begin or begin <= offset < end:
                    target = begin, end
                    break
            if target is None:
                raise ValueError("location is not a loop controlling expression")
            begin, end = target
            expression = claim["value"]
            if (not isinstance(expression, str) or "\n" in expression or
                    "\r" in expression or "#" in expression):
                raise ValueError("invalid expression text")
            declaration = (f"extern void {MARKER}(_Bool);\n"
                           + "#line 1 " + json.dumps(source_name) + "\n")
            trial = text[:begin] + f"({MARKER}(!!({expression})), " + text[begin:end] + ")" + text[end:]
            with open(copy, "w", encoding="utf-8") as stream:
                stream.write(declaration + trial)
            parsed = ast(copy)
            for node in nodes(parsed):
                if node.get("kind") == "FunctionDecl" and node.get("name") == MARKER:
                    if ("__attribute__" in node.get("type", {}).get("qualType", "") or
                            any(child.get("kind") != "ParmVarDecl"
                                for child in node.get("inner", []))):
                        raise ValueError("marker declaration has attributes or a definition")
            calls = [node for node in nodes(parsed) if node.get("kind") == "CallExpr"
                     and any(n.get("referencedDecl", {}).get("name") == MARKER
                             for n in nodes(node.get("inner", [{}])[0]))]
            if len(calls) != 1:
                raise ValueError("cannot identify the invariant marker")
            argument = calls[0]["inner"][1]
            if any("unsigned-integer-overflow" in flag for flag in command):
                if any(node.get("opcode") in ("+", "-", "*") for node in nodes(argument)):
                    raise ValueError("arithmetic would introduce unsigned overflow checks")
            rendered = pure_expression(argument)
            edits.setdefault(target, []).append(rendered)
        except (ValueError, KeyError, TypeError, IndexError, RecursionError) as error:
            info(str(error))
    if not edits:
        return source, []
    for (begin, end), expressions in sorted(edits.items(), reverse=True):
        markers = ", ".join(f"{MARKER}({e})" for e in expressions)
        text = text[:begin] + f"({markers}, " + text[begin:end] + ")" + text[end:]
    with open(copy, "w", encoding="utf-8") as stream:
        stream.write(declaration + text)
    return copy, quoted + ["-ffile-prefix-map=" + copy + "=" + source_name]
