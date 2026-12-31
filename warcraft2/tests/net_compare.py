# compare the checkpoints which the computers of a match have printed, usage: net_compare.py file...
import re, sys
logs = [dict(re.findall(r'^tick (\d+) (.*)$', open(name, errors='replace').read(), re.M)) for name in sys.argv[1:]]
bad = 0
for tick in sorted(set().union(*logs), key=int):
    if len({log[tick] for log in logs if tick in log}) > 1:
        bad += 1
        print('MISMATCH', tick)
print('checkpoints', [len(log) for log in logs], 'mismatches', bad)
sys.exit(bad > 0 or min(map(len, logs)) < 5)
