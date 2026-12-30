"""Build the player-only E6.2 graph from the verified private E5h installation.

Never package or redistribute this result. Default operation is read-only.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import zlib

if __package__:
    from . import bone_overlay as old
else:
    import bone_overlay as old

require = old.require
BEHAVIOR = "Meshes/Actors/Character/Behaviors/"
ROOT_GRAPH = BEHAVIOR+"RaiderRootBehavior.hkx"
PREVIOUS = {
    ROOT_GRAPH: "eb8537af45b8981409b0df88de26942687b86dfe10bfebcf5bb8b34fa35d6131",
    BEHAVIOR+"WeaponBehavior.hkx": "545e4ed9cb46f7b9f52841ba9cda3e66ca119e37fff33dc73ed0c4c7e0b19383",
    "F4SE/Plugins/MWB/WOF5Slide.json": "c74c81f7bca153683ad9d178c4b7d3f01a645fa99245127eff56b668500e80c2",
}
STAGE = {2: 2, 3: 2, 4: 3, 6: 5, 7: 5, 8: 4}
CAP = {2: 2.5, 3: 3.0, 4: 2.5, 6: 1.5, 7: 1.5, 8: 1.5}
INPUT = tuple(f"fWOF62In{n:02}" for n in range(1, 19))
LATCH = tuple(f"fWOF62Out{n:02}" for n in range(1, 19))
GATE = tuple(f"bWOF62Use{i}" for i in old.JOINTS)
ADDED = INPUT + LATCH + GATE
BASE = 314 + len(old.REALS) + len(old.GATES)


def sha(blob):
    return hashlib.sha256(blob).hexdigest()


def skeleton(archive, *, inspect_verified=None):
    """Check the actual local HKX track and parent names independently of Ni indices."""
    with archive.open("rb") as f:
        magic, version, kind, n, index = struct.unpack("<4sI4sIQ", f.read(24))
        require((magic, version, kind) == (b"BTDX", 1, b"GNRL") and 0<n<2_000_000, "Unsupported BA2")
        f.seek(index)
        for k in range(n):
            length, = struct.unpack("<H", f.read(2))
            if f.read(length).lower().replace(b"\\",b"/")==b"meshes/actors/character/characterassets/skeleton.hkx":
                break
        else:
            raise ValueError("Missing 3P skeleton")
        f.seek(24+36*k+16)
        offset, packed, size = struct.unpack("<QII", f.read(16))
        require(size==43296 and packed<=2*size, "Unknown skeleton size")
        f.seek(offset)
        blob = f.read(packed or size)
        if packed:
            blob = zlib.decompressobj().decompress(blob, size+1)
    require(sha(blob)=="c6f795a7615cfa6d9d1e3a70b886306d96d5bbfb9c5eda778e84f1424edd7ea5",
            "Unknown 3P skeleton, cannot assume equivalent HKX tracks")
    sk = old.PrivateSlide(blob)
    require(sk.num(560)==95, "Unexpected track count")
    names = [sk.text(sk.local[552]+16*i) for i in range(95)]
    parent = struct.unpack_from("<95h",sk.z,sk.local[536])
    verified = {}
    for j, a, b, c in [(2,"COM","Pelvis","LLeg_Thigh"), (3,"COM","Spine1","Spine2"),
                        (4,"Spine1","Spine2","Chest"), (6,"Chest","LArm_Collarbone","LArm_UpperArm"),
                        (7,"Chest","RArm_Collarbone","RArm_UpperArm"), (8,"Chest","Neck","Head")]:
        i = old.JOINTS[j]
        require(names.count(b)==1 and names[i]==b and names[parent[i]]==a and
                parent[names.index(c)]==i, "Unexpected skeleton edge at "+b)
        verified[j] = (i,a,b,c)
    if inspect_verified is not None:
        inspect_verified(sk, parent, verified)
    return verified


def program(limits=None):
    # One expression modifier processes both command families. Existing
    # single slots 1..18 and batch selectors 102..105 cannot overlap.
    # All inboxes expire at the end of one update. No new shared variables.
    single = old.expressions()
    rows = single[:-1]
    for i, joint in enumerate(old.JOINTS):
        selected = " || ".join(f"( fWOF6Slot == {100+s} )" for s in range(STAGE[joint],6))
        rows.append(f"{GATE[i]} = ( ( {selected} ) && !bAnimationDriven && !isReloading && !isJumping && !bWOF5SlideActive )")
    for i,(joint,_,_) in enumerate(old.CHANNELS):
        cap = (limits or CAP)[joint]
        # Keep the verified expression byte count for two-digit E6.6 limits.
        pad = "" if cap >= 10 else " "
        rows.append(f"{LATCH[i]} = clamp({pad}{INPUT[i]}, -{cap}, {cap}{pad})")
    rows.extend(f"{key} = 0.0" for key in INPUT)
    return rows+[single[-1]]


def verify(blob, limits=None):
    p = old.PrivateSlide(blob)
    children = old.root_members(p)
    n = p.num(old.STRINGS+56)
    data = p.refs[old.GRAPH+96][1]+16
    require(n==BASE+len(ADDED)==p.num(old.GRAPH+40)==p.num(data+8), "Inventory")
    names = [p.text(p.local[old.STRINGS+48]+8*i) for i in range(n)]
    require(tuple(names[314:])==old.REALS+old.GATES+ADDED and
            not any(p.z[p.local[data]+314*4:p.local[data]+n*4]), "Inboxes must start inactive")
    types = p.local[old.GRAPH+32]
    require(p.z[types+BASE*6:types+n*6]==(bytes(4)+b"\x04\x00")*36+bytes(36), "Variable types")
    require(len(children)==41 and len(set(children))==41, "Modifier order or alias")
    table = p.refs[children[4]+88][1]
    require([p.text(p.local[table+16]+24*i) for i in range(p.num(table+24))]==program(limits),
            "Expiry and stage ordering")
    for k,node in enumerate(children[5:]):
        i = k%18
        joint,bone,axis = old.CHANNELS[i]
        vec = tuple(float(t==axis) for t in range(3))
        require(p.types[node]==p.types[2752] and not p.z[node+80] and
                struct.unpack_from("<5fhhBBB",p.z,node+96)==(*vec,0.,0.,bone,bone,0,2,1),
                "Expected disabled, local, additive twist")
        binding = p.refs[node+16][1]
        a = p.local[binding+16]
        gate, angle = (old.GATES[i],old.REALS[2]) if k<18 else (GATE[i//3],LATCH[i])
        require(p.num(binding+24)==2 and p.num(binding+32)==0 and p.text(a)=="enable" and
                p.text(a+40)=="twistAngle" and p.num(a+28)==names.index(gate) and
                p.num(a+68)==names.index(angle), "Misrouted control channel")
    return True


def build(raw):
    require(sha(raw)==PREVIOUS[ROOT_GRAPH], "Expected the original private E5h graph")
    old.verify(raw)
    p = old.PrivateSlide(raw)
    before = old.root_members(p)
    values = p.refs[old.GRAPH+96][1]+16
    names = p.append_strings(old.STRINGS+48,ADDED)
    require(len(names)==BASE==p.num(old.GRAPH+40)==p.num(values+8), "Existing ABI")
    info = p.local[old.GRAPH+32]
    start = p.local[values]
    p.array(old.GRAPH+32, p.z[info:info+BASE*6]+(bytes(4)+b"\x04\x00")*36+bytes(36),6)
    p.array(values, p.z[start:start+4*BASE]+bytes(4*len(ADDED)),4)
    table = p.refs[before[4]+88][1]
    src = p.local[table+16]
    rows = program()
    require(p.num(table+24)==len(old.expressions()), "Expected E5h expressions")
    for k in range(len(old.expressions())):
        p.local.pop(src+24*k)
    dst = p.array(table+16,p.z[src:src+24]*len(rows),24)
    for k,expr in enumerate(rows):
        p.string(dst+24*k,expr)
    # Append structurally independent local twists. Single-axis trial still
    # uses the exact E5h nodes. Each batch joint evaluates X then Y then Z.
    children = before.copy()
    for i,(joint,_,axis) in enumerate(old.CHANNELS):
        node = old.twist(p,314,i)
        p.string(node+56,f"WOF62Local{joint}{'XYZ'[axis]}")
        a = p.local[p.refs[node+16][1]+16]
        p.put(a+28,BASE+36+i//3)
        p.put(a+68,BASE+18+i)
        children.append(node)
    prior = p.local[old.ROOT+88]
    slot = p.array(old.ROOT+88,bytes(8*len(children)),8)
    for k,target in enumerate(children):
        if k<len(before):
            p.refs.pop(prior+8*k)
        p.refs[slot+8*k] = (2,target)
    result = p.save()
    verify(result)
    return result
