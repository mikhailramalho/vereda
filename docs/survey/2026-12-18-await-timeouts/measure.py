"""Replay the Concurrency cases in the Dec 18 nightly under the survey probe.

Run from the patched source tree. See the accompanying survey for the build,
the stop-at-ledger wrapper and the meaning of the L1968 flag bits.
"""

import argparse
import bz2
import concurrent.futures
import io
import json
from pathlib import Path
import resource
import shlex
import subprocess
import xml.etree.ElementTree as ET
import zipfile


def cases(archive):
    with zipfile.ZipFile(archive) as z:
        for name in z.namelist():
            if 'Concurrency' not in name or not name.endswith('.xml.bz2'):
                continue
            stem = name.split('.results.')[0]
            xml = ET.fromstring(bz2.decompress(z.read(name)))
            with zipfile.ZipFile(io.BytesIO(z.read(stem + '.logfiles.zip'))) as logs:
                for run in xml.findall('run'):
                    values = {c.get('title'): c.get('value') for c in run.findall('column')}
                    timeout = values['status'] == 'TIMEOUT'
                    if not timeout and values['category'] != 'correct':
                        continue
                    task = run.get('name').split('/c/')[-1]
                    prop = run.get('properties')
                    logfile = f'{stem}.logfiles/{prop}.{Path(task).name}.log'
                    log = logs.read(logfile).decode(errors='replace').splitlines()
                    yield task, prop, timeout, log[0], log[-1]


def measure(case):
    task, prop, timeout, cmd, last = case
    args = shlex.split(cmd)
    assert args[3:5] == ['--incremental-bmc', '--k-induction']
    flags = [a.replace('sv-benchmarks/', str(opts.sv.resolve()) + '/') for a in args[5:]]
    for bound in ([3, 7] if timeout else [3]):
        command = ['timeout', '-k', '1', '8', './vereda.py', '--bin',
                   'build/stop-at-ledger', '--clang', str(opts.clang), '--unwind', str(bound)]
        result = subprocess.run(command + flags, capture_output=True, text=True)
        loops, direct = {}, {}
        total = accesses = None
        for line in result.stderr.splitlines():
            if line.startswith('L1968 '):
                _, site, why, _, _, flags1968, _ = line.split()
                loops[site] = [why, flags1968]
            elif line.startswith('D1968 '):
                _, site, count = line.split()
                direct[site] = int(count)
            elif line.startswith('E1968 '):
                total, accesses = map(int, line.split()[1:])
        rejected = {site: info for site, info in loops.items() if info[0] != 'accept'}
        if total is not None:
            assert sum(direct.values()) <= total
        yield dict(task=task, property=prop, timeout=timeout, last=last, bound=bound,
                   events=total, accesses=accesses, loops=loops, direct=direct,
                   rejected_events=sum(direct.get(site, 0) for site in rejected))


def replay(case):
    return list(measure(case))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    parser.add_argument('sv', type=Path)
    parser.add_argument('clang', type=Path)
    opts = parser.parse_args()
    resource.setrlimit(resource.RLIMIT_AS, (4096 * 1024**2,) * 2)
    with concurrent.futures.ThreadPoolExecutor(10) as pool:
        for records in pool.map(replay, cases(opts.archive)):
            for record in records:
                print(json.dumps(record), flush=True)
