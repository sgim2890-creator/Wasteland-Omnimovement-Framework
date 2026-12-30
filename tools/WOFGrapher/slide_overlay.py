"""Build the private E5e graph set and player-only MWB animation rule.

Dry run unless --output points at a new directory. The result is private,
untested in game, and must not be packaged with or distributed as WOF.
"""
import argparse
import json
from pathlib import Path
import struct

if __package__:
    from . import pose_overlay as pose
else:
    import pose_overlay as pose

require = pose.require
EVENTS = ("WOF5SlideOn", "WOF5SlideOff")
ACTIVE = "bWOF5SlideActive"
GAIN = "fWOF5EntryWeight"
FADE = "fWOF5EntryFade"
RATE = "fWOF5LegsRate"
ALARM = "fWOF5LowerTimeout"
RELEASE = "fWOF5LowerRelease"
OFF_SECONDS = 1.65
SLIDE = Path("Meshes/Actors/Character/Animations/ZKFluidMovement/Slide.hkx")
SLOT = "WPNJumpInPlaceFall"
CLIP = f"Animations\\{SLOT}.hkt"
RULE = Path("F4SE/Plugins/MWB/WOF5Slide.json")


def slide_rule():
    # A preloaded third-person slot, isolated to the private layer. The
    # marker can become visible one update after activation, so re-evaluate.
    rule = {"replace": SLOT, "with": SLIDE.relative_to("Meshes").as_posix(),
            "when": {"actorGraph": {"player": {"thirdPerson": True}},
                     "isJumping": False, "isSwimming": False,
                     "graphVariables": [{"name": ACTIVE, "type": "bool", "isTrue": True}]},
            "recheckWhilePlaying": True, "blendSeconds": 0.04}
    return (json.dumps({"entries": [{"animationReplacements": [rule]}]}, indent=2)+"\n").encode("ascii")

ASSET_HASH = "2ea316b0280acbb69773f0de1607f2d6c549e7d2e45303821d5b99847fb50938"
E45A = {
    "WeaponBehavior.hkx": "524d086ce43d0c306a1a92ecbd67836d54134bc2b4f1a857e23291ec3f678a3a",
    "RaiderRootBehavior.hkx": "5b010155f8f1d47adfc017fda26f59b00138449ad94068668b524b8d29e71adb",
}
# The installed 95-track Slide clip carries lowering on COM (1). Pelvis
# (2) rotates but has no translation. Root (0) stays on the reference
# generator, separately from the child world-from-model motion weight.
LEGS = frozenset((1, 2, 3, 4, 5, 6, 7, 8, 46, 47))


def fnv64(data):
    value = 14695981039346656037
    for x in data:
        value = ((value ^ x) * 1099511628211) & 0xffffffffffffffff
    return value


class PrivateSlide(pose.Pack):
    def checked_clone(self, src, size, kind, local=(), refs=()):
        sec, index = self.types[src]
        classes = struct.unpack_from("<I", self.prefix, self.header-128)[0]
        name = self.prefix[classes+index:self.prefix.index(0, classes+index)].decode("ascii")
        require(sec == 0 and name == kind and not any(src < k < src+size for k in self.types),
                "Invalid donor type or extent")
        for tab, keys in ((self.local, local), (self.refs, refs)):
            require(sorted(k-src for k in tab if src <= k < src+size) == list(keys),
                    "Unexpected donor references")
        return self.obj(src, size)

    def append_strings(self, slot, extra):
        n = self.num(slot+8)
        start = self.local[slot]
        old = [self.text(start+8*i) for i in range(n)]
        require(not set(old).intersection(extra), "Duplicate slide symbol")
        dest = self.array(slot, bytes(8*(n+len(extra))), 8)
        for i in range(n):
            self.local[dest+8*i] = self.local.pop(start+8*i)
        for i, text in enumerate(extra, n):
            self.string(dest+8*i, text)
        return old

    def symbols(self, graph, strings):
        events = self.append_strings(strings+16, EVENTS)
        n = len(events)
        require(n == self.num(graph+72) and events[-2:] == list(pose.EVENTS), "Event table")
        src = self.local[graph+64]
        self.array(graph+64, self.z[src:src+n*4]+bytes(8), 4)
        names = self.append_strings(strings+48, (ACTIVE,))
        k = len(names)
        words = self.refs[graph+96][1]+16
        require(k == self.num(graph+40) == self.num(words+8), "Variable tables")
        # Copy the ABI for an initially false boolean. No alias to bAnimationDriven.
        j = names.index("bAnimationDriven")
        for slot, stride in ((graph+32, 6), (words, 4)):
            p = self.local[slot]
            require(self.z[p+stride*j:p+stride*(j+1)] == bytes(stride), "Boolean donor")
            self.array(slot, self.z[p:p+stride*k]+bytes(stride), stride)
        # Root and weapon share private REALs by name, never a gameplay variable.
        for name, default in ((GAIN, 1.), (FADE, .12), (RATE, 1.),
                              (ALARM, OFF_SECONDS), (RELEASE, .16)):
            index = self.add_turn_scalar(graph, strings, name)
            struct.pack_into("<f", self.z, self.local[words]+4*index, default)
        return n, k

    def entry_bindings(self, active):
        # In this build hkbLayer exposes weight at 56 and fadeInDuration at 72.
        # These bind to the layer, not the child and not the whole generator.
        b = self.checked_clone(528528, 48, "hkbVariableBindingSet", (16,))
        mask = self.local[528528+16]
        real = self.local[61312+16]
        require(self.text(mask) == "boneWeights" and self.num(mask+28) == 7 and
                self.z[mask+33] == 1 and self.text(real) == "fBlendParameter" and
                self.z[real+33] == 0, "Unknown binding template")
        entry = self.array(b+16, self.z[mask:mask+40]+self.z[real:real+40]*3, 40)
        for i, (name, index) in enumerate((("boneWeights", 6), ("weight", active+1),
                                           ("fadeInDuration", active+2), ("fadeOutDuration", active+5))):
            self.string(entry+i*40, name)
            self.put(entry+i*40+28, index)
        return b

    def private_real(self, member, index):
        b = self.checked_clone(61312, 48, "hkbVariableBindingSet", (16,))
        old = self.local[61312+16]
        require(self.num(61312+24)==1 and self.text(old)=="fBlendParameter" and
                self.z[old+33]==0, "REAL binding donor")
        row = self.array(b+16, self.z[old:old+40], 40)
        self.string(row, member)
        self.put(row+28, index)
        return b

    def binding(self, donor, member, original, index, prop=False):
        b = self.checked_clone(donor, 48, "hkbVariableBindingSet", (16,))
        old = self.local[donor+16]
        require(self.num(donor+24) == 1 and self.text(old) == member and
                self.num(old+28) == original and self.z[old+33] == int(prop), "Binding donor")
        entry = self.array(b+16, self.z[old:old+40], 40)
        self.string(entry, member)
        self.put(entry+28, index)
        return b

    def no_motion_clip(self, active):
        # A once-only weapon slot with no trigger list, state transition,
        # binding or jump event. Its original graph node is left intact.
        src = 518336
        clip = self.checked_clone(src, 352, "hkbClipGenerator", (56, 144))
        require(self.text(src+56) == SLOT and self.text(src+144) == CLIP and
                struct.unpack_from("<f", self.z, clip+176) == (1.,) and
                self.z[clip+188:clip+192] == b"\xff\xff\0\0", "Clip playback donor")
        self.string(clip+56, "WOF5Legs")
        self.string(clip+144, CLIP)
        # Only this cloned leg generator follows the session duration.
        self.refs[clip+16] = (2, self.private_real("playbackSpeed", active+3))
        neutral = self.checked_clone(505792, 144, "hkbReferencePoseGenerator", (56,))
        self.string(neutral+56, "WOF5NeutralMotion")
        blend = self.checked_clone(533616, 224, "hkbBlenderGenerator", (56, 160))
        self.string(blend+56, "WOF5LegsBlend")
        slots = self.array(blend+160, bytes(16), 8)
        # Same BlenderGeneratorChild pair as the working E4 overlay.
        # ZK centre of mass and legs. World-from-model stays on a stationary
        # reference generator. The outer LowerBodyOnly layer excludes arms.
        for i, (src, child_gen) in enumerate(((533888, clip), (534080, neutral))):
            child = self.checked_clone(src, 80, "hkbBlenderGeneratorChild", (), (16, 48))
            require(struct.unpack_from("<ff", self.z, child+64) == (1., float(i)), "Motion weight")
            mask = self.checked_clone(271920, 64, "hkbBoneWeightArray", (48,))
            weights = [float((bone in LEGS) != bool(i)) for bone in range(95)]
            self.array(mask+48, struct.pack("<95f", *weights), 4)
            self.refs[child+48] = (2, child_gen)
            self.refs[child+56] = (2, mask)
            self.refs[slots+8*i] = (2, child)
        return blend

    def layer(self, event, active):
        generator = 132688
        require(self.text(generator+56) == "RifleDrawnState_LayerGenerator" and
                self.num(generator+144) == 4 and self.refs[131536+88] == (2, generator),
                "Rifle layer stack")
        old = self.local[generator+136]
        require([self.refs[old+8*i][1] for i in range(4)] == [132944, 512480, 528432, 528640],
                "Unexpected rifle layer order")
        # Reuse the native lower jump layer's event-driven, initially off
        # layout. Never replace the existing rifle tree or its transitions.
        layer = self.checked_clone(528432, 96, "hkbLayer", (), (16, 48))
        events = self.names(924016)
        require([events[self.num(layer+i)] for i in (80, 84)] == ["JumpLayerOn", "JumpLayerOff"]
                and self.z[layer+88:layer+90] == bytes(2), "Lower layer donor")
        props = self.local[924016+64]
        require(self.text(props+6*8) == "LowerBodyOnly" and
                self.text(props+7*8) == "LowerBodyFeatheredSpine", "Missing character mask")
        require(struct.unpack_from("<f", self.z, layer+56) == (1.,), "Unexpected layer gain")
        self.refs[layer+16] = (2, self.entry_bindings(active))
        struct.pack_into("<ffII", self.z, layer+72, .12, .16, event, event+1)
        # Private boolean and local timeout. Do not set Actor Sprint,
        # bAnimationDriven, attack restrictions, camera, IK or ZK state.
        marker = self.checked_clone(19584, 112, "BSIsActiveModifier", (56,), (16,))
        self.string(marker+56, "WOF5LayerActive")
        self.refs[marker+16] = (2, self.binding(19728, "bIsActive0", 1, active))
        timer = self.checked_clone(915296, 128, "hkbTimerModifier", (56,))
        require(self.text(915296+56) == "GetUpTimerMod" and
                struct.unpack_from("<f", self.z, timer+88) == (.5,) and
                events[self.num(timer+96)] == "GetUpStart", "Timeout donor")
        self.string(timer+56, "WOF5SafetyTimer")
        struct.pack_into("<f", self.z, timer+88, OFF_SECONDS)
        self.refs[timer+16] = (2, self.private_real("alarmTimeSeconds", active+4))
        self.put(timer+96, event+1)
        mods = self.checked_clone(562384, 112, "hkbModifierList", (56, 88))
        self.string(mods+56, "WOF5TimeoutAndMarker")
        links = self.array(mods+88, bytes(16), 8)
        self.refs[links], self.refs[links+8] = (2, marker), (2, timer)
        mg = self.checked_clone(768080, 160, "hkbModifierGenerator", (56,), (136, 144))
        self.string(mg+56, "WOF5Lower_MG")
        self.refs[mg+136] = (2, mods)
        self.refs[mg+144] = (2, self.no_motion_clip(active))
        self.refs[layer+48] = (2, mg)
        slots = self.array(generator+136, bytes(40), 8)
        for i in range(4):
            self.refs[slots+i*8] = self.refs.pop(old+i*8)
        self.refs[slots+32] = (2, layer)


def extend(name, base):
    require(name in E45A and pose.digest(base) == E45A[name], "Expected exact E4.5a pair")
    weapon = name == "WeaponBehavior.hkx"
    graph, strings = (919088, 924016) if weapon else (74416, 83184)
    p = PrivateSlide(base)
    event, active = p.symbols(graph, strings)
    if weapon:
        p.layer(event, active)
    result = p.save()
    q = pose.Pack(result)
    require(q.refs == p.refs and q.types == p.types and q.local == p.local and q.save() == result
            and q.names(strings)[-2:] == list(EVENTS) and
            q.text(q.local[strings+48]+8*active) == ACTIVE, "Serialization mismatch")
    return result


def generate(mwb, zk):
    require(pose.digest((zk/SLIDE).read_bytes()) == ASSET_HASH, "Unsupported ZK third-person Slide.hkx")
    files = {path: extend(path.name, raw) for path, raw in pose.generate(mwb, omni_lower=True).items()}
    files[RULE] = slide_rule()
    return files
