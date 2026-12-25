"""Offline example with synthetic inputs."""
from cabinet.telemetry import DEMO, describe
from cabinet.stream import TelemetryStream


def main():
    telemetry = TelemetryStream()
    telemetry.feed(b'broken\r\n' + DEMO[:12])
    record, = telemetry.feed(DEMO[12:])
    telemetry.finish()
    print(f'模拟串口分两次读取，跳过坏行 {telemetry.malformed} 条，恢复 {telemetry.accepted} 条。')
    print(describe(record))
    # The primary factor can stay "smoke" even when another flag raises the score.
    combined = (b'#T,t=20.0,h=50.0,s=100,a=0,d=1,v=0,p=0,i=1,b=1,'
                b'lv=2,rs=90,sc=3,lk=0,fn=0\r\n')
    print('再看烟雾和闯入同时出现的记录。')
    print(describe(telemetry.feed(combined)[0]))
    telemetry.finish()


if __name__ == "__main__":
    main()
