import unittest
from cabinet.telemetry import DEMO, decode


class ProjectTests(unittest.TestCase):
    def test_telemetry(self):
        self.assertEqual(decode(DEMO)['rs'], 55)
        for bad in (DEMO[:-1], DEMO.replace(b'lv=1', b'lv=0'),
                    DEMO.replace(b'sc=6', b'sc=11'), DEMO.replace(b'fn=', b'lk=')):
            self.assertRaises(ValueError, decode, bad)

    def test_levels(self):
        for score, level in [(34,0), (35,1), (64,1), (65,2), (100,2)]:
            pair = f'lv={level},rs={score}'.encode()
            self.assertEqual(decode(DEMO.replace(b'lv=1,rs=55', pair))['lv'], level)

    def test_telemetry_flags(self):
        for field, value in [(b'd=0',b'd=2'),(b'a=2',b'a=101'),(b's=8',b's=200'),
                             (b'fn=0',b'fn=3'), (b'h=58.0',b'h=101.0')]:
            self.assertRaises(ValueError, decode, DEMO.replace(field, value))
        self.assertEqual(decode(DEMO.replace(b'lk=1',b'lk=2'))['lk'],2)
