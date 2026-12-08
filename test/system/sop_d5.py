#!/usr/bin/env python3
"""D5 runtime oracles and controlled allocation failures; see REQUIREMENTS5.md."""
from __future__ import annotations
import argparse
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET
from sop_d4 import Result, Settings, check_execution, run_command, sysroot_flags, xml_safe_text

SYSTEM = Path(__file__).resolve().parent
ROOT = SYSTEM.parent.parent
MANIFEST = SYSTEM / 'sop-d5-cases.json'


def program_cases(memory=False):
    cases = json.loads(MANIFEST.read_text())['cases']
    return [c for c in cases if not memory or c['kind'] != 'runtime']


def check_manifest():
    cases = program_cases()
    assert len({c['id'] for c in cases}) == len(cases)
    implemented = set()
    for case in cases:
        path = (SYSTEM / case['source']).resolve()
        assert path.is_relative_to(SYSTEM) and path.is_file(), path
        implemented.update(case['tests'])
    for path in (ROOT / 'test/unit').rglob('SOPD5*Test.cpp'):
        implemented.update(re.findall(r'\[(T\d+)\]', path.read_text()))
    planned = set(re.findall(r'^\| (T\d+)\b', (ROOT/'REQUIREMENTS5.md').read_text(), re.M))
    assert implemented == planned, (sorted(planned-implemented), sorted(implemented-planned))
    print(f'D5 manifest and {len(planned)} test-plan identifiers are consistent.')


def run_case(case, mode, settings, scratch):
    start = time.monotonic()
    name = f"D5.{case['id']}.{mode}"
    work = scratch / name
    work.mkdir()
    stage = 'compile'
    try:
        flags = ['-do'] if mode == 'unoptimized' else []
        if settings.sanitize:
            flags.append('--san')
        suffix = '.ll' if case.get('fail_allocation') else '.bc'
        module = work / ('program' + suffix)
        command = [str(settings.compiler), *flags]
        if suffix == '.ll':
            command.append('--asm')
        command += [str(SYSTEM/case['source']), '-o', str(module)]
        process = run_command(command, settings.timeout)
        if process.returncode:
            return [Result(name, False, f'compile failed:\n{process.stdout}{process.stderr}')]
        link = [settings.clang, '-w', *sysroot_flags()]
        if settings.sanitize:
            link.append('-fsanitize=address')
        if case.get('fail_allocation'):
            # Replace only generated-module allocator references. This is a
            # test harness transformation; production IR/runtime have no hook.
            text = module.read_text()
            assert '@calloc(' in text, 'test module has no allocation to fail'
            module.write_text(text.replace('@calloc(', '@_top_d5_test_calloc('))
            link += [f"-DD5_FAIL_ALLOCATION={case['fail_allocation']}", str(SYSTEM/'d5/fail_alloc.c')]
        stage = 'link'
        process = run_command([*link, str(module), str(settings.runtime), '-o', str(work/'program')], settings.timeout)
        if process.returncode:
            return [Result(name, False, f'link failed:\n{process.stdout}{process.stderr}')]
        env = dict(os.environ)
        if settings.sanitize:
            env['ASAN_OPTIONS'] = env.get('ASAN_OPTIONS', '') + ':detect_leaks=1:halt_on_error=1'
            env['LSAN_OPTIONS'] = env.get('LSAN_OPTIONS', '') + ':exitcode=23'
        results = []
        stage = 'execution'
        for number, arguments in enumerate(case.get('runs', [[]]), 1):
            process = run_command([str(work/'program'), *arguments], settings.timeout, env)
            if case['kind'] == 'runtime':
                message = check_execution(case, process)
            else:
                expected = ''.join(f'Program output: {value}\n' for value in case.get('outputs', [0]))
                message = ''
                if process.returncode != 0 or process.stdout != expected or re.search(r'AddressSanitizer|LeakSanitizer', process.stderr):
                    message = f'exit {process.returncode}; expected {expected!r}\n{process.stdout}{process.stderr}'
            label = name if len(case.get('runs', [[]])) == 1 else f'{name}.{number}'
            results.append(Result(label, not message, message, time.monotonic()-start))
        return results
    except (OSError, subprocess.SubprocessError, AssertionError) as error:
        return [Result(name, False, f'{stage}: {error}', time.monotonic()-start)]


def write_junit(results, path):
    suite = ET.Element('testsuite', name='SOP D5', tests=str(len(results)), failures=str(sum(not r.passed for r in results)))
    for result in results:
        case = ET.SubElement(suite, 'testcase', name=result.name, time=f'{result.duration:.3f}')
        if not result.passed:
            ET.SubElement(case, 'failure').text = xml_safe_text(result.message)
    path.parent.mkdir(parents=True, exist_ok=True)
    ET.ElementTree(suite).write(path, encoding='unicode', xml_declaration=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--san', action='store_true', help='run successful cases with ASan and leak detection')
    parser.add_argument('--case', action='append', default=[])
    parser.add_argument('--mode', choices=['both','optimized','unoptimized'], default='both')
    parser.add_argument('--jobs', '-j', type=int, default=2)
    parser.add_argument('--junit', type=Path)
    args = parser.parse_args()
    if args.check:
        check_manifest(); return 0
    compiler = Path(os.environ.get('TOPC', ROOT/'build/src/topc')).resolve()
    runtime = Path(os.environ.get('RTLIB', compiler.parent.parent/'rtlib'))/'top_rtlib.bc'
    clang = os.environ.get('TOPCLANG', '')
    if not clang:
        parser.error('TOPCLANG must name the clang matching the compiler build')
    settings = Settings(compiler, clang, runtime, args.san)
    cases = program_cases(args.san)
    if args.case:
        selected = set(args.case)
        unknown = selected - {c['id'] for c in cases}
        if unknown:
            parser.error(f'unknown or excluded cases: {sorted(unknown)}')
        cases = [c for c in cases if c['id'] in selected]
    modes = ['optimized','unoptimized'] if args.mode == 'both' else [args.mode]
    results = []
    with tempfile.TemporaryDirectory(prefix='sopc-d5-') as temp:
        scratch = Path(temp)
        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1,args.jobs)) as pool:
            futures = [pool.submit(run_case,c,m,settings,scratch) for c in cases for m in modes]
            for future in concurrent.futures.as_completed(futures):
                for result in future.result():
                    results.append(result)
                    print(('PASS ' if result.passed else 'FAIL ') + result.name)
                    if result.message:
                        print(result.message.rstrip())
    results.sort(key=lambda r:r.name)
    if args.junit:
        write_junit(results,args.junit)
    passed = sum(r.passed for r in results)
    print(f'{passed}/{len(results)} D5 runtime checks passed')
    return 0 if passed == len(results) else 1


if __name__ == '__main__':
    sys.exit(main())
