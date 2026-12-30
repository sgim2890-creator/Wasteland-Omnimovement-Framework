"""MCM page 13. Never inject keys or persist a pending proof toggle."""
PARTS = ('Pelvis','Spine1','Spine2','Neck','Left','Right')
ACTIONS = ('Walk','Run','Sprint','Launch','Stop','Lateral','Reverse','Circle','Entry','Glide','Rise','ADS','Fire','Reload')
LABELS = ('걷기','일반 달리기','질주','급출발','급정지','좌우 이동','급반전','원형 질주','활주 진입','활주 유지','기립','조준','사격','재장전')
MOD = 'WastelandOmnimovement'
NEW = dict(bLabBody=1,bLabLive=1,bLabIndependent=0,bLabSync=1,bLabPhase=1,bLabActions=1,
           bLabCycle=0,bLabObserve=1,bLabHUD=1,iLabCycleSec=20,iLabRepeats=1,
           fLabTiming=1,fLabDamping=1,iLabGlobal=430,iLabStep=5,iLabLang=0,iLabRefresh=3,iLabCorner=1,iLabSize=100,iLabDuration=4)
NEW.update({'iLab'+k:200 for k in PARTS})
NEW.update({'iGain'+k:100 for k in ACTIONS})
HIDDEN = dict(iLabCommand=0, bLabCustom=0, iLabApplied=430, bReset13=0)
HIDDEN.update({'iBank'+k:200 for k in PARTS})

def controls(pages,ko,option,info,button,section,joints):
    def move(k):
        for p in pages[:-1]:
            for c in p['content']:
                if c.get('id')==k+':WOF':
                    p['content'].remove(c)
                    pages[-1]['content'].append(c)
                    return c
        raise KeyError(k)
    section('실전 몸동작','Gameplay')
    option('bLabBody',('절차적 신체 관성','Procedural motion'),('정지 실험 전에 켜세요.','Enable for pose tests.'))
    move('iBodyMode63')
    move('iCalibratedStage')
    info('500%는 실험용입니다. 제한이 걸리면 실제 명령은 더 작습니다.',
         '500% is experimental. Joint and torso limits can reduce output.')
    option('bLabLive',('전체 강도 즉시 반영','Live global gain'),('끄면 전체 강도 적용 버튼으로 반영합니다.','When off, press Apply global gain.'))
    option('iLabGlobal',('전체 신체 강도','Global gain'),('사용자 지정으로 전환합니다.','Switches to Custom when applied.'),(0,500,5),unit='%')
    option('iLabStep',('가감 버튼 단위','Gain button step'),('아래 증감 버튼의 간격입니다.','Step for the two buttons below.'),(5,100,5),unit='%')
    for fn,kr,en in [('LabUp','강도 한 단계 올리기','Increase global gain'),('LabDown','강도 한 단계 내리기','Decrease global gain'),('ApplyLab','전체 강도 적용','Apply global gain')]:
        button(fn,(kr,en),('0~500%에서 조절합니다.','Range 0 to 500%.'))
    move('bWeaponWeight')
    option('bLabPhase',('관절 시간차 적용','Joint response offsets'),('시간차를 비교합니다.','Compare response timing.'))
    option('fLabTiming',('관절 반응 시간','Response time'),('기준 시간의 배율입니다.','Multiplier of baseline time.'),(.5,1.5,.05))
    option('fLabDamping',('관절 감쇠','Joint damping'),('감쇠를 조절합니다.','Adjust damping.'),(.5,1.5,.05))
    option('bLabCycle',('실전 강도 자동 순환','Cycle while playing'),('100~500%를 자동으로 바꿉니다.','Cycle 100 to 500% in play.'))
    option('iLabCycleSec',('자동 변경 간격','Cycle interval'),('실전 순환에만 적용합니다.','Gameplay cycle only.'),(10,60,5),unit='s')
    move('bBodyHUD')
    option('iLabLang',('알림 언어','Lab notifications'),('시험 알림의 언어입니다.','Language for lab messages.'),choices=(['한국어','English'],['Korean','English']))
    option('iLabRefresh',('상태 표시 간격','Status interval'),('기본 알림 위치를 사용합니다.','Uses the native notification area.'),(2,10,1),unit='s')
    option("iLabCorner",("상태 표시 위치","Status placement"),("PrismaUI 사용 시 적용합니다.","When PrismaUI is available."),choices=(["왼쪽 위","오른쪽 위","왼쪽 아래","오른쪽 아래"],["Top left","Top right","Bottom left","Bottom right"]))
    option("iLabSize",("표시 크기","Status scale"),("PrismaUI 사용 시 적용합니다.","When PrismaUI is available."),(70,160,5),unit="%")
    option("iLabDuration",("알림 지속 시간","Status duration"),("PrismaUI 사용 시 적용합니다.","When PrismaUI is available."),(1,10,1),unit="s")
    section('정지 자동 시험','Stationary tests')
    c=move('iProofMode65')
    c['valueOptions']['options'] += (['빠른 비교 100~500%','전체 신체 비교 100~500%','현재 강도 1회'] if ko else ['Quick 100 to 500%','Full 100 to 500%','Current strength'])
    c['help']='메뉴를 닫고 정지하세요. 기본값 3단계 자동 비교.' if ko else 'Close menu and stand still. Default 100/150/200.'
    for k in ('iProofJoint65','iProofAxis65','iCountdown65','fProofTiming65','fProofGain'):move(k)
    option('iLabRepeats',('시험 반복 횟수','Repeats'),('선택한 시험의 반복 횟수입니다.','Repeat selected proof.'),(1,5,1))
    option('bLabObserve',('카메라 회전 허용','Observe with free camera'),('정지한 채 시점을 돌릴 수 있습니다.','Orbit while stationary.'))
    option('bLabHUD',('시험 진행 안내','Proof messages'),('단계와 강도를 표시합니다.','Show step and strength.'))
    for fn,kr,en in [('LabStart','자동 비교 실험 시작','Start selected test'),('LabCancel','실험 취소','Cancel test'),('EmergencyStop','긴급 관절 초기화','Emergency stop'),('LabReset','긴급 중단 해제','Clear emergency stop'),('ReadStatus','현재 상태 확인','Read status')]:
        button(fn,(kr,en),('메뉴를 닫으면 반영됩니다.','Takes effect once the menu closes.'))
    info('기능키는 선택입니다. 시험 후 원래 설정으로 돌아갑니다.',
         'No hotkey needed. Settings restore when the test ends.')
    section('관절별 절대 강도','Absolute joint gains')
    option('bLabIndependent',('관절별 독립 조절','Independent joints'),('전체 강도 대신 아래 6개 값을 적용합니다.','Use these six absolute gains in place of global gain.'))
    option('bLabSync',('좌우 쇄골 동기화','Link clavicles'),('오른쪽에도 왼쪽 값을 적용합니다.','Use the left value for both sides.'))
    for k,(_,kr,en) in zip(PARTS,joints):
        option('iLab'+k,(kr+' 강도',en+' gain'),('쇼케이스 100% 기준입니다.','Absolute to Showcase 100%.'),(0,500,5),unit='%')
    for fn,kr,en in [('LabCopy','전체 강도 값 복사','Copy global slider'),('LabOne','시험 관절 초기화','Reset selected test joint'),('LabAll','모든 관절 초기화','Reset all joints'),('LabSave','관절 설정 저장','Save joint bank'),('LabLoad','관절 설정 불러오기','Load joint bank')]:
        button(fn,(kr,en),('관절 슬라이더에만 적용합니다.','Applies to joint sliders only.'))
    section('동작별 상대 강도','Action multipliers')
    option('bLabActions',('동작별 강도 적용','Action multipliers'),('전체 및 관절 강도에 한 번 적용합니다.','Scale once, subject to safety limits.'))
    for k,kr in zip(ACTIONS,LABELS):
        option('iGain'+k,(kr,k),('100%가 기본이며 합성 상한이 우선합니다.','100% is neutral. Safety limits still apply.'),(0,500,5),unit='%')

def script():
    def g(k,t='Int'):return f'MCM.GetModSetting{t}("{MOD}", "{k}:WOF")'
    def s(k,v,t='Int'):return f'MCM.SetModSetting{t}("{MOD}", "{k}:WOF", {v})'
    out=[]
    def fn(name,*lines):
        out.extend([f'Function {name}() Global',*('    '+x for x in lines),'EndFunction',''])
    for name,cmd in [('LabStart',1),('LabCancel',2)]:
        fn(name,'DisarmTrial()',s('iLabCommand',cmd),s('iDemoSerial',f'{g("iDemoSerial")} % 999999 + 1'),'MCM.RefreshMenu()')
    fn('LabReset',s('bMotionEmergency','false','Bool'),'MCM.RefreshMenu()')
    fn('ApplyLab','DisarmTrial()',s('iBodyMode63',4),s('bLabCustom','true','Bool'),s('bLabIndependent','false','Bool'),s('bLabCycle','false','Bool'),
       s('iLabApplied',g('iLabGlobal')),'MCM.RefreshMenu()')
    for a,b in [('Independent','Cycle'),('Cycle','Independent')]:
        fn('Lab'+a,'if '+g('bLab'+a,'Bool'),'    '+s('bLab'+b,'false','Bool'),'endif','MCM.RefreshMenu()')
    fn('LabChanged','if '+g('bLabLive','Bool'),'    ApplyLab()','endif')
    for name,op in [('LabUp','+'),('LabDown','-')]:
        fn(name,f'Int value = {g("iLabGlobal")} {op} {g("iLabStep")}','if value > 500','    value = 500','endif',
           'if value < 0','    value = 0','endif',s('iLabGlobal','value'),'LabChanged()','MCM.RefreshMenu()')
    for name,dst,src in [('LabSave','iBank','iLab'),('LabLoad','iLab','iBank'),('LabCopy','iLab','global'),('LabAll','iLab','reset')]:
        fn(name,*(s(dst+k,200 if src=='reset' else g('iLabGlobal' if src=='global' else src+k)) for k in PARTS),'MCM.RefreshMenu()')
    fn('LabOne',*(line for i,k in enumerate(PARTS) for line in (f'if {g("iProofJoint65")} == {i}','    '+s('iLab'+k,200),'endif')),'MCM.RefreshMenu()')
    return out
