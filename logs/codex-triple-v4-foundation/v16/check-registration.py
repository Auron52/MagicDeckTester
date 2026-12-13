from pathlib import Path
import re
s=Path(__file__).with_name('registration.log').read_text()
print(s)
assert re.search(r'test cases passing the current filters:\s*1(?:\s|$)',s), 'new fixture absent from executable'
