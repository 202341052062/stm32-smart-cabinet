"""Offline example with synthetic inputs."""
from cabinet.telemetry import DEMO
from cabinet.stream import TelemetryStream


def main():
    telemetry = TelemetryStream()
    telemetry.feed(b'broken\r\n' + DEMO[:12])
    record, = telemetry.feed(DEMO[12:])
    telemetry.finish()
    print('Cabinet | malformed:', telemetry.malformed, '| recovered:', telemetry.accepted)
    print('Cabinet | score:', record['rs'], '| level:', record['lv'], '| source:', record['sc'])


if __name__ == "__main__":
    main()
