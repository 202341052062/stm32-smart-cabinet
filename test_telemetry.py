"""作品集整理阶段新增。拒绝损坏的遥测与错误的对照输出。"""
import unittest
from cabinet.telemetry import decode, DEMO
from cabinet.check_fixture import check, check_row, CASES


class WireTests(unittest.TestCase):
    def test_enums(self):
        for old, new in [(b'lv=1', b'lv=3'), (b'sc=6', b'sc=11'), (b'fn=0', b'fn=3'),
                         (b'd=0', b'd=2'), (b'lk=1', b'lk=3'), (b'rs=55', b'rs=65')]:
            with self.subTest(new=new), self.assertRaises(ValueError):
                decode(DEMO.replace(old, new))

    def test_missing_or_cut(self):
        for wire in [DEMO.replace(b',p=0', b''), DEMO[:-2]+b'\n', DEMO[:-6]+b'\r\n']:
            with self.assertRaises(ValueError):
                decode(wire)
        for end in range(len(DEMO)):
            with self.assertRaises(ValueError):
                decode(DEMO[:end])

    def test_corrupted_reference(self):
        wire = (b'#T,t=20.0,h=50.0,s=0,a=0,d=0,v=0,p=0,i=0,b=0,'
                b'lv=0,rs=0,sc=0,lk=0,fn=0\r\n')
        ref = b'normal 0 0 0 0 0'
        check_row(wire, ref, CASES[0])
        with self.assertRaises(ValueError):
            check_row(wire, b'normal 0 0 1 0 0', CASES[0])
        with self.assertRaises(ValueError):
            check_row(wire.replace(b'sc=0', b'sc=1'), ref, CASES[0])
        with self.assertRaises(ValueError):
            check(wire, ref)
