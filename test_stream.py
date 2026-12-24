"""Stream-level tests complement the strict single-record decoder."""
from random import Random
import unittest

from cabinet.stream import TelemetryStream
from cabinet.telemetry import DEMO, decode


def run_capture(chunks):
    rx = TelemetryStream()
    records = []
    for chunk in chunks:
        records.extend(rx.feed(chunk))
    rx.finish()
    return records, (rx.accepted, rx.malformed, rx.overlong, rx.truncated)


class StreamTests(unittest.TestCase):
    def test_every_split_point(self):
        data = DEMO + b'bad\r\n' + DEMO + DEMO[:9]
        for i in range(len(data) + 1):
            self.assertEqual(run_capture([data[:i], b'', data[i:]]),
                             ([decode(DEMO)] * 2, (2, 1, 0, 1)))

    def test_fixed_seed_partitions(self):
        other = DEMO.replace(b'fn=0', b'fn=2')
        wire = (DEMO + b'X' * 150 + DEMO + other + b'\xff\r\n') * 3
        expected = ([decode(DEMO), decode(other)] * 3, (6, 3, 3, 0))
        for seed in range(16):
            rng = Random(seed)
            chunks, start = [], 0
            while start < len(wire):
                end = start + rng.randint(1, 200)
                chunks.append(wire[start:end])
                start = end
            self.assertEqual(run_capture(chunks), expected)

    def test_limit_includes_terminator(self):
        data = b'x' * 125 + b'\r\n' + b'x' * 126 + b'\r\n' + DEMO
        self.assertEqual(run_capture([data]), ([decode(DEMO)], (1, 1, 1, 0)))

    def test_memory_and_discard_until_newline(self):
        rx = TelemetryStream()
        rx.feed(b'X' * 127)
        self.assertEqual(rx.buffered, 127)
        rx.feed(b'X' * 100000)
        self.assertEqual(rx.buffered, 0)
        self.assertEqual(rx.feed(DEMO + DEMO), [decode(DEMO)])
        self.assertEqual(rx.overlong, 1)

    def test_finish_discards_once_and_allows_reuse(self):
        rx = TelemetryStream()
        for chunk in (DEMO[:-1], b'x' * 200):
            rx.feed(chunk)
            rx.finish()
            rx.finish()
        self.assertEqual((rx.overlong, rx.truncated), (1, 1))
        self.assertEqual(rx.feed(DEMO), [decode(DEMO)])

    def test_reject_bad_level_non_ascii_and_bare_lf(self):
        wire = DEMO.replace(b'lv=1', b'lv=2') + b'\xff\n' + DEMO[:-2] + b'\n' + DEMO
        self.assertEqual(run_capture([wire]), ([decode(DEMO)], (1, 3, 0, 0)))
