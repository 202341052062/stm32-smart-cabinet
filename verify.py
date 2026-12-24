"""作品集整理阶段新增。仅在临时目录编译，不联网，不访问硬件。"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
TARGETS = (
    ('cabinet', 'fuzzy', 'test_fuzzy'),
    ('cabinet', 'fuzzy', 'fixture'),
)


def run(args, cwd=ROOT):
    subprocess.run(args, check=True, cwd=cwd, timeout=120)


def python(*args):
    run([sys.executable, '-B', '-X', 'utf8', *args])


def build_and_test(compiler, temp):
    for folder, library, name in TARGETS:
        print(f'\n[{compiler}] {folder}/{name}', flush=True)
        sources = [str(ROOT / folder / (stem + '.c')) for stem in (library, name)]
        binary = temp / (name + ('.exe' if os.name == 'nt' else ''))
        if compiler == 'cl':
            cmd = ['cl', '/nologo', '/utf-8', '/std:c11', '/W4', '/WX',
                   *sources, '/Fe:' + str(binary)]
        else:
            cmd = [compiler, '-std=c11', '-Wall', '-Wextra', '-Werror',
                   *sources, '-lm', '-o', str(binary)]
        run(cmd, cwd=temp)
        if name == 'fixture':
            python('-m', 'cabinet.check_fixture', str(binary))
        else:
            run([str(binary)], cwd=temp)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', choices=('gcc', 'clang', 'cl', 'cc'))
    args = parser.parse_args()
    candidates = ('cl', 'gcc', 'clang', 'cc') if os.name == 'nt' else ('gcc', 'clang', 'cc')
    compiler = args.cc or next((cc for cc in candidates if shutil.which(cc)), None)
    if not compiler or not shutil.which(compiler):
        parser.error('C11 compiler required. For Python only, run python -m unittest -v')
    python('-m', 'unittest', '-v')
    python('demo.py')
    with tempfile.TemporaryDirectory(prefix='portfolio-') as folder:
        build_and_test(compiler, Path(folder).resolve())
    print('\nAll offline checks passed.')


if __name__ == '__main__':
    main()
