#!/usr/bin/env python3
"""Check an exact-source, clean PGO binary for the K8 audit."""

import json
import subprocess
import sys

binary, expected_tree = sys.argv[1:]
result = subprocess.run([binary, '--version'], check=True, text=True, capture_output=True, timeout=15)
versions = [json.loads(line) for line in (result.stdout + '\n' + result.stderr).splitlines()
            if line.startswith('{"build_mode"')]
assert len(versions) == 1, f'expected one version JSON row, found {len(versions)}'
version = versions[0]
# The PGO tree is a single-config Release build; its SRC_TREE stamp and the
# runner's PGO output path establish the optimization mode before this copy.
assert version['build_mode'] == 'Release', version
assert version['src_tree'] == expected_tree, version
assert version['src_dirty'] is False, version
print(json.dumps(version, sort_keys=True))
