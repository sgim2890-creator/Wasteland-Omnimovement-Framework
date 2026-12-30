"""WOF local graph builder | 개인용 그래프 빌더. No asset downloads, no edits to originals."""
from pathlib import Path
import argparse
import hashlib
import os
import sys

sys.dont_write_bytecode = True
if __package__:
    from .. import slide_overlay as slide, bone_overlay, bone_overlay62 as graph, overlay65, overlay66
else:
    here = Path(__file__).resolve().parent
    if not (here/'slide_overlay.py').is_file() and here.name=='Graph8':
        sys.path.insert(0,str(here.parent))
    import slide_overlay as slide, bone_overlay, bone_overlay62 as graph, overlay65, overlay66

MWB = '0af5d001731502b2b39b7fa0cb1952143d8e96502e6b5ddb32f0bcfcaf96340a'
ZK = 'f5dcb21a7270f277e95d63f0a5489fe028296b10cc9d204857a0967692555e9a'
ROOT = Path(graph.ROOT_GRAPH)
EXPECTED = {
    ROOT:'5c481ddcbca4bf3b30778df49cf11de8f0792f239905f2809168f3462a577d55',
    ROOT.with_name('WeaponBehavior.hkx'):graph.PREVIOUS[graph.BEHAVIOR+'WeaponBehavior.hkx'],
    slide.RULE:graph.PREVIOUS[slide.RULE.as_posix()],
}


def exact(path, digest):
    if not path.is_file() or path.stat().st_size>16_000_000 or hashlib.sha256(path.read_bytes()).hexdigest()!=digest:
        raise ValueError(f'Missing or unsupported / 파일 누락 또는 다른 버전\n{path}')


def generate(game,mwb,zk):
    if len({game,mwb,zk})!=3:
        raise ValueError('Choose separate game, MWB and ZK directories / 각 원본 폴더를 따로 지정하세요.')
    exact(mwb/'F4SE/Plugins/MWB.dll',MWB)
    exact(zk/'F4SE/Plugins/ZKFluidMovement.dll',ZK)
    for name,digest in slide.pose.EXPECTED.items():
        exact(mwb/slide.pose.BEHAVIOR/name,digest)
    exact(zk/slide.SLIDE,slide.ASSET_HASH)
    graph.skeleton(game/'Data/Fallout4 - Animations.ba2')
    data = slide.generate(mwb,zk)
    main = graph.build(bone_overlay.build(data[ROOT]))
    data[ROOT] = overlay66.generate(overlay65.generate(main))
    if {k:graph.sha(v) for k,v in data.items()}!=EXPECTED:
        raise ValueError('Generated graph mismatch / 생성한 그래프 검증 실패')
    return data


def verify(dest):
    for rel,digest in EXPECTED.items():
        exact(dest/rel,digest)


def build(game,mwb,zk,output=None):
    roots = [Path(p).resolve(strict=True) for p in (game,mwb,zk)]
    if output is not None:
        dest = Path(output)
        if os.path.lexists(dest):
            raise ValueError('Choose a new folder / 새 폴더 이름을 입력하세요.')
        dest = dest.resolve()
        if not dest.parent.is_dir() or any(p==dest or p in dest.parents for p in roots):
            raise ValueError('Choose an existing parent outside the original folders / 원본 밖에 만들세요.')
    data = generate(*roots)
    if output is not None:
        dest.mkdir()
        for rel,blob in data.items():
            f = dest/rel
            f.parent.mkdir(parents=True,exist_ok=True)
            with f.open('xb') as out:
                out.write(blob)
        verify(dest)
    return data


def wizard():
    from tkinter import Tk, filedialog, messagebox
    root = Tk()
    root.withdraw()
    roots = []
    for title in ('Fallout 4 (contains Fallout4.exe) / 게임 폴더',
                  'Modern Weapon Behavior (contains F4SE) / MWB 원본 폴더',
                  "ZK's Fluid Movement (contains F4SE) / ZK 원본 폴더",
                  'MO2 mods directory / MO2의 mods 상위 폴더 자체를 선택'):
        folder = filedialog.askdirectory(title=title,mustexist=True)
        if not folder:
            return
        roots.append(Path(folder))
    dest = roots.pop()/'WOF RC1 Local Graph'
    if not messagebox.askokcancel('WOF',f'Create private graph here? / 개인용 그래프를 생성할까요?\n{dest}'):
        return
    try:
        build(*roots,output=dest)
    except Exception as e:
        messagebox.showerror('WOF',str(e))
        raise
    messagebox.showinfo('WOF','Enable WOF RC1 Local Graph after MWB in MO2. Keep local.\n'
                       'MO2에서 MWB보다 아래에 WOF RC1 Local Graph를 활성화하세요. 재배포 금지.')


def cli():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ('game','mwb','zk','output','verify'):
        p.add_argument('--'+name,type=Path)
    p.add_argument('--gui',action='store_true')
    a = p.parse_args()
    if a.gui:
        return wizard()
    if a.verify:
        if any((a.game,a.mwb,a.zk,a.output)):
            p.error('Use --verify alone')
        verify(a.verify)
        print('Verified local graph files / 로컬 파일 검증 완료')
        return
    if not all((a.game,a.mwb,a.zk)):
        p.error('Use --gui or --game --mwb --zk [--output NEW_FOLDER]')
    build(a.game,a.mwb,a.zk,a.output)
    for path,digest in EXPECTED.items():
        print(digest,path)
    print('Private build verified / 검증 완료' if a.output else 'Dry run, no output / 미리보기, 파일 생성 없음')
    print('Never redistribute generated files / 생성 파일 재배포 금지')


if __name__=='__main__':
    cli()
