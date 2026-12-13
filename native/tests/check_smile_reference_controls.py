"""Pin the native Smile declaration to the actual JUCE source controls.

Source-level parity only: not binary host automation identity qualification.
"""
import re
import shlex
import sys
from pathlib import Path
src=(Path(sys.argv[1])/"Source/PluginProcessor.cpp").read_text(encoding="utf-8")
rows=[shlex.split(line) for line in Path(sys.argv[2]).read_text(encoding="utf-8").splitlines() if line.strip()]
assert rows[0]==["skelly","talk","1","native"]
by_key={r[1]:r for r in rows[1:]}
assert set(by_key)=={"intensity","preset","mix","sync","corruption"}
for key,low,high,step,default in (("intensity",0,110,.01,0),("mix",0,1,.001,1),("corruption",0,1,.001,0)):
    m=re.search(r'ParameterID\s*\{\s*"'+key+r'",\s*1\s*\},\s*"([^"]+)",\s*NormalisableRange<float>\s*\(\s*([\d.]+)f,\s*([\d.]+)f,\s*([\d.]+)f\s*\),\s*([\d.]+)f',src)
    assert m and tuple(map(float,m.groups()[1:]))==(low,high,step,default),key
    r=by_key[key]
    assert r[0]=="dial" and r[3]==m[1] and float(r[r.index("from")+1])==low and float(r[r.index("to")+1])==high
    assert float(r[r.index("wake")+1])==default
    assert int(r[r.index("steps")+1])==round((high-low)/step)
m=re.search(r'ParameterID\s*\{\s*"preset",\s*1\s*\},\s*"Preset",\s*StringArray\s*\{([^}]+)\},\s*0',src)
assert m
labels=re.findall(r'"([^"]+)"',m[1])
r=by_key["preset"]
assert r[r.index("options")+1:]==labels and r[r.index("wake")+1]==labels[0] and len(labels)==16
assert re.search(r'ParameterID\s*\{\s*"sync",\s*1\s*\},\s*"Tempo Sync",\s*true',src)
assert by_key["sync"][by_key["sync"].index("wake")+1]=="on"
for k,r in by_key.items():
    h=0
    for ch in k: h=(31*h+ord(ch))&0xffffffff
    assert int(r[r.index("seal")+1])==(h&0x7fffffff),k
print("PASS: 5 Smile source parameter contracts, 16 choice labels, defaults, intervals and provisional IDs")
