# Read-only: per-file average bias (DataInfo.hvValues1) + Test events (RankingInfo) from InfluxDB TDFiles -> per-night bias census.
import re, sys, collections
from influxdb import InfluxDBClient
# the lab machine's InfluxDB query script (it holds the database password): 2nd argument, or XT_DBQUERY (crosstalkSuppresion/paths.sh)
import os
dbq = sys.argv[2] if len(sys.argv) > 2 else os.environ.get('XT_DBQUERY', '')
if not dbq: sys.exit('usage: hvcensus.py <out.txt> [dbQuery.py] - or export XT_DBQUERY (paths.sh); lab machine only (InfluxDB on localhost)')
src = open(dbq).read()
pw = re.search(r"password = '([^']*)'", src).group(1)
c = InfluxDBClient(host='localhost', port=8086, username='admin', password=pw); c.switch_database('TDFiles')
hv = {}
for p in c.query('SELECT "hvValues1","Filename" FROM "DataInfo"').get_points():
    hv[p['Filename']] = p['hvValues1']
tev = {}
for p in c.query('SELECT "Filename","OpMode","Test Events" FROM "RankingInfo"').get_points():
    tev[p['Filename']] = (p['OpMode'], p['Test Events'])
out = open(sys.argv[1], 'w')
out.write('# night file hvValues1 OpMode TestEvents  (InfluxDB TDFiles DataInfo + RankingInfo, read-only)\n')
for f, v in hv.items():
    m = re.search(r'(\d{4}-\d{2}-\d{2}|\d{8})', f)
    if not m: continue
    night = int(m.group(1).replace('-', ''))
    if night < 20241001: continue
    op, te = tev.get(f, (None, None))
    out.write(f'{night} {f} {v} {op} {te}\n')
print('files', len(hv), 'ranking rows', len(tev))
