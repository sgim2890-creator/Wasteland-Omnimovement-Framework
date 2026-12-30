"""Private E6 experiment, Steam 1.11.240. No animation files are distributed.

Start with the verified local E5g RaiderRoot graph. Never modify an original
graph, weapon graph, character file, shared animation variable or clip.
"""
import argparse
import hashlib
from pathlib import Path
import struct

if __package__:
    from .slide_overlay import PrivateSlide, fnv64, require
else:
    from slide_overlay import PrivateSlide, fnv64, require

INPUT = "7c95073df7bb51a1c36209018e5cbb4805cb0060306b5a461ba080bf57001f92"
GRAPH, STRINGS, ROOT = 74416, 83184, 1264
# WOF diagnostic inventory -> local 3P RaiderCharacter skeleton HKX tracks.
# These are NOT BSFlattenedBoneTree indices.
JOINTS = {2: 2, 3: 9, 4: 10, 6: 14, 7: 20, 8: 12}
CHANNELS = [(joint, bone, axis) for joint, bone in JOINTS.items() for axis in range(3)]
REALS = ("fWOF6Slot", "fWOF6Input", "fWOF6Latch")
GATES = tuple(f"bWOF6Use{i:02}" for i in range(1, len(CHANNELS)+1))


def expressions():
    # EvaluateExpression updates BEFORE twistAngle is used by modify().
    # Capture one evaluation's selector and angle; clear only the inbox.
    # On the next evaluation without a new input all gates close and the
    # latched angle returns to zero. No per-frame accumulation.
    return [
        f"{gate} = ( ( fWOF6Slot == {i} ) && !bAnimationDriven && !isReloading && !isJumping && !bWOF5SlideActive )"
        for i, gate in enumerate(GATES, 1)
    ] + ["fWOF6Latch = clamp( fWOF6Input, -10.0, 10.0 )",
         "fWOF6Input = 0.0", "fWOF6Slot = 0.0"]


def variables(p):
    values = p.refs[GRAPH+96][1]
    old = p.append_strings(STRINGS+48, REALS+GATES)
    n = len(old)
    require(n == p.num(GRAPH+40) == p.num(values+24) == 314, "Variable inventory")
    info = p.local[GRAPH+32]
    start = p.local[values+16]
    for name in ("bAnimationDriven", "isJumping", "isReloading", "bWOF5SlideActive", "Direction"):
        j = old.index(name)
        expected = bytes(4)+bytes((4 if name == "Direction" else 0, 0))
        require(p.z[info+6*j:info+6*j+6] == expected, "Missing donor "+name)
    p.array(GRAPH+32, p.z[info:info+6*n]+(bytes(4)+b"\x04\x00")*len(REALS)+bytes(6*len(GATES)), 6)
    p.array(values+16, p.z[start:start+4*n]+bytes(4*(len(REALS)+len(GATES))), 4)
    return n


def prepare_latch(p):
    require(p.text(2112+56) == "SpineTwistExpr" and p.refs[2112+88] == (2, 2256), "Expression path")
    modifier = p.checked_clone(2112, 128, "hkbEvaluateExpressionModifier", (56,), (88,))
    table = p.checked_clone(2256, 32, "hkbExpressionDataArray", (16,))
    p.string(modifier+56, "WOF6LatchAndExpire")
    p.refs[modifier+88] = (2, table)
    source = p.local[2256+16]
    require(p.z[source+8:source+24] == b"\xff"*8+bytes(8), "Not a variable expression")
    rows = expressions()
    items = p.array(table+16, p.z[source:source+24]*len(rows), 24)
    for i, expr in enumerate(rows):
        p.string(items+24*i, expr)
    return modifier


def twist(p, index, channel):
    joint, bone, axis = CHANNELS[channel]
    name = f"WOF6Local{joint}{'XYZ'[axis]}"
    require(p.text(2752+56) == "SpineTwistX" and p.refs[2752+16] == (2, 2928)
            and struct.unpack_from("<5fhhBBB", p.z, 2752+96) == (1, 0, 0, 0, 0, 9, 13, 0, 1, 1),
            "Unsupported twist donor")
    node = p.checked_clone(2752, 160, "hkbTwistModifier", (56,), (16,))
    p.string(node+56, name)
    vector = [0., 0., 0.]
    vector[axis] = 1.
    # Same start and end produces exactly one chain entry. Uniform, LOCAL,
    # additive. bind enable separately so an inactive channel does no work.
    struct.pack_into("<5fhhBBB", p.z, node+96, *vector, 0., 0., bone, bone, 0, 2, 1)
    p.z[node+80] = 0
    binding = p.checked_clone(2928, 48, "hkbVariableBindingSet", (16,))
    p.refs[node+16] = (2, binding)
    enable, angle = p.local[6128+16], p.local[2928+16]
    require(p.text(enable) == "enable" and p.num(6128+32) == 0 and
            p.text(angle) == "twistAngle" and p.num(2928+32) == 0xffffffff and
            all(p.z[q+32:q+40] == b"\xff"+bytes(7) for q in (enable, angle)), "Variable binding ABI")
    p.put(binding+32, 0)
    entry = p.array(binding+16, p.z[enable:enable+40]+p.z[angle:angle+40], 40)
    p.string(entry, "enable")
    p.string(entry+40, "twistAngle")
    p.put(entry+28, index+len(REALS)+channel)
    p.put(entry+68, index+2)
    return node


def root_members(p):
    require(p.text(96+56) == "RaiderRootBehavior.hkb" and p.refs[96+192] == (2, 560) and
            p.refs[p.local[560+208]] == (2, 944) and p.num(944+104) == 0 and
            p.text(944+96) == "RaiderRoot" and p.refs[944+88] == (2, 1088) and
            p.refs[1088+136] == (2, ROOT) and p.refs[1088+144] == (2, 17200) and
            p.text(ROOT+56) == "RaiderRoot_ML", "Unexpected root graph path")
    a = p.local[ROOT+88]
    children = [p.refs[a+8*i][1] for i in range(p.num(ROOT+96))]
    require(children[:4] == [1424, 5872, 6976, 10272], "Stock root modifiers")
    return children


def verify(raw):
    p = PrivateSlide(raw)
    children = root_members(p)
    n = p.num(STRINGS+56)
    words = p.refs[GRAPH+96][1]+16
    require(n == 314+len(REALS)+len(GATES) == p.num(GRAPH+40) == p.num(words+8), "Variable counts")
    names = [p.text(p.local[STRINGS+48]+i*8) for i in range(n)]
    require(tuple(names[314:]) == REALS+GATES and
            not any(p.z[p.local[words]+4*314:p.local[words]+4*n]), "Inactive defaults")
    require(len(children) == 5+len(CHANNELS), "Modifier count")
    table = p.refs[children[4]+88][1]
    require([p.text(p.local[table+16]+24*i) for i in range(p.num(table+24))] == expressions(),
            "Latch ordering")
    for i, node in enumerate(children[5:]):
        _, bone, axis = CHANNELS[i]
        vector = tuple(float(axis == j) for j in range(3))
        require(p.types[node] == p.types[2752] and p.z[node+80] == 0 and
                struct.unpack_from("<5fhhBBB", p.z, node+96) == (*vector, 0., 0., bone, bone, 0, 2, 1),
                "Not a disabled local additive single bone")
        binding = p.refs[node+16][1]
        a = p.local[binding+16]
        require(p.num(binding+24) == 2 and p.num(binding+32) == 0 and
                p.text(a) == "enable" and names[p.num(a+28)] == GATES[i] and
                p.text(a+40) == "twistAngle" and names[p.num(a+68)] == REALS[2], "Binding")
    return True


def build(raw: bytes) -> bytes:
    require(hashlib.sha256(raw).hexdigest() == INPUT, "Requires the exact private E5g root")
    p = PrivateSlide(raw)
    original = root_members(p)
    require(len(original) == 4, "Modified list")
    index = variables(p)
    additions = [prepare_latch(p)]+[twist(p, index, i) for i in range(len(CHANNELS))]
    prior = p.local[ROOT+88]
    slot = p.array(ROOT+88, bytes(8*(len(original)+len(additions))), 8)
    for i in range(len(original)):
        p.refs[slot+8*i] = p.refs.pop(prior+8*i)
    for i, target in enumerate(additions, len(original)):
        p.refs[slot+8*i] = (2, target)
    result = p.save()
    verify(result)
    return result
