"""SV-COMP policy of vereda-wrapper.py: the binary's flags for each property
and the SV-COMP answer for the binary's output."""
import re


def enabled(arguments, name, default=False):
    """Whether the last of arguments' name flags turns it on."""
    value = default
    for arg in arguments:
        flag, separator, setting = arg.partition("=")
        if flag == name:
            value = not separator or setting.lower() not in ("false", "0")
    return value


def profile_flags(name, property_file=None, prune_const_writes=True):
    """The binary's flags for property name. They turn every other check off,
    so they override check flags given before them."""
    # Keep scanf's switch: memory safety needs unbounded-field violations.
    flags = ["--runtime-checks=false", "--sanitizer-checks=false",
             "--ub-pointer-check=false", "--ub-pointer-relation-check=false",
             "--ub-div-by-zero-check=false", "--ub-count-zero-check=false",
             "--ub-float-cast-overflow-check=false", "--ub-alignment-check=false",
             "--ub-uninit-check=false", "--vla-size-check=false",
             "--ub-data-race-check=false",
             "--deadlock-check=false", "--memory-leak-check=false",
             "--no-reachable-memory-leak=false", "--no-abnormal-memory-leak=false",
             "--memory-cleanup-check=false", "--memory-event-checks=false",
             "--invalid-free-check=false", "--error-call=", "--termination=false"]
    flags += {
        "unreach-call": ["--error-call=reach_error"],
        "no-overflow": ["--sanitizer-checks=true"],
        "termination": ["--termination"],
        "no-data-race": ["--ub-data-race-check"],
        "valid-memsafety": ["--ub-pointer-check=true", "--memory-event-checks",
                            "--memory-leak-check", "--no-reachable-memory-leak",
                            "--no-abnormal-memory-leak"],
        "valid-memcleanup": ["--memory-cleanup-check"],
    }[name]
    if prune_const_writes:
        flags += ["--prune-const-writes"]
    if property_file:
        flags += ["--witness-specification=" + property_file]
    flags += ["--witness-invariants=" + str(name == "unreach-call").lower(),
              "--violation-witness=" + str(name in ("unreach-call", "no-data-race")).lower()]
    return flags


FREES = {"invalid-pointer-freed", "free-non-dynamic-memory", "free-non-zero-offset",
         "invalidated-dynamic-object-freed"}


def verdict(output, name):
    """The SV-COMP answer to property name for the binary's output, or None
    when the output holds no verdict."""
    states = re.findall(r"^VERIFICATION (SUCCESSFUL|FAILED|UNKNOWN)\b", output, re.M)
    if not states:
        return None
    if states[-1] != "FAILED":
        return "TRUE" if states[-1] == "SUCCESSFUL" else "UNKNOWN"
    failures = re.findall(r"^FAILED CHECK: (.+)$", output, re.M)
    if not failures:
        return None
    kind = failures[-1]
    # A failed unwinding assertion shows no violation, nor non-termination.
    if kind == "non-termination":
        return "FALSE_TERMINATION"
    if kind == "unwinding" or name == "termination":
        return "UNKNOWN"
    if name == "valid-memsafety":
        if kind == "memory-leak":
            return "FALSE_MEMTRACK"
        return "FALSE_FREE" if kind in FREES else "FALSE_DEREF"
    return {"unreach-call": "FALSE_REACH", "no-overflow": "FALSE_OVERFLOW",
            "no-data-race": "FALSE_DATARACE",
            "valid-memcleanup": "FALSE_MEMCLEANUP"}[name]
