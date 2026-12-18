"""Read a completed run.py output directory and subtract counters accumulated while walking."""

from collections import Counter
from pathlib import Path
import re
import sys


def stats(block):
    return Counter(
        {key: int(value) for key, value in re.findall(r"(?:CADICAL |BZ )([^ ]+) (\d+)", block)}
    )


root = Path(sys.argv[1])
files = sorted(root.glob("profile-*/log"))
assert len(files) == 2
for file in files:
    task = file.parent.name.removeprefix("profile-")
    base = (root / ("base-" + task) / "log").read_text()
    for line in base.splitlines():
        if "Walk time:" in line or "Solving with" in line or " RSS " in line:
            print(task, line)
    query = (root / ("dump-" + task) / "first.smt2").read_text()
    print(
        "stores/selects/asserts",
        *(query.count("(" + key + " ") for key in ("store", "select", "assert"))
    )
    log = file.read_text()
    before, after = log.split("PROFILE start 1 ")
    assert "Solving with" in before and "PROFILE start 2" not in after
    assert "Checking bound k = 1" in before
    if "preflight n=" in before:
        assert "PROFILE same_sat=1" in after
    blocks = after.split("PROFILE calls=1 ")[1:]
    assert len(blocks) > 1
    for block in blocks:
        print(block.splitlines()[0])
    start, end = stats(blocks[0]), stats(blocks[-1])
    delta = end - start
    for key in ("conflicts", "decisions", "propagations", "clauses"):
        print(key, start[key], end[key])
    for key, value in delta.items():
        if (
            ("solver::array::" in key and "lemma_size" not in key)
            or "bitblast::" in key
            and "time_" in key
        ):
            print(key, value)
    sizes = {int(k.split("::")[-1]): v for k, v in delta.items() if "array::lemma_size" in k}
    print("max / above 500", max(sizes), sum(v for k, v in sizes.items() if k > 500))
    hits = Counter(re.findall(r"HIST phase=1 kind=(\d+) index=(\d+) root=(\S+)", after))
    print("history", hits)
    for i, key in enumerate(("CONGRUENCE", "ACCESS_STORE", "ACCESS_CONST_ARRAY")):
        assert (
            sum(v for (kind, _, _), v in hits.items() if kind == str(i))
            == delta["solver::array::lemmas::" + key]
        )
