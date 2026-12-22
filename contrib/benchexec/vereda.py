"""BenchExec tool-info module for Vereda: copy it into the benchexec.tools package
and use `<benchmark tool="vereda">`. The tool directory holds vereda-wrapper.py, vereda and
the binary with its models; pass `--clang` in the benchmark's options when
clang is not on PATH."""
from benchexec import result
import benchexec.tools.template
from benchexec.tools.sv_benchmarks_util import get_data_model_from_task, ILP32, LP64

# The SV-COMP verdict vereda prints on a line of its own under
# --property-file.
VERDICTS = {
    "FALSE_DATARACE": (result.RESULT_FALSE_DATARACE if hasattr(result, "RESULT_FALSE_DATARACE")
                       else "false(no-data-race)"),
    "TRUE": result.RESULT_TRUE_PROP,
    "FALSE_REACH": result.RESULT_FALSE_REACH,
    "FALSE_OVERFLOW": result.RESULT_FALSE_OVERFLOW,
    "FALSE_TERMINATION": result.RESULT_FALSE_TERMINATION,
    "FALSE_DEREF": result.RESULT_FALSE_DEREF,
    "FALSE_FREE": result.RESULT_FALSE_FREE,
    "FALSE_MEMTRACK": result.RESULT_FALSE_MEMTRACK,
    "FALSE_MEMCLEANUP": result.RESULT_FALSE_MEMCLEANUP,
    "UNKNOWN": result.RESULT_UNKNOWN,
}


# The lines the binary prints when it proves the program, and the proof
# column's value for each.
PROOFS = {
    "Proved by k-induction": "k-induction",
    "Proved by base case (complete unwinding)": "complete unwinding",
    "Memory safety follows from fixed stack or local global objects": "memory objects",
    "Thread invariant excludes all error calls": "thread invariant",
}


class Tool(benchexec.tools.template.BaseTool2):
    """Vereda: bounded model checking of C through LLVM IR.
    https://github.com/mikhailramalho/vereda"""

    def executable(self, tool_locator):
        return tool_locator.find_executable("vereda-wrapper.py")

    def program_files(self, executable):
        import os
        root = os.path.dirname(executable)
        files = [executable, os.path.join(root, "vereda"), os.path.join(root, "vereda_properties.py")]
        binary_dir = root
        if not os.path.isfile(os.path.join(root, "vereda-bin")):
            binary_dir = os.path.join(root, "build")
        for name in ("vereda-bin", "models-32.bc", "models-64.bc",
                     "rustc-path.txt", "clang-path.txt"):
            path = os.path.join(binary_dir, name)
            if os.path.isfile(path):
                files.append(path)
        return files

    def name(self):
        return "Vereda"

    def project_url(self):
        return "https://github.com/mikhailramalho/vereda"

    def version(self, executable):
        # "Vereda 0.1.0 (LLVM 23.1.6, camada 0.25)"
        return self._version_from_tool(executable, line_prefix="Vereda ").split()[0]

    def cmdline(self, executable, options, task, rlimits):
        data_model = get_data_model_from_task(task, {ILP32: "-m32", LP64: "-m64"})
        if data_model:
            options = options + [data_model]
        if task.property_file:
            options = options + ["--property-file", task.property_file]
        return [executable] + options + list(task.input_files)

    def determine_result(self, run):
        for line in reversed(run.output):
            if line.strip() in VERDICTS:
                return VERDICTS[line.strip()]
        if any(line.startswith("vereda-wrapper.py: unsupported property") for line in run.output):
            return result.RESULT_ERROR + " (unsupported property)"
        return result.RESULT_ERROR

    def get_value_from_output(self, output, identifier):
        """The proof column (identifier "proof"): what proved a TRUE answer.
        The reason column (identifier "reason"): why there is no verdict,
        the text after VERIFICATION UNKNOWN, the last error line, or the
        first error clang gave compiling the task."""
        if identifier == "proof":
            for line in output:
                for text, proof in PROOFS.items():
                    if text in line:
                        return proof
            return None
        if identifier != "reason":
            return None
        for line in reversed(output):
            if line.startswith("VERIFICATION UNKNOWN:"):
                return line.split(":", 1)[1].strip()
        for line in reversed(output):
            if line.startswith(("vereda-wrapper.py: ", "vereda: ")):
                return line.strip()
        for line in output:
            if ": error: " in line:
                return "clang: " + line.split(": error: ", 1)[1].strip()
        return None
