'''Offline decoder for the course project's #T lines. Read-only.'''
import re

LINE_LIMIT = 128  # Exclusive, including CRLF.
FIELDS = 't h s a d v p i b lv rs sc lk fn'.split()


# The firmware encodes lock and fan faults as 2, not as simple Boolean values.
LIMITS = dict(s=100, a=100, d=1, v=1, p=1, i=1, b=1, lv=2, rs=100,
              sc=10, lk=2, fn=2, h=100)


def decode(frame):
    if len(frame) >= LINE_LIMIT or not frame.endswith(b'\r\n'):
        raise ValueError('bad line length or terminator')
    fields = frame[:-2].decode('ascii').split(',')
    if fields[0] != '#T' or len(fields) != len(FIELDS) + 1:
        raise ValueError('expected a full telemetry record')
    record = {}
    for key, entry in zip(FIELDS, fields[1:]):
        name, _, value = entry.partition('=')
        if name != key:
            raise ValueError('missing or reordered field')
        if key in ('t', 'h'):
            if not re.fullmatch(r'[0-9]{1,3}\.[0-9]{1,3}', value):
                raise ValueError('invalid fixed-point field')
            record[key] = float(value)
        else:
            if not re.fullmatch(r'[0-9]{1,3}', value):
                raise ValueError('invalid integer field')
            record[key] = int(value)
    for key, maximum in LIMITS.items():
        if record[key] > maximum:
            raise ValueError(f'{key} outside protocol range 0..{maximum}')
    if record['lv'] != int(record['rs'] >= 35) + int(record['rs'] >= 65):
        raise ValueError('score and level disagree')
    return record


DEMO = b'#T,t=22.5,h=58.0,s=8,a=2,d=0,v=1,p=0,i=0,b=1,lv=1,rs=55,sc=6,lk=1,fn=0\r\n'

if __name__ == '__main__':
    print(decode(DEMO))
