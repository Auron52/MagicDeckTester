import re,sys
from pathlib import Path
s=(Path(__file__).parent/'registration.log').read_text()
m=re.search(r'unskipped test cases passing the current filters: (\d+)',s)
assert m and int(m.group(1))==10,s
