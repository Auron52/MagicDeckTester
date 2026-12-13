import re
from pathlib import Path
for name,expected in [('registration.log',63),('isolated-registration.log',49)]:
 s=(Path(__file__).parent/name).read_text()
 m=re.search(r'unskipped test cases passing the current filters: (\d+)',s)
 assert m and int(m.group(1))==expected,(name,s)
