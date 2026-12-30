"""Build a private MO2 overlay from two EXACT local third-person MWB graphs.
No source file is opened for writing. Do not redistribute generated files.
Only the graph layout identified here is supported. Other installs use E4.3a motion.
CLI defaults to E4.5a. The library keeps E4.5 by default for reproducible comparisons.
"""
from pathlib import Path
import argparse
import configparser
import hashlib
import math
import struct

BEHAVIOR = Path("Meshes/Actors/Character/Behaviors")
EXPECTED = {
    "WeaponBehavior.hkx": "7e1754a723cfe48f642e491dd0f26e2c997deae2ddf55170eadb1d9e0b1ea35e",
    "RaiderRootBehavior.hkx": "893d2261dae7126fbf122b529757af53256ef2e73be35029f541ade7ea130729",
}
EVENTS = ("WOF43PoseOn", "WOF43PoseOff")
POSE_ID = 48
UPPER_CHAIN = (1,9,10,11)  # 3P RaiderCharacter COM, Spine1, Spine2, Chest


def require(test, cause):
    if not test:
        raise ValueError(cause)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def select_mask(aligned, strength):
    """Explicit True and False reproduce the d and c graphs byte for byte."""
    if aligned is not None:
        require(isinstance(aligned,bool) and strength is None, "Specify only one mask mode")
        return aligned, None
    strength = 1.0 if strength is None else float(strength)
    require(math.isfinite(strength) and 0. <= strength <= 1., "Strength must be finite and in [0,1]")
    return (True,None) if strength==0. else (None,strength)


# State 48 only. The original graph uses normalized turns, with left
# forward at 7/8 and right forward at 1/8. +Z in MODEL space turns +Y
# towards -X. The linear additive modifier splits its TOTAL angle over
# Spine1..Chest, never COM, pelvis, neck, weapon, or either leg.
TURN = "fWOF43LeftTurn"
GOAL = "fWOF45TurnGoal"
PARENT = "fWOF45Parent"
TURN_LIMIT = 25  # native 9..11 donor's magnitude, below measured FL residual
# Bound the ramp by the CURRENT angular envelope, including on first
# evaluation after a pause in state 48. A stale previous command cannot
# leak into FR or straight ahead. Native transition blending still applies.
# No integration of observed pose or previous bone transforms.
def turn_expression(limit):
    target = f"clamp( ( 0.125 - fabs ( Direction - 0.875 ) ) * {limit*8:.4f}, 0.0, {limit:.4f} )"
    return f"{TURN} = clamp( {TURN} + clamp( fTimeStep * 250.0, 1.5, 8.5 ), 0.0, {target} )"


def smoothing_ms(ini):
    """Graph-build setting. No per-frame INI polling."""
    c = configparser.ConfigParser(interpolation=None)
    if ini:
        with Path(ini).open(encoding="utf-8-sig") as fp:
            c.read_file(fp)
    enabled = c.getint("PoseSmoothing","Enabled",fallback=1)
    ms = c.getint("PoseSmoothing","RotationSmoothingMs",fallback=100)
    require(enabled in (0,1) and 80<=ms<=200,"Expected Enabled 0/1 and RotationSmoothingMs 80..200")
    return ms if enabled else 0


def turn_gain(ms):
    # Approximate 90% time, in game milliseconds. Native BSInterp uses
    # min(1,30*gain*dt), with gain==1 a special immediate assignment.
    require(ms==0 or 80<=ms<=200,"Unsupported interpolation time")
    return min(.95, math.log(10)*1000/(30*ms)) if ms else 1.


class Pack:
    def __init__(self, raw):
        # PC packfile, no imports or exports. Offsets are relative to __data__.
        self.header = 64 + int.from_bytes(raw[62:64], "little") + 148
        base, l, g, v, end, ex, im = struct.unpack_from("<7I", raw, self.header)
        require(end == ex == im == len(raw) - base, "Unexpected section directory")
        self.prefix = bytearray(raw[:base])
        self.z = bytearray(raw[base:base+l])

        def table(i, j, width):
            a = {}
            p = base + i
            while p + width*4 <= base+j:
                k, *values = struct.unpack_from("<"+"I"*width, raw, p)
                if k == 0xffffffff:
                    break
                require(k not in a and k < l, "Duplicate or invalid fixup")
                a[k] = tuple(values)
                p += width*4
            require(raw[p:base+j] == b"\xff"*(base+j-p), "Unexpected table padding")
            return a
        self.local = {k: t for k, (t,) in table(l, g, 2).items()}
        self.refs = table(g, v, 3)
        self.types = table(v, end, 3)
        require(not self.local.keys() & self.refs.keys(), "Overlapping fixups")
        require(all(p < l for p in self.local.values()), "Bad local")
        require(all(sec == 2 and pos in self.types for sec, pos in self.refs.values()), "Bad global")

    def save(self):
        body = bytearray(self.z)
        def align():
            body.extend(b"\xff" * (-len(body) % 16))
            return len(body)
        offsets = [len(self.prefix), align()]
        for tab in ({k: (t,) for k,t in self.local.items()}, self.refs, self.types):
            for k, data in sorted(tab.items()):
                body.extend(struct.pack("<"+"I"*(len(data)+1), k, *data))
            offsets.append(align())
        out = self.prefix + body
        struct.pack_into("<7I", out, self.header, *offsets, len(body), len(body))
        return bytes(out)

    def num(self, at):
        return struct.unpack_from("<I", self.z, at)[0]

    def put(self, at, *values):
        struct.pack_into("<"+"I"*len(values), self.z, at, *values)

    def data(self, data):
        self.z.extend(b"\0" * (-len(self.z) % 16))
        off = len(self.z)
        self.z.extend(data)
        return off

    def obj(self, src, size):
        dest = self.data(self.z[src:src+size])
        self.types[dest] = self.types[src]
        return dest

    def string(self, slot, name):
        self.local[slot] = self.data(name.encode("ascii") + b"\0")

    def array(self, slot, data, stride):
        n, extra = divmod(len(data), stride)
        require(not extra, "Bad element alignment")
        self.put(slot+8, n, n | 0x80000000)
        self.local[slot] = self.data(data)
        return self.local[slot]

    def text(self, slot):
        pos = self.local[slot]
        return self.z[pos:self.z.index(0,pos)].decode("ascii")

    def names(self, strings):
        at = self.local[strings+16]
        return [self.text(at+8*i) for i in range(self.num(strings+24))]

    def add_names(self, graph, strings):
        old = self.names(strings)
        n = len(old)
        require(self.num(graph+72) == n and not set(EVENTS).intersection(old), "Event layout")
        flags = self.local[graph+64]
        self.array(graph+64, self.z[flags:flags+4*n] + bytes(4*len(EVENTS)), 4)
        a = self.local[strings+16]
        b = self.array(strings+16, bytes(8*(n+len(EVENTS))), 8)
        for i in range(n):
            self.local[b+8*i] = self.local.pop(a+8*i)
        for i,name in enumerate(EVENTS, n):
            self.string(b+8*i,name)
        return old

    def private_mask(self, child, upper, strength, locomotion_share):
        # The stock 3P RaiderCharacter torso properties cover 48/95 slots.
        # COM (1) parents BOTH Pelvis and Spine1. Giving COM to Sprint
        # rotates the entire leg chain out of the authored diagonal stride.
        # Only the common parent changes. Independent local spine weights,
        # weapons, lower clip selection and motion authority stay intact.
        # Make two dedicated arrays, never rewrite shared character properties.
        template = 271920
        require(self.refs[271728+56] == (2,template) and self.num(template+56)==82,
                "Unknown bone weight layout")
        require(list(struct.unpack_from("<48f",self.z,self.local[template+48])) ==
                [float(11 <= i < 46) for i in range(48)],
                "Unexpected chest/leg split")
        arm = [float(12 <= i < 46) for i in range(48)]
        for i in UPPER_CHAIN:
            arm[i] = strength
        if locomotion_share is not None:
            arm[1] = 1. - locomotion_share
        weights = arm if upper else [1.-v for v in arm]+[0.]*47
        obj = self.obj(template,64)
        self.array(obj+48,struct.pack(f"<{len(weights)}f",*weights),4)
        # Without a +16 VariableBindingSet the engine uses the local +56
        # array instead of replacing it with a shared character property.
        require(child+16 not in self.refs and child+56 not in self.refs,"Shared child")
        self.refs[child+56] = (2,obj)

    def sprint_alignment(self, blend):
        """Scope native Sprint's DirectAt gate to pose 48, not to the player."""
        # RifleDrawnState_ML includes RifleReady_DirectAt above BOTH branches.
        # Native SprintState_ML disables the aim offset. Carry only this modifier
        # over. Sprint_IsActive, left-hand IK notifications and actor flags stay out.
        gate, direct, wrapper = 18928,133952,141776
        require(self.text(482704+56)=="SprintState_ML" and
                self.refs[self.local[482704+88]+16]==(2,gate) and
                self.text(gate+56)=="DisableAimEnabled_IsActive" and
                self.text(direct+56)=="RifleReady_DirectAt","Sprint gate topology")
        names = self.local[924016+48]
        for node,member in ((gate,"bIsActive0"),(direct,"directAtOn")):
            binding = self.refs[node+16][1]
            entry = self.local[binding+16]
            require(self.text(entry)==member and self.z[entry+33]==0 and
                    self.text(names+8*self.num(entry+28))=="bAimEnabled","Aim binding")
        require(self.text(wrapper+56)=="MG_DisableAim" and
                self.refs[wrapper+136]==(2,gate) and
                [k-wrapper for k in sorted(self.refs) if wrapper<=k<wrapper+160]==[136,144] and
                [k-wrapper for k in self.local if wrapper<=k<wrapper+160]==[56],"Unexpected wrapper")
        # One shared branch for FL/FR. The original animation player and both
        # directional blend trees keep their time. No new state or event.
        node = self.obj(wrapper,160)
        self.string(node+56,"WOF43SprintAlignment")
        self.refs[node+136] = (2,gate)
        self.refs[node+144] = (2,blend)
        return node

    def add_turn_scalar(self, graph, strings, name=TURN):
        # Append to both graphs so the engine can link by name. All prior
        # variable indices, word defaults and original binding sets survive.
        values = self.refs[graph+96][1]
        n = self.num(strings+56)
        names = self.local[strings+48]
        old = [self.text(names+8*i) for i in range(n)]
        require(name not in old and n == self.num(graph+40) == self.num(values+24),
                "Unexpected variable arrays")
        info = self.local[graph+32]
        real = bytes(4)+b"\x04\x00"
        for var in ("Direction","fTimeStep"):
            start = info+6*old.index(var)
            require(self.z[start:start+6] == real, "Expected REAL graph variable")
        words = self.local[values+16]
        self.array(graph+32,self.z[info:info+6*n]+real,6)
        self.array(values+16,self.z[words:words+4*n]+bytes(4),4)
        dst = self.array(strings+48,bytes(8*(n+1)),8)
        for i in range(n):
            self.local[dst+8*i] = self.local.pop(names+8*i)
        self.string(dst+8*n,name)
        return n

    def left_stride(self, index, limit, spine_share):
        # These templates are from the exact whitelisted weapon graph.
        # Clone objects plus their fixups, not the original cover/aim logic.
        pose = self.refs[self.local[140144+208]+22*8][1]
        align = self.refs[pose+88][1]
        blend = self.refs[align+144][1]
        require(self.num(pose+104)==POSE_ID and self.text(align+56)=="WOF43SprintAlignment"
                and self.text(blend+56)=="WOF43ArmsBlend", "Unexpected pose path")
        # Mix only the middle spine local swing, never the common parent.
        for i,weight in enumerate((spine_share,1.-spine_share)):
            child = self.refs[self.local[blend+160]+8*i][1]
            slot = self.local[self.refs[child+56][1]+48]+4*10
            require(struct.unpack_from("<f",self.z,slot)[0]==1.-i,"Unexpected spine mask")
            struct.pack_into("<f",self.z,slot,weight)

        require(self.refs[562800+88]==(2,562976) and self.num(562976+24)==1
                and self.text(562800+56)=="SyncDirectionEvaluateExpressionModifier",
                "Unknown expression donor")
        expr = self.obj(562800,128)
        table = self.obj(562976,32)
        src = self.local[562976+16]
        entry = self.array(table+16,self.z[src:src+24],24)
        self.string(entry,turn_expression(limit))
        self.string(expr+56,"WOF43LeftHeading")
        self.refs[expr+88] = (2,table)

        require(self.refs[768080+136]==(2,768272) and
                struct.unpack_from("<fhhBBB",self.z,768272+112)==(25.,9,11,0,0,1),
                "Expected native linear model-space additive chain")
        twist = self.obj(768272,160)
        self.string(twist+56,"WOF43AdditiveTorso")
        struct.pack_into("<5f",self.z,twist+96,0.,0.,1.,0.,0.)
        src = self.local[61312+16]
        require(self.num(61312+24)==1 and self.text(src)=="fBlendParameter" and
                self.num(src+28)==4 and self.z[src+33]==0,"Unknown REAL binding")
        binding = self.obj(61312,48)
        entry = self.array(binding+16,self.z[src:src+40],40)
        self.string(entry,"twistAngle")
        self.put(entry+28,index)
        self.refs[twist+16] = (2,binding)

        # Native list order (as in the root spine chain). Apply to the
        # composed pose. No event, camera, input or movement variable write.
        group = self.obj(562384,112)
        self.string(group+56,"WOF43HeadingList")
        links = self.array(group+88,bytes(16),8)
        self.refs[links] = (2,expr)
        self.refs[links+8] = (2,twist)
        outer = self.obj(768080,160)
        self.string(outer+56,"WOF43LeftStride")
        self.refs[outer+136] = (2,group)
        self.refs[outer+144] = (2,align)
        self.refs[pose+88] = (2,outer)

    def omni_stride(self, current, goal, limit, ms):
        # Replace the asymmetric E4.3h expression in the private state
        # only. Its shared fTimeStep is not updated during ordinary running.
        pose = self.refs[self.local[140144+208]+22*8][1]
        wrapper = self.refs[pose+88][1]
        group = self.refs[wrapper+136][1]
        a = self.local[group+88]
        expr,twist = self.refs.pop(a),self.refs.pop(a+8)
        entry = self.local[self.refs[expr[1]+88][1]+16]
        # Do not leak parent correction into W/WA/WD. These two sectors
        # overlap only during interpolation and their weights sum to <=1.
        left=f"clamp( ( 0.125 - fabs ( Direction - 0.875 ) ) * {limit*8:.4f}, 0.0, {limit:.4f} )"
        side="clamp( ( 0.375 - fabs ( Direction - 0.5 ) ) * 8.0, 0.0, 1.0 )"
        self.string(entry, f"{GOAL} = {left} + {side} * clamp( {PARENT}, -25.0, 25.0 )")
        self.string(wrapper+56,"WOF45OmniStride")
        donor=915440
        table=self.refs[donor+16][1]
        first=self.local[table+16]
        require(table==915584 and self.num(table+24)==2 and
                [self.text(first+i) for i in (0,40)]==["source","result"] and
                all(self.num(first+i+28)==119 and self.z[first+i+33]==0 for i in (0,40))
                and self.text(self.local[924016+48]+119*8)=="fRagdollAnimAmount" and
                self.text(donor+56)=="InterpRagdollToAnim", "Unexpected interpolator")
        # Native source/result feedback, rebinding all three fields to
        # private REALs. Never read or change any ragdoll property.
        interp=self.obj(donor,112)
        self.string(interp+56,"WOF45HeadingResponse")
        struct.pack_into("<4f",self.z,interp+88,0.,0.,0.,turn_gain(ms))
        b=self.obj(table,48)
        self.refs[interp+16]=(2,b)
        dest=self.array(b+16,self.z[first:first+40]*2+self.z[first+40:first+80],40)
        for i,(member,var) in enumerate((("source",current),("target",goal),("result",current))):
            self.string(dest+40*i,member)
            self.put(dest+40*i+28,var)
        links=self.array(group+88,bytes(24),8)
        self.refs[links],self.refs[links+8],self.refs[links+16]=expr,(2,interp),twist

    def omni_lower(self):
        """Replace only the lower run branch reachable from private state 48."""
        # Preserve the E4.5 section padding too, so its full serialized data
        # remains a byte-identical prefix and only the lower fixup changes.
        self.z.extend(b"\xff" * (-len(self.z) % 16))

        def ref(slot):
            return self.refs[slot][1]

        def metadata(src, size, local, refs=()):
            # The three supported table layouts include their own array and
            # string payloads. Do not share mutable state metadata across SMs.
            require(sorted(k-src for k in self.local if src<=k<src+size)==list(local)
                    and sorted(k-src for k in self.refs if src<=k<src+size)==list(refs)
                    and not any(src<k<src+size for k in self.types), "Unexpected table layout")
            new=self.obj(src,size)
            for slot in local:
                offset=self.local[src+slot]-src
                require(0<=offset<size,"Table data outside donor")
                self.local[new+slot]=new+offset
            for slot in refs:
                self.refs[new+slot]=self.refs[src+slot]
            return new

        state=ref(self.local[140144+208]+22*8)
        outer=ref(state+88)
        mix=ref(ref(outer+144)+144)
        arm,leg=(ref(self.local[mix+160]+i) for i in (0,8))
        source=ref(leg+48)
        require(self.num(state+104)==POSE_ID and self.text(outer+56)=="WOF45OmniStride"
                and self.text(mix+56)=="WOF43ArmsBlend" and ref(arm+48)==486112
                and source==48688 and self.text(source+56)=="RifleLocomotionReady_SM"
                and self.num(source+216)==3 and ref(source+224)==86976
                and [ref(self.local[source+208]+k) for k in (0,8,16)]==[49200,59280,68976],
                "Unexpected Ready path")
        names=self.local[924016+48]
        for donor,member,index,var in ((49088,"startStateId",88,"iLocomotionSpeedState"),
                                       (61312,"fBlendParameter",4,"Direction")):
            at=self.local[donor+16]
            require(self.num(donor+24)==1 and self.text(at)==member and self.num(at+28)==index
                    and self.z[at+33]==0 and self.text(names+8*index)==var,"Unexpected movement binding")

        # Keep the speed SM, walk and walk/run paths, normal heading modifier,
        # event metadata and wildcard transitions. Only run state 1 bypasses
        # the second SM whose startStateId selects a five-slot half-circle.
        sm=self.obj(source,336)
        self.string(sm+56,"WOF45LocomotionReady_SM")
        self.refs[sm+16]=(2,metadata(49088,112,(16,48)))
        self.refs[sm+224]=(2,metadata(86976,272,(16,),(80,152,224)))
        states=self.array(sm+208,bytes(24),8)
        for i,old in enumerate((49200,59280,68976)):
            require(self.num(old+104)==i and sorted(k-old for k in self.refs if old<=k<old+128)
                    ==[64,72,88],"Unexpected speed state")
            item=self.obj(old,128)
            self.string(item+96,self.text(old+96))
            for slot in (64,72):
                self.refs[item+slot]=(2,metadata(ref(old+slot),48,(16,)))
            self.refs[item+88]=self.refs[old+88]
            self.refs[states+i*8]=(2,item)
        run=ref(states+8)
        require(ref(run+88)==59520 and ref(59520+136)==59712 and ref(59520+144)==60208
                and ref(60992+16)==61312 and ref(60992+144)==61424
                and struct.unpack_from("<ffhh",self.z,61424+144)==(0.,1.,-1,49),
                "Unexpected run template")
        wrapper=self.obj(59520,160)
        self.string(wrapper+56,"WOF45Run_MG")
        self.refs[wrapper+136]=self.refs[59520+136]
        self.refs[run+88]=(2,wrapper)

        # The stock locomotion_8wayblend walk CBT uses the same cyclic
        # settings and eight 1/8-turn children. Retain MWB's run CBT signals,
        # playback bindings, motion weights and existing clip generators.
        cbt=self.obj(60992,288)
        self.string(cbt+56,"WOF45Run_CBT")
        self.refs[cbt+16]=(2,metadata(61312,112,(16,48)))
        self.refs[wrapper+144]=(2,cbt)
        wheel=self.obj(61424,224)
        self.string(wheel+56,"WOF45RunDirectionalBlend")
        self.refs[cbt+144]=(2,wheel)
        slots=self.array(wheel+160,bytes(8*8),8)
        # F FR R BR B BL L FL. Both BR clips have +135 degree root motion.
        # Keep the forward-facing BR branch from successful R -> BR trials,
        # and normal FL. Never edit the original .376/.874 blend points.
        for i,(donor,suffix) in enumerate(((61728,"ForwardReady"),(62352,"ForwardRightReady"),
                (62976,"RightReady"),(63584,"BackpedalRightReady_Forward.hkt"),(66512,"BackpedalReady"),
                (67136,"BackpedalLeftReady"),(67760,"LeftReady"),(64240,"ForwardLeftReady"))):
            clip=ref(donor+48)
            speed=self.local[ref(clip+16)+16]
            require(self.text(clip+56)=="WPNRun"+suffix
                    and self.text(speed)=="playbackSpeed" and self.num(speed+28)==60
                    and self.text(names+60*8)=="fLocomotionRunPlaybackSpeed"
                    and self.num(donor+68)==0x3f800000
                    and sorted(k-donor for k in self.refs if donor<=k<donor+80)==[48],
                    "Unexpected directional run child")
            child=self.obj(donor,80)
            struct.pack_into("<f",self.z,child+64,i/8.)
            self.refs[child+48]=(2,clip)
            self.refs[slots+8*i]=(2,child)
        self.refs[leg+48]=(2,sm)

    def weapon(self, events, aligned, strength, isolate, locomotion_share):
        # This state lives INSIDE RifleDrawnDefault_SM. The parent RifleSprintSM,
        # its actor/IK/camera events, the MT graph and the native F path are untouched.
        sm, base, direct = 140144, 140848, 141104
        require(self.text(sm+56) == "RifleDrawnDefault_SM" and self.num(sm+216) == 22 and
                self.refs[base+80] == (2,direct) and self.num(direct+24) == 5, "Unexpected SM")
        require(self.text(486112+56) == "Sprint_MSG" and self.text(48688+56) == "RifleLocomotionReady_SM"
                and self.text(138256+16) == "IsPlayer", "Unexpected generator")
        # Keep the equip-while-moving children, including motion weights 0/1.
        # None = E4.3e private masks. Explicit True/False reproduce d/c.
        masks = ((271728,15,"UpperTorsoOnly"),(272320,16,"LowerTorsoOnly")) if aligned is not False else (
            (533888,8,"UpperBodyFeatheredSpine"),(534080,7,"LowerBodyFeatheredSpine"))
        properties = self.local[924016+64]
        blend = self.obj(533616,224)
        self.string(blend+56, "WOF43ArmsBlend")
        children = self.array(blend+160, bytes(16), 8)
        for i,(src,generator) in enumerate(((533888,486112),(534080,48688))):
            child = self.obj(src,80)
            donor,index,label = masks[i]
            binding = self.refs[donor+16]
            entry = self.local[binding[1]+16]
            require(self.num(binding[1]+24)==1 and self.text(entry)=="boneWeights" and
                    self.z[entry+33]==1 and self.num(entry+28)==index and
                    self.text(properties+8*index)==label, "Unexpected character mask")
            if aligned is None:
                self.private_mask(child,upper=(i==0),strength=strength,locomotion_share=locomotion_share)
            else:
                self.refs[child+16] = binding
            self.refs[child+48] = (2,generator)
            self.refs[children+i*8] = (2,child)
        # Plain StateInfo without enter/exit notifications or Sprint modifiers.
        node = self.obj(890464,128)
        self.put(node+104,POSE_ID)
        self.string(node+96,"WOF43Pose")
        self.refs[node+88] = (2,blend)
        old = self.local[sm+208]
        states = [self.refs.pop(old+8*i) for i in range(22)]
        require(POSE_ID not in [self.num(dst+104) for _,dst in states], "State ID in use")
        new = self.array(sm+208,bytes(8*(len(states)+1)),8)
        for i,dst in enumerate(states+[(2,node)]):
            self.refs[new+8*i] = dst
        # Preserve normal direct attacks from either state. All original
        # wildcard transitions (ADS, reload, grenade, melee, ...) stay in place.
        out = self.obj(direct,48)
        self.refs[node+80] = (2,out)
        original = self.local[direct+16]
        originals = self.z[original:original+5*72]
        pointers = {k-original:self.refs.pop(k) for k in list(self.refs) if original<=k<original+5*72}
        def add(table, extra):
            pos = self.array(table+16,originals+bytes(72*len(extra)),72)
            for off,ref in pointers.items():
                self.refs[pos+off] = ref
            for i,(event,dest,player) in enumerate(extra,5):
                p = pos+i*72
                # Flat single-event transition. No nested state flags.
                self.z[p:p+72] = self.z[482008:482080]
                self.put(p+48,event,dest)
                self.refs[p+32] = (2,872912)  # installed 0.1s Continue
                if player:
                    self.refs[p+40] = (2,138256)
        add(direct, [(len(events),POSE_ID,True)])
        # Passive exits are independent of plugin delivery during a camera
        # switch, jump or sprint release. No new event affects native sprint.
        extra = [len(events)+1] + [events.index(name) for name in (
            "moveStop","sneakStart","jumpStart","JumpUp","unEquip","weaponSheathe","sprintStop","idleStop")]
        add(out, [(event,0,False) for event in extra])
        if isolate:
            self.refs[node+88] = (2,self.sprint_alignment(blend))


def build(name, raw, aligned=None, *, strength=None, locomotion_share=None, left_limit=None, spine_share=None,
          response_ms=100, omni_lower=False):
    # Keep explicit comparison masks bit-identical to E4.3c/d/e.
    isolate = aligned is None and strength is None
    current = isolate and locomotion_share is None
    require(isinstance(omni_lower,bool) and (not omni_lower or (current and response_ms is not None)),
            "Eight-way lower body requires the E4.5 graph")
    if left_limit is not None or spine_share is not None:
        require(current, "Left stride options cannot be combined with previous releases")
    left_limit = TURN_LIMIT if left_limit is None else float(left_limit)
    spine_share = .75 if spine_share is None else float(spine_share)
    require(0 <= left_limit <= TURN_LIMIT and .5 <= spine_share <= 1., "Invalid stride tuning")
    if locomotion_share is not None:
        require(isolate and math.isfinite(locomotion_share) and 0 <= locomotion_share <= 1,
                "Use a finite locomotion share in [0,1] without an old mask")
    elif isolate:
        locomotion_share = 1.
    aligned,strength = select_mask(aligned,strength)
    require(digest(raw) == EXPECTED[name], f"Unsupported source {name}. Leave the movement-only fallback in place.")
    p = Pack(raw)
    weapon = name == "WeaponBehavior.hkx"
    graph, strings = (919088,924016) if weapon else (74416,83184)
    old = p.add_names(graph,strings)
    if weapon:
        p.weapon(old, aligned, strength, isolate, locomotion_share)
    if current:
        index = p.add_turn_scalar(graph,strings)
        # Explicit None reproduces the exact h pair for rollback.
        if response_ms is not None:
            turn_gain(response_ms)
            goal = p.add_turn_scalar(graph,strings,GOAL)
            p.add_turn_scalar(graph,strings,PARENT)
        if weapon:
            p.left_stride(index,left_limit,spine_share)
            if response_ms is not None:
                p.omni_stride(index,goal,left_limit,response_ms)
                if omni_lower:
                    p.omni_lower()
    output = p.save()
    check = Pack(output)
    require(check.names(strings) == old + list(EVENTS) and check.num(graph+72) == len(old)+2,
            "Event names/flags mismatch")
    require(check.refs == p.refs and check.types == p.types and check.local == p.local, "Roundtrip mismatch")
    return output


def generate(root, aligned=None, *, strength=None, locomotion_share=None, left_limit=None, spine_share=None,
             response_ms=100, omni_lower=False):
    return {BEHAVIOR/name:build(name,(root/BEHAVIOR/name).read_bytes(),aligned,strength=strength,locomotion_share=locomotion_share,
                                left_limit=left_limit,spine_share=spine_share,response_ms=response_ms,
                                omni_lower=omni_lower)
            for name in EXPECTED}
