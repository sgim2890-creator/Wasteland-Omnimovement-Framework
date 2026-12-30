"""Local-only E6.5 graph. Change only the 18 verified numerical clamps."""
from __future__ import annotations
if __package__:
    from . import bone_overlay62 as graph
else:
    import bone_overlay62 as graph
CAP = {2: 3.5, 3: 6.0, 4: 5.0, 6: 1.8, 7: 1.8, 8: 2.5}
BASE_SHA = '06c40261e42b41b7de48c2f53c58131196ac1f1d1b23ec570378cada9573ac94'


def generate(raw):
    graph.require(graph.sha(raw) == BASE_SHA, 'Requires verified WOF E6.2 local graph')
    graph.verify(raw)
    result = raw
    changed = 0
    for original, updated in zip(graph.program(), graph.program(CAP), strict=True):
        if original == updated:
            continue
        src, dst = original.encode(), updated.encode()
        graph.require(len(src)==len(dst) and raw.count(src)==1 and not raw.count(dst), 'Ambiguous expression')
        result = result.replace(src, dst, 1)
        changed += 1
    graph.require(changed==18 and len(raw)==len(result),'Incomplete graph')
    graph.verify(result, CAP)
    return result


def fnv(data):
    value=14695981039346656037
    for b in data:
        value=((value ^ b)*1099511628211) & ((1<<64)-1)
    return value
