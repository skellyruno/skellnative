"""Normalize the actual generated factory metadata against its prompt contract."""
import json
from pathlib import Path
import re
import sys
from normalize_moduleinfo import PRODUCT_CLASSES,normalize_build
def main():
    root,contract=map(Path,sys.argv[1:])
    m=json.loads((contract/'manifest.json').read_text())
    name=(contract/'product.txt').read_text()
    ids=(m['processor_fuid'],m['controller_fuid'])
    if not re.fullmatch(r'Skell Forge [A-F0-9]{12} DEV',name) or len(set(ids))!=2 or any(not re.fullmatch('[A-F0-9]{32}',x) for x in ids):
        raise ValueError('Invalid generated class contract')
    if name in PRODUCT_CLASSES:raise ValueError('Reserved name')
    PRODUCT_CLASSES[name]=frozenset(ids)
    normalize_build(root,name)
if __name__=='__main__':main()
