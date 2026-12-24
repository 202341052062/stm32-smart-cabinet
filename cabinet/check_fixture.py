"""作品集整理阶段新增。交叉验证原始串口字节、C 输出及固定预期。"""
import argparse
from pathlib import Path
import subprocess
from .telemetry import decode
from .stream import TelemetryStream

# tag, temperature in tenths, humidity, smoke, door, vibration, risk,
# level, source, temperature factor (humidity factor is 0 in these cases).
CASES = (
    ('normal',    200, 50,   0, 0, 0,  0, 0, 0,  0),
    ('low34',     296, 50,   0, 0, 0, 34, 0, 1, 45),
    ('warn35',    298, 50,   0, 0, 0, 35, 1, 1, 47),
    ('warn64',    332, 50,   0, 0, 0, 64, 1, 1, 85),
    ('high65',    333, 50,   0, 0, 0, 65, 2, 1, 86),
    ('invalid',     0,  0,   0, 0, 0,  0, 0, 0,  0),
    ('smoke',       0,  0, 100, 0, 0, 76, 2, 3,  0),
    ('vibration', 200, 50,   0, 0, 1, 55, 1, 6,  0),
    ('door',      200, 50,   0, 1, 0, 90, 2, 5,  0),
    ('reset',     200, 50,   0, 0, 0,  0, 0, 0,  0),
)


def check_row(wire, reference, case):
    name, t, h, smoke, door, vib, risk, level, source, temp_factor = case
    data = decode(wire)
    expected = (f'#T,t={t/10:.1f},h={h}.0,s={smoke},a=0,d={door},v={vib},p=0,'
                f'i={door},b=0,lv={level},rs={risk},sc={source},lk=0,fn=0\r\n')
    if wire != expected.encode('ascii'):
        raise ValueError(f'{name}: wire format or field mismatch')
    tag, *values = reference.decode('ascii').split()
    numbers = tuple(map(int, values))
    if tag != name or numbers != (risk, level, source, temp_factor, 0):
        raise ValueError(f'{name}: unexpected C result')
    if (data['rs'], data['lv'], data['sc']) != numbers[:3]:
        raise ValueError(f'{name}: decoder disagrees with C')


def check(stdout, stderr):
    rows, refs = stdout.splitlines(keepends=True), stderr.splitlines()
    if len(rows) != len(CASES) or len(refs) != len(CASES):
        raise ValueError('wrong row count')
    for row, ref, case in zip(rows, refs, CASES):
        check_row(row, ref, case)
    expected = [decode(row) for row in rows]
    for step in (1, 17, len(stdout)):
        stream = TelemetryStream()
        actual = []
        for i in range(0, len(stdout), step):
            actual.extend(stream.feed(stdout[i:i+step]))
        stream.finish()
        if actual != expected or any((stream.malformed, stream.overlong, stream.truncated)):
            raise ValueError(f'UART stream mismatch with chunk size {step}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('fixture', type=Path)
    exe = parser.parse_args().fixture.resolve(strict=True)
    run = subprocess.run([str(exe)], capture_output=True, check=True, timeout=10)
    check(run.stdout, run.stderr)
    print(f'C -> #T -> Python: {len(CASES)} cases passed (34/35, 64/65, invalid env, reset)')
