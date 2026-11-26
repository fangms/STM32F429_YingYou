"""独立读取原表转录数据，用有理数生成所有12位ADC的期望结果。"""
from bisect import bisect_left
from fractions import Fraction
from pathlib import Path
import csv
import sys

reference, output = map(Path, sys.argv[1:])
with reference.open(encoding='utf-8', newline='') as stream:
    rows = [(int(row['adc']), int(row['temperature10'])) for row in csv.DictReader(stream)]
assert len(rows) == 28
assert all(a[0] > b[0] and a[1] < b[1] for a,b in zip(rows,rows[1:]))
mapping = dict(rows)
codes = sorted(mapping)
with output.open('w', encoding='utf-8', newline='') as stream:
    for raw in range(4096):
        condition, temperature = 0, 0
        if raw <= 4:
            condition = 1
        elif raw >= 4091:
            condition = 2
        elif raw < codes[0] or raw > codes[-1]:
            condition = 3
        elif raw in mapping:
            temperature = mapping[raw]
        else:
            index = bisect_left(codes, raw)
            lo, hi = codes[index-1:index+1]
            exact = Fraction(mapping[lo]*(hi-raw) + mapping[hi]*(raw-lo), hi-lo)
            magnitude = abs(exact)
            nearest = (magnitude + Fraction(1,2)).__floor__()
            temperature = nearest if exact >= 0 else -nearest
        stream.write(f'{raw},{condition},{temperature}\n')
print('PASS reference: 28 source knots, exact rational oracle for all 4096 ADC codes')
