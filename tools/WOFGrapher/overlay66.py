"""Local-only E6.6 graph. Change only the 18 verified numerical clamps."""
from __future__ import annotations
if __package__:
    from . import bone_overlay62 as graph, overlay65
else:
    import bone_overlay62 as graph, overlay65
CAP = {2: 8.5, 3: 13.0, 4: 11.0, 6: 4.5, 7: 4.5, 8: 4.0}
BASE_SHA = '812d63a0dffde8f40ff1a5d8b9ccb51e9672fec25aa4b885fd818f7bbf95c72d'


def generate(raw):
    graph.require(graph.sha(raw) == BASE_SHA, 'Requires verified WOF E6.5 local graph')
    graph.verify(raw, overlay65.CAP)
    result = raw
    changed = 0
    for original, updated in zip(graph.program(overlay65.CAP), graph.program(CAP), strict=True):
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
