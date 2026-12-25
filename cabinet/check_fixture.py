"""作品集整理阶段新增。交叉验证原始串口字节、C 输出及固定预期。"""
import argparse
import json
from dataclasses import dataclass
from pathlib import Path
import subprocess
from .telemetry import decode
from .stream import TelemetryStream


@dataclass(frozen=True)
class Case:
    name: str
    risk: int
    level: int
    source: int
    t: int = 200  # tenths of a degree
    h: int = 50
    temp_factor: int = 0
    smoke: int = 0
    door: int = 0
    intrusion: int = 0
    vibration: int = 0


CASES = (
    Case('normal', 0, 0, 0),
    Case('low34', 34, 0, 1, t=296, temp_factor=45),
    Case('warn35', 35, 1, 1, t=298, temp_factor=47),
    Case('warn64', 64, 1, 1, t=332, temp_factor=85),
    Case('high65', 65, 2, 1, t=333, temp_factor=86),
    Case('invalid', 0, 0, 0, t=0, h=0),
    Case('smoke', 76, 2, 3, t=0, h=0, smoke=100),
    Case('vibration', 55, 1, 6, vibration=1),
    Case('authorized', 18, 0, 10, door=1),
    Case('door', 90, 2, 5, door=1, intrusion=1),
    Case('combined', 90, 2, 3, door=1, intrusion=1, smoke=100),
    Case('reset', 0, 0, 0),
)


def check_row(wire, reference, case):
    name = case.name
    data = decode(wire)
    expected = (f'#T,t={case.t/10:.1f},h={case.h}.0,s={case.smoke},a=0,'
                f'd={case.door},v={case.vibration},p=0,i={case.intrusion},'
                f'b={int(case.level != 0)},lv={case.level},rs={case.risk},'
                f'sc={case.source},lk=0,fn=0\r\n')
    if wire != expected.encode('ascii'):
        raise ValueError(f'{name}: wire format or field mismatch')
    if (data['d'], data['i'], data['b']) != (case.door, case.intrusion, int(case.level != 0)):
        raise ValueError(f'{name}: incorrect door, intrusion or buzzer flag')
    tag, *values = reference.decode('ascii').split()
    numbers = tuple(map(int, values))
    if tag != name or numbers != (case.risk, case.level, case.source, case.temp_factor, 0):
        raise ValueError(f'{name}: unexpected C result')
    if (data['rs'], data['lv'], data['sc']) != numbers[:3]:
        raise ValueError(f'{name}: decoder disagrees with C')


def check_monitor(page, rows):
    """The public replay must show the same labeled lines as the C fixture."""
    raw = page.split('<script type="application/json" id="samples">', 1)
    if len(raw) != 2:
        raise ValueError('monitor data is missing')
    items = json.loads(raw[1].split('</script>', 1)[0])
    actual = [(r['id'], r['wire'].encode('ascii')) for r in items]
    if actual != [(c.name, row) for c, row in zip(CASES, rows, strict=True)]:
        raise ValueError('monitor differs from the C fixture')


def check(stdout, stderr):
    rows, refs = stdout.splitlines(keepends=True), stderr.splitlines()
    if len(rows) != len(CASES) or len(refs) != len(CASES):
        raise ValueError('wrong row count')
    for row, ref, case in zip(rows, refs, CASES):
        check_row(row, ref, case)
    check_monitor(Path(__file__).with_name('monitor.html').read_text(encoding='utf-8'), rows)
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
    print(f'C -> #T -> Python + HTML: {len(CASES)} cases passed (34/35, 64/65, invalid env, door flags, tied sources, reset)')
