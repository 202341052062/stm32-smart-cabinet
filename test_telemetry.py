"""作品集整理阶段新增。拒绝损坏的遥测与错误的对照输出。"""
import unittest
import json
from pathlib import Path
from cabinet.telemetry import decode, DEMO, describe
from cabinet.check_fixture import check, check_monitor, check_row, CASES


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

    def test_open_door_is_not_intrusion(self):
        wire = (b'#T,t=20.0,h=50.0,s=0,a=0,d=1,v=0,p=0,i=0,b=0,'
                b'lv=0,rs=18,sc=10,lk=0,fn=0\r\n')
        case = next(x for x in CASES if x.name == 'authorized')
        ref = b'authorized 18 0 10 0 0'
        check_row(wire, ref, case)
        self.assertIn('柜门开｜闯入标志 无', describe(decode(wire)))
        with self.assertRaises(ValueError):
            check_row(wire.replace(b'i=0', b'i=1'), ref, case)

    def test_tied_source_does_not_hide_intrusion(self):
        wire = (b'#T,t=20.0,h=50.0,s=100,a=0,d=1,v=0,p=0,i=1,b=1,'
                b'lv=2,rs=90,sc=3,lk=0,fn=0\r\n')
        case = next(x for x in CASES if x.name == 'combined')
        ref = b'combined 90 2 3 0 0'
        check_row(wire, ref, case)
        text = describe(decode(wire))
        self.assertIn('主因 烟雾', text)
        self.assertIn('闯入标志 有', text)
        with self.assertRaises(ValueError):
            check_row(wire.replace(b'b=1', b'b=0'), ref, case)

    def test_actuator_faults_are_distinct(self):
        text = describe(decode(DEMO.replace(b'lk=1,fn=0', b'lk=2,fn=2')))
        self.assertIn('门锁故障｜风扇故障', text)

    def test_sensor_format(self):
        for old, new in ((b't=22.5', b't=22.55'), (b't=22.5', b't=256.0'),
                         (b'h=58.0', b'h=58.00'), (b'h=58.0', b'h=100.1')):
            with self.subTest(new=new), self.assertRaises(ValueError):
                decode(DEMO.replace(old, new))
        self.assertEqual(decode(DEMO.replace(b'h=58.0', b'h=100.0'))['h'], 100)

    def test_monitor_rejects_stale_or_reordered_records(self):
        page = (Path(__file__).parent / 'cabinet/monitor.html').read_text(encoding='utf-8')
        rows = json.loads(page.split('id="samples">')[1].split('</script>')[0])
        lines = [row['wire'].encode('ascii') for row in rows]
        check_monitor(page, lines)
        self.assertRaises(ValueError, check_monitor, page, lines[::-1])
        self.assertRaises(ValueError, check_monitor, page.replace('rs=55', 'rs=54'), lines)
        self.assertRaises(ValueError, check_monitor, '', lines)
