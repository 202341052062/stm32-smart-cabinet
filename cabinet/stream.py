"""Offline UART replay. Feed arbitrary bytes and keep at most 127 per line."""
from .telemetry import decode, LINE_LIMIT


class TelemetryStream:
    """Recover at LF after malformed or overlong lines, never within one line."""

    def __init__(self):
        self._pending = bytearray()
        self._discard = False
        self.accepted = self.malformed = self.overlong = self.truncated = 0

    @property
    def buffered(self):
        return len(self._pending)

    def feed(self, chunk: bytes) -> list[dict]:
        records = []
        for byte in chunk:
            if not self._discard:
                if len(self._pending) == LINE_LIMIT - 1:
                    self.overlong += 1
                    self._pending.clear()
                    self._discard = True
                else:
                    self._pending.append(byte)
            if byte != 10:
                continue
            if not self._discard:
                try:
                    record = decode(bytes(self._pending))
                except ValueError:  # Includes UnicodeDecodeError for non-ASCII input.
                    self.malformed += 1
                else:
                    records.append(record)
                    self.accepted += 1
            self._pending.clear()
            self._discard = False
        return records

    def finish(self):
        """End one capture. Counters persist if the instance is reused."""
        if self._pending:
            self.truncated += 1
        self._pending.clear()
        self._discard = False
