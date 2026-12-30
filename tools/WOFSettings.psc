Scriptname WOFSettings Hidden

Function SelectCustom() Global
    if MCM.GetModSettingInt("WastelandOmnimovement", "iPreset:WOF") != 3
        MCM.SetModSettingInt("WastelandOmnimovement", "iPreset:WOF", 3)
    endif
EndFunction

Function SelectSlideCustom() Global
    if MCM.GetModSettingInt("WastelandOmnimovement", "iSlidePreset:WOF") != 4
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlidePreset:WOF", 4)
        MCM.RefreshMenu()
    endif
EndFunction

Function DisarmTrial() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionTrial:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionPaused:WOF", false)
EndFunction

Function SelectMotion() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabCustom:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabCycle:WOF", false)
    DisarmTrial()
    if MCM.GetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF") == 2
        MCM.SetModSettingBool("WastelandOmnimovement", "bWeaponWeight:WOF", true)
    endif
    MCM.RefreshMenu()
EndFunction

Function SelectBodyCustom() Global
    if MCM.GetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF") != 4
        MCM.SetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF", 4)
    endif
    SelectMotion()
EndFunction

Function StartDemo() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabCommand:WOF", 0)
    DisarmTrial()
    MCM.SetModSettingInt("WastelandOmnimovement", "iDemoSerial:WOF", (MCM.GetModSettingInt("WastelandOmnimovement", "iDemoSerial:WOF") + 1) % 1000000)
EndFunction

Function StartTrial() Global
    if !MCM.GetModSettingBool("WastelandOmnimovement", "bMotionEmergency:WOF")
        MCM.SetModSettingBool("WastelandOmnimovement", "bMotionTrial:WOF", true)
        MCM.SetModSettingBool("WastelandOmnimovement", "bMotionPaused:WOF", false)
        MCM.SetModSettingInt("WastelandOmnimovement", "iTrialSerial:WOF", (MCM.GetModSettingInt("WastelandOmnimovement", "iTrialSerial:WOF") + 1) % 1000000)
        MCM.RefreshMenu()
    endif
EndFunction

Function PauseTrial() Global
    if MCM.GetModSettingBool("WastelandOmnimovement", "bMotionTrial:WOF")
        Signal("bMotionPaused:WOF")
    endif
EndFunction

Function StopTrial() Global
    DisarmTrial()
    MCM.RefreshMenu()
EndFunction

Function ReadStatus() Global
    Signal("bMotionStatus:WOF")
EndFunction

Function ClearBoneRequests() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF", 0)
    StopTrial()
EndFunction

Function EmergencyStop() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionEmergency:WOF", true)
    ClearBoneRequests()
EndFunction

Function Signal(string key) Global
    MCM.SetModSettingBool("WastelandOmnimovement", key, !MCM.GetModSettingBool("WastelandOmnimovement", key))
    MCM.RefreshMenu()
EndFunction

Function Reload() Global
    Signal("bReload:WOF")
EndFunction

Function CheckMovement() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF", (serial - (serial % 10) + 11) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function ClearOwnedSlide() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF", (serial - (serial % 10) + 12) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CheckSprint() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF", (serial - (serial % 10) + 13) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function SaveOwnership() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF", (serial - (serial % 10) + 14) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function ClearOwnedMovement() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iOwnershipCommand:WOF", (serial - (serial % 10) + 15) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CameraProofA() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF", (serial - (serial % 10) + 11) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CameraProofB() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF", (serial - (serial % 10) + 12) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CameraProofC() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF", (serial - (serial % 10) + 13) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CameraProofAll() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF", (serial - (serial % 10) + 14) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CameraProofCancel() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF", (serial - (serial % 10) + 15) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CameraProofCompare() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF", (serial - (serial % 10) + 16) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function CameraProofFraming() Global
    int serial = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF")
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Command:WOF", (serial - (serial % 10) + 17) % 1000000)
    MCM.RefreshMenu()
EndFunction

Function StopCamera7() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF", false)
    CameraProofCancel()
EndFunction

Function CustomCamera7() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF", 6)
    MCM.RefreshMenu()
EndFunction

Function SprintWindow0() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF", 0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF", false)
    MCM.RefreshMenu()
EndFunction

Function SprintWindow100() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF", 100)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF", true)
    MCM.RefreshMenu()
EndFunction

Function SprintWindow150() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF", 150)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF", 150)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF", true)
    MCM.RefreshMenu()
EndFunction

Function SprintWindow200() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF", 200)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF", true)
    MCM.RefreshMenu()
EndFunction

Function SprintWindow300() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF", 300)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF", 300)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF", true)
    MCM.RefreshMenu()
EndFunction

Function LabStart() Global
    DisarmTrial()
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabCommand:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iDemoSerial:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iDemoSerial:WOF") % 999999 + 1)
    MCM.RefreshMenu()
EndFunction

Function LabCancel() Global
    DisarmTrial()
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabCommand:WOF", 2)
    MCM.SetModSettingInt("WastelandOmnimovement", "iDemoSerial:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iDemoSerial:WOF") % 999999 + 1)
    MCM.RefreshMenu()
EndFunction

Function LabReset() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionEmergency:WOF", false)
    MCM.RefreshMenu()
EndFunction

Function ApplyLab() Global
    DisarmTrial()
    MCM.SetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF", 4)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabCustom:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabCycle:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabApplied:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF"))
    MCM.RefreshMenu()
EndFunction

Function LabIndependent() Global
    if MCM.GetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF")
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabCycle:WOF", false)
    endif
    MCM.RefreshMenu()
EndFunction

Function LabCycle() Global
    if MCM.GetModSettingBool("WastelandOmnimovement", "bLabCycle:WOF")
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF", false)
    endif
    MCM.RefreshMenu()
EndFunction

Function LabChanged() Global
    if MCM.GetModSettingBool("WastelandOmnimovement", "bLabLive:WOF")
        ApplyLab()
    endif
EndFunction

Function LabUp() Global
    Int value = MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF") + MCM.GetModSettingInt("WastelandOmnimovement", "iLabStep:WOF")
    if value > 500
        value = 500
    endif
    if value < 0
        value = 0
    endif
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF", value)
    LabChanged()
    MCM.RefreshMenu()
EndFunction

Function LabDown() Global
    Int value = MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF") - MCM.GetModSettingInt("WastelandOmnimovement", "iLabStep:WOF")
    if value > 500
        value = 500
    endif
    if value < 0
        value = 0
    endif
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF", value)
    LabChanged()
    MCM.RefreshMenu()
EndFunction

Function LabSave() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iBankPelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iBankSpine1:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iBankSpine2:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iBankNeck:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iBankLeft:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iBankRight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabRight:WOF"))
    MCM.RefreshMenu()
EndFunction

Function LabLoad() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iBankPelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iBankSpine1:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iBankSpine2:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iBankNeck:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iBankLeft:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabRight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iBankRight:WOF"))
    MCM.RefreshMenu()
EndFunction

Function LabCopy() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabRight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF"))
    MCM.RefreshMenu()
EndFunction

Function LabAll() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabRight:WOF", 200)
    MCM.RefreshMenu()
EndFunction

Function LabOne() Global
    if MCM.GetModSettingInt("WastelandOmnimovement", "iProofJoint65:WOF") == 0
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF", 200)
    endif
    if MCM.GetModSettingInt("WastelandOmnimovement", "iProofJoint65:WOF") == 1
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF", 200)
    endif
    if MCM.GetModSettingInt("WastelandOmnimovement", "iProofJoint65:WOF") == 2
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF", 200)
    endif
    if MCM.GetModSettingInt("WastelandOmnimovement", "iProofJoint65:WOF") == 3
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF", 200)
    endif
    if MCM.GetModSettingInt("WastelandOmnimovement", "iProofJoint65:WOF") == 4
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF", 200)
    endif
    if MCM.GetModSettingInt("WastelandOmnimovement", "iProofJoint65:WOF") == 5
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabRight:WOF", 200)
    endif
    MCM.RefreshMenu()
EndFunction

Function SelectLook8() Global
    int bank = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF")
    if bank > 0
        int look = 8
        if bank > 3
            if bank < 7
                look = 2
            endif
        endif
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF", look)
        MCM.RefreshMenu()
    endif
EndFunction

Function CompareAuto74() Global
    int bank = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF")
    if bank == 0
        int look = MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF")
        if look > 1
            if look < 5
                bank = 4
            endif
        endif
    endif
    if bank == 2
        bank = 1
    elseif bank == 5
        bank = 4
    elseif bank == 4
        bank = 5
    elseif bank == 6
        bank = 5
    else
        bank = 2
    endif
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF", bank)
    SelectLook8()
EndFunction

Function Signature74() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF", 7)
    SelectLook8()
EndFunction

Function StopBones74() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF", 0)
    MCM.RefreshMenu()
EndFunction

Function CopyOut74Page15() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Enable:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Preset:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Custom:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Custom:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Legacy:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Legacy:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Shoulder:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Shoulder:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ShoulderKey:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ShoulderKey:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74AutoShoulder:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7AutoShoulder:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BaseDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BaseHeight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseHeight:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BaseSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74IdleSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74IdleDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ReadySide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadySide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ReadyDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadyDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74RunSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74RunDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SprintSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SprintDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74TacticalSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74TacticalDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalDistance:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74HUD:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7HUD:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Detail:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Detail:WOF"))
EndFunction

Function CopyIn74Page15() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Enable:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Preset:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Custom:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Custom:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Legacy:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Legacy:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Shoulder:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Shoulder:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ShoulderKey:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ShoulderKey:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7AutoShoulder:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74AutoShoulder:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BaseDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseHeight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BaseHeight:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BaseSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7IdleSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74IdleSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7IdleDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74IdleDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ReadySide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ReadySide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ReadyDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ReadyDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RunSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74RunSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RunDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74RunDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SprintSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SprintDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74TacticalSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74TacticalDistance:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7HUD:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74HUD:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Detail:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Detail:WOF"))
EndFunction

Function CopyOut74Page16() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74LimitX:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitX:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74LimitY:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitY:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74LimitZ:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitZ:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Collision:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Collision:WOF"))
EndFunction

Function CopyIn74Page16() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitX:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74LimitX:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitY:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74LimitY:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitZ:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74LimitZ:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Collision:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Collision:WOF"))
EndFunction

Function CopyOut74Page17() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Side:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Side:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Forward:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Forward:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Vertical:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Vertical:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Accel:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Accel:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Stop:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Stop:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Rebound:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rebound:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Turn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Turn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Distance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Distance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Model:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Model:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74HorizontalMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7HorizontalMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74VerticalMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7VerticalMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74DepthMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7DepthMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74StopMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7StopMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74WalkBob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WalkBob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Bob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Bob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SprintBob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintBob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74TacticalBob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalBob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Pelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Pelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Landing:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Landing:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Period:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Period:WOF"))
EndFunction

Function CopyIn74Page17() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Side:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Side:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Forward:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Forward:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Vertical:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Vertical:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Accel:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Accel:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Stop:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Stop:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Rebound:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Rebound:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Turn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Turn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Distance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Distance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Model:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Model:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7HorizontalMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74HorizontalMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7VerticalMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74VerticalMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7DepthMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74DepthMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7StopMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74StopMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7WalkBob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74WalkBob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Bob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Bob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintBob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SprintBob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalBob:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74TacticalBob:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Pelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Pelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Landing:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Landing:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Period:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Period:WOF"))
EndFunction

Function CopyOut74Page18() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Reload:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Reload:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Weight:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Weight:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74WeightInfluence:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WeightInfluence:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GainGeneral:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainGeneral:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GainPistol:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainPistol:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GainSMG:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSMG:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GainRifle:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainRifle:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GainShotgun:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainShotgun:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GainSniper:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSniper:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GainHeavy:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainHeavy:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Slide:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Slide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SlideSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SlideDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SlideDrop:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDrop:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SlideDelay:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDelay:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74RiseDelay:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseDelay:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SlideSideLag:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSideLag:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74SlideStability:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideStability:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Rise:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rise:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74RiseBounce:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseBounce:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74FOV:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7FOV:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74FOVRun:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FOVRun:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74FOVSprint:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FOVSprint:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74FOVTactical:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FOVTactical:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74FOVSlide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FOVSlide:WOF"))
EndFunction

Function CopyIn74Page18() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Reload:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Reload:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Weight:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Weight:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7WeightInfluence:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74WeightInfluence:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainGeneral:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GainGeneral:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainPistol:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GainPistol:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainSMG:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GainSMG:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainRifle:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GainRifle:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainShotgun:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GainShotgun:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainSniper:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GainSniper:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainHeavy:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GainHeavy:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Slide:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Slide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SlideSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SlideDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDrop:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SlideDrop:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDelay:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SlideDelay:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RiseDelay:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74RiseDelay:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideSideLag:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SlideSideLag:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideStability:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74SlideStability:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Rise:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Rise:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RiseBounce:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74RiseBounce:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7FOV:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74FOV:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVRun:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74FOVRun:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVSprint:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74FOVSprint:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVTactical:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74FOVTactical:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVSlide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74FOVSlide:WOF"))
EndFunction

Function CopyOut74Page19() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Composition:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74CharScale:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7CharScale:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74AspectAuto:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7AspectAuto:WOF"))
EndFunction

Function CopyIn74Page19() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Composition:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7CharScale:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74CharScale:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7AspectAuto:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74AspectAuto:WOF"))
EndFunction

Function CopyOut74Page20() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSComposition:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSComposition:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSMin:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMin:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSZoom:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSZoom:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSIn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSIn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSOut:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSOut:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADS:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADS:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74FramingGuard:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7FramingGuard:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSHeight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSHeight:WOF"))
EndFunction

Function CopyIn74Page20() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSComposition:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSComposition:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSMin:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSMin:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSZoom:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSZoom:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSIn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSIn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSOut:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSOut:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADS:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADS:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7FramingGuard:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74FramingGuard:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSDistance:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSDistance:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSHeight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSHeight:WOF"))
EndFunction

Function CopyOut74Page21() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Calibrate:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Calibrate:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74CorrectHead:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7CorrectHead:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74CorrectShoulder:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7CorrectShoulder:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74CorrectionMax:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7CorrectionMax:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74CorrectionMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7CorrectionMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Deadzone:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Deadzone:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74CompositionHUD:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7CompositionHUD:WOF"))
EndFunction

Function CopyIn74Page21() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Calibrate:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Calibrate:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7CorrectHead:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74CorrectHead:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7CorrectShoulder:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74CorrectShoulder:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7CorrectionMax:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74CorrectionMax:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7CorrectionMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74CorrectionMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Deadzone:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Deadzone:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7CompositionHUD:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74CompositionHUD:WOF"))
EndFunction

Function CopyOut74Page22() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Look74:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74PreventCenter:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7PreventCenter:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ADSMicro:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMicro:WOF"))
EndFunction

Function CopyIn74Page22() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Look74:WOF"))
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7PreventCenter:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74PreventCenter:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSMicro:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ADSMicro:WOF"))
EndFunction

Function CopyOut74Page23() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74Breath:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Breath:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MicroSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MicroUp:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroUp:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74FootImpulse:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FootImpulse:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ImpactMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ImpactMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassFrequency:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFrequency:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassDamping:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassDamping:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassLag:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassLag:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassAccel:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassAccel:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassStop:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassStop:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassTurn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassTurn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassFoot:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFoot:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74MassRecovery:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassRecovery:WOF"))
EndFunction

Function CopyIn74Page23() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Breath:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74Breath:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MicroSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MicroSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MicroUp:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MicroUp:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FootImpulse:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74FootImpulse:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ImpactMs:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ImpactMs:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassFrequency:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassFrequency:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassDamping:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassDamping:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassLag:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassLag:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassAccel:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassAccel:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassStop:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassStop:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassTurn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassTurn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassFoot:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassFoot:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassRecovery:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74MassRecovery:WOF"))
EndFunction

Function CopyOut74Page24() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BonePreset:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneMode:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneMode:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneGain:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneGain:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneX:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneX:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneY:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneY:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneZ:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneZ:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRotate:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotate:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRhythm:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRhythm:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneADS:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneADS:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneFilter:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneFilter:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneLimit:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneLimit:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRoll:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRoll:WOF"))
EndFunction

Function CopyIn74Page24() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BonePreset:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneMode:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneMode:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneGain:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneGain:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneX:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneX:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneY:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneY:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneZ:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneZ:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotate:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRotate:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRhythm:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRhythm:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneADS:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneADS:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneFilter:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneFilter:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneLimit:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneLimit:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRoll:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRoll:WOF"))
EndFunction

Function CopyOut74Page25() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BonePosPelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosPelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRotPelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotPelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BonePosSpine1:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine1:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRotSpine1:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine1:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BonePosSpine2:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine2:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRotSpine2:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine2:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BonePosNeck:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosNeck:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRotNeck:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotNeck:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BonePosLeft:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosLeft:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRotLeft:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotLeft:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BonePosRight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosRight:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74BoneRotRight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotRight:WOF"))
EndFunction

Function CopyIn74Page25() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosPelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BonePosPelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotPelvis:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRotPelvis:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine1:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BonePosSpine1:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine1:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRotSpine1:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine2:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BonePosSpine2:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine2:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRotSpine2:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosNeck:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BonePosNeck:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotNeck:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRotNeck:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosLeft:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BonePosLeft:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotLeft:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRotLeft:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosRight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BonePosRight:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotRight:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74BoneRotRight:WOF"))
EndFunction

Function CopyOut74Page26() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74GunEnable:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bCam7GunEnable:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunPreset:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74ShotImpulse:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ShotImpulse:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunVertical:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunVertical:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunBack:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBack:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunRoll:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunRoll:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunAbsorb:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAbsorb:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunReturn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReturn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunDown:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunDown:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunTail:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunTail:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunADS:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunADS:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunBone:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBone:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunReload:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReload:WOF"))
EndFunction

Function CopyIn74Page26() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7GunEnable:WOF", MCM.GetModSettingBool("WastelandOmnimovement", "bStore74GunEnable:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunPreset:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ShotImpulse:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74ShotImpulse:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunVertical:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunVertical:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBack:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunBack:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSide:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunSide:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunRoll:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunRoll:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunAbsorb:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunAbsorb:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunReturn:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunReturn:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunDown:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunDown:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunTail:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunTail:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunADS:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunADS:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBone:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunBone:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunReload:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunReload:WOF"))
EndFunction

Function CopyOut74Page27() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunOverride:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunOverride:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunGeneral:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunGeneral:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunPistol:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPistol:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunSMG:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSMG:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunAssault:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAssault:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunShotgun:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunShotgun:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunSniper:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSniper:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunMG:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunMG:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunHeavy:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunHeavy:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunBattle:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBattle:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iStore74GunEnergy:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunEnergy:WOF"))
EndFunction

Function CopyIn74Page27() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunOverride:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunOverride:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunGeneral:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunGeneral:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunPistol:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunPistol:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSMG:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunSMG:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunAssault:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunAssault:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunShotgun:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunShotgun:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSniper:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunSniper:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunMG:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunMG:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunHeavy:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunHeavy:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBattle:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunBattle:WOF"))
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunEnergy:WOF", MCM.GetModSettingInt("WastelandOmnimovement", "iStore74GunEnergy:WOF"))
EndFunction

Function SaveCamera74() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Complete:WOF", false)
    CopyOut74Page15()
    CopyOut74Page16()
    CopyOut74Page17()
    CopyOut74Page18()
    CopyOut74Page19()
    CopyOut74Page20()
    CopyOut74Page21()
    CopyOut74Page22()
    CopyOut74Page23()
    CopyOut74Page24()
    CopyOut74Page25()
    CopyOut74Page26()
    CopyOut74Page27()
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74HasGun75:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bStore74Complete:WOF", true)
    Signal("bStore74Edge:WOF")
EndFunction

Function RestoreCamera74() Global
    if MCM.GetModSettingBool("WastelandOmnimovement", "bStore74Complete:WOF")
        CopyIn74Page15()
        CopyIn74Page16()
        CopyIn74Page17()
        CopyIn74Page18()
        CopyIn74Page19()
        CopyIn74Page20()
        CopyIn74Page21()
        CopyIn74Page22()
        CopyIn74Page23()
        CopyIn74Page24()
        CopyIn74Page25()
        CopyIn74Page26()
        CopyIn74Page27()
        if !MCM.GetModSettingBool("WastelandOmnimovement", "bStore74HasGun75:WOF")
            MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF", 7)
        endif
        Signal("bStore74Edge:WOF")
    endif
EndFunction

Function DefaultsCamera74() Global
    Defaults15()
    Defaults16()
    Defaults17()
    Defaults18()
    Defaults19()
    Defaults20()
    Defaults21()
    Defaults22()
    Defaults23()
    Defaults24()
    Defaults25()
    Defaults26()
    Defaults27()
    Signal("bReset22:WOF")
EndFunction

Bool Function SharePut8Batch0(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iSprintControl", MCM.GetModSettingInt("WastelandOmnimovement", "iSprintControl:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSpeed", (MCM.GetModSettingBool("WastelandOmnimovement", "bSpeed:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bOmni", (MCM.GetModSettingBool("WastelandOmnimovement", "bOmni:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bAnimation", (MCM.GetModSettingBool("WastelandOmnimovement", "bAnimation:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bInertia", (MCM.GetModSettingBool("WastelandOmnimovement", "bInertia:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iPreset", MCM.GetModSettingInt("WastelandOmnimovement", "iPreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iWalk", MCM.GetModSettingInt("WastelandOmnimovement", "iWalk:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCrouch", MCM.GetModSettingInt("WastelandOmnimovement", "iCrouch:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iADS", MCM.GetModSettingInt("WastelandOmnimovement", "iADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iRun", MCM.GetModSettingInt("WastelandOmnimovement", "iRun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSprint", MCM.GetModSettingInt("WastelandOmnimovement", "iSprint:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iTactical", MCM.GetModSettingInt("WastelandOmnimovement", "iTactical:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iDirectionMode", MCM.GetModSettingInt("WastelandOmnimovement", "iDirectionMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iRearMode", MCM.GetModSettingInt("WastelandOmnimovement", "iRearMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSmoothRear", (MCM.GetModSettingBool("WastelandOmnimovement", "bSmoothRear:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fRearRun", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearRun:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch1(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "fRearRunDiagonal", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearRunDiagonal:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRearSprint", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearSprint:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRearSprintDiagonal", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearSprintDiagonal:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRearTactical", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearTactical:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRearTacticalDiagonal", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearTacticalDiagonal:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSideGait", MCM.GetModSettingFloat("WastelandOmnimovement", "fSideGait:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fForward", MCM.GetModSettingFloat("WastelandOmnimovement", "fForward:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fForwardLeft", MCM.GetModSettingFloat("WastelandOmnimovement", "fForwardLeft:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fForwardRight", MCM.GetModSettingFloat("WastelandOmnimovement", "fForwardRight:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fLeft", MCM.GetModSettingFloat("WastelandOmnimovement", "fLeft:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRight", MCM.GetModSettingFloat("WastelandOmnimovement", "fRight:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fBackwardLeft", MCM.GetModSettingFloat("WastelandOmnimovement", "fBackwardLeft:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fBackwardRight", MCM.GetModSettingFloat("WastelandOmnimovement", "fBackwardRight:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fBackward", MCM.GetModSettingFloat("WastelandOmnimovement", "fBackward:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "bTactical", (MCM.GetModSettingBool("WastelandOmnimovement", "bTactical:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iDoubleTapMs", MCM.GetModSettingInt("WastelandOmnimovement", "iDoubleTapMs:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch2(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iAccelerationMs", MCM.GetModSettingInt("WastelandOmnimovement", "iAccelerationMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iDecelerationMs", MCM.GetModSettingInt("WastelandOmnimovement", "iDecelerationMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fRetention45", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention45:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRetention90", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention90:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRetention135", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention135:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRetention180", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention180:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fTurnStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fTurnStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "iTacticalInMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalInMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iTacticalOutMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalOutMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bPoseForward", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseForward:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bPoseFrontDiagonal", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseFrontDiagonal:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bPoseSide", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseSide:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bPoseRearDiagonal", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseRearDiagonal:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bPoseBackward", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseBackward:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bParentYaw", (MCM.GetModSettingBool("WastelandOmnimovement", "bParentYaw:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fPoseStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fPoseStrength:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch3(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iPoseSmoothingMs", MCM.GetModSettingInt("WastelandOmnimovement", "iPoseSmoothingMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iForwardHandoffMs", MCM.GetModSettingInt("WastelandOmnimovement", "iForwardHandoffMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bAP", (MCM.GetModSettingBool("WastelandOmnimovement", "bAP:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fNormalAP", MCM.GetModSettingFloat("WastelandOmnimovement", "fNormalAP:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fTacticalAP", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacticalAP:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fDuration", MCM.GetModSettingFloat("WastelandOmnimovement", "fDuration:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fCooldown", MCM.GetModSettingFloat("WastelandOmnimovement", "fCooldown:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "iExhaustion", MCM.GetModSettingInt("WastelandOmnimovement", "iExhaustion:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bAutoResume", (MCM.GetModSettingBool("WastelandOmnimovement", "bAutoResume:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlidePreset", MCM.GetModSettingInt("WastelandOmnimovement", "iSlidePreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideBrake", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideBrake:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideAPScale", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideAPScale:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideAutoTime", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAutoTime:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideScaleSprint", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideScaleSprint:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideScaleTactical", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideScaleTactical:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideSteering", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideSteering:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch4(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "bSlides", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlides:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideMode", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideOmni", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideOmni:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideMinimum", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMinimum:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlidePoseSmoothing", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlidePoseSmoothing:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideEntryBlendMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideEntryBlendMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideAnticipationMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideAnticipationMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideEntryCurve", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideEntryCurve:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideGlideMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideGlideMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iTacSlideGlideMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacSlideGlideMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSlideExitBlendMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideExitBlendMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideHip", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideHip:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideADS", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideADS:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideReload", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideReload:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideCancel", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideCancel:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideCancelTime", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCancelTime:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch5(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "bSlideJump", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideJump:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideAgain", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAgain:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideResume", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideResume:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideInitial", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideInitial:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideInherit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideInherit:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideTargetMeters", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideTargetMeters:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideCooldown", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCooldown:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideEnd", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideEnd:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideLimit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideLimit:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideTactical", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideTactical:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fTacSlideInitial", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideInitial:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fTacSlideTargetMeters", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideTargetMeters:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fTacSlideCooldown", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideCooldown:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideAP", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAP:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideCost", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCost:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch6(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "fTacSlideCost", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideCost:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "bSlideAudio", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAudio:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideMaster", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMaster:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideHit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideHit:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideMoving", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMoving:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideGear", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideGear:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideExit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideExit:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "iBodyMode63", MCM.GetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fStartGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fStartGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fStopGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fStopGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSideGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSideGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fTurnGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fTurnGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fCurveGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fCurveGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fPhaseGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fPhaseGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fFireRetain", MCM.GetModSettingFloat("WastelandOmnimovement", "fFireRetain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fReloadRetain", MCM.GetModSettingFloat("WastelandOmnimovement", "fReloadRetain:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch7(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "fSlideBodyGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideBodyGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fTorsoLimit", MCM.GetModSettingFloat("WastelandOmnimovement", "fTorsoLimit:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "iPelvisHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iPelvisHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSpine1HalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSpine1HalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSpine2HalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSpine2HalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLeftClavicleHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iLeftClavicleHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iRightClavicleHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iRightClavicleHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iNeckHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iNeckHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fPelvisGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fPelvisGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSpine1Gain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSpine1Gain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSpine2Gain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSpine2Gain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fLeftClavicleGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fLeftClavicleGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRightClavicleGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fRightClavicleGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fNeckGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fNeckGain:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fBodyStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fBodyStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "bAdvancedInertialization", (MCM.GetModSettingBool("WastelandOmnimovement", "bAdvancedInertialization:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch8(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "bAccelerationLean", (MCM.GetModSettingBool("WastelandOmnimovement", "bAccelerationLean:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bDecelerationLean", (MCM.GetModSettingBool("WastelandOmnimovement", "bDecelerationLean:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bDirectionalLean", (MCM.GetModSettingBool("WastelandOmnimovement", "bDirectionalLean:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bTurnInertia", (MCM.GetModSettingBool("WastelandOmnimovement", "bTurnInertia:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bShoulderInertia", (MCM.GetModSettingBool("WastelandOmnimovement", "bShoulderInertia:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bWeaponWeight", (MCM.GetModSettingBool("WastelandOmnimovement", "bWeaponWeight:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bHeadStabilization", (MCM.GetModSettingBool("WastelandOmnimovement", "bHeadStabilization:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "fADSMotionStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fADSMotionStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fSlideTransitionStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideTransitionStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fRecoveryStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fRecoveryStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "bLabBody", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabBody:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bLabLive", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabLive:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bLabIndependent", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bLabSync", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabSync:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bLabPhase", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabPhase:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bLabActions", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabActions:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch9(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "fLabTiming", MCM.GetModSettingFloat("WastelandOmnimovement", "fLabTiming:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "fLabDamping", MCM.GetModSettingFloat("WastelandOmnimovement", "fLabDamping:WOF"))
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabGlobal", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabPelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabSpine1", MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabSpine2", MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabNeck", MCM.GetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabLeft", MCM.GetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabRight", MCM.GetModSettingInt("WastelandOmnimovement", "iLabRight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainWalk", MCM.GetModSettingInt("WastelandOmnimovement", "iGainWalk:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainRun", MCM.GetModSettingInt("WastelandOmnimovement", "iGainRun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainSprint", MCM.GetModSettingInt("WastelandOmnimovement", "iGainSprint:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainLaunch", MCM.GetModSettingInt("WastelandOmnimovement", "iGainLaunch:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainStop", MCM.GetModSettingInt("WastelandOmnimovement", "iGainStop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainLateral", MCM.GetModSettingInt("WastelandOmnimovement", "iGainLateral:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainReverse", MCM.GetModSettingInt("WastelandOmnimovement", "iGainReverse:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch10(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iGainCircle", MCM.GetModSettingInt("WastelandOmnimovement", "iGainCircle:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainEntry", MCM.GetModSettingInt("WastelandOmnimovement", "iGainEntry:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainGlide", MCM.GetModSettingInt("WastelandOmnimovement", "iGainGlide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainRise", MCM.GetModSettingInt("WastelandOmnimovement", "iGainRise:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainADS", MCM.GetModSettingInt("WastelandOmnimovement", "iGainADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainFire", MCM.GetModSettingInt("WastelandOmnimovement", "iGainFire:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iGainReload", MCM.GetModSettingInt("WastelandOmnimovement", "iGainReload:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bLabCustom", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabCustom:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iLabApplied", MCM.GetModSettingInt("WastelandOmnimovement", "iLabApplied:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSprintBuffer", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iSprintBufferMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iTacticalBufferMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSprintHoldRetry", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintHoldRetry:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSprintRapid", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintRapid:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bSprintAfterSlide", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintAfterSlide:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bCam7Enable", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch11(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7Preset", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Custom", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Custom:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Side", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Side:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Forward", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Forward:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Accel", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Accel:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Vertical", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Vertical:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Stop", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Stop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Turn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Turn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Distance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Distance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Bob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Bob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SprintBob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintBob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bCam7Slide", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Slide:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Rise", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rise:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADS", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bCam7Weight", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Weight:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7WeightInfluence", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WeightInfluence:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch12(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7HorizontalMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7HorizontalMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7VerticalMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7VerticalMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7DepthMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7DepthMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7StopMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7StopMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7LimitX", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitX:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7LimitY", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitY:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7LimitZ", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitZ:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bCam7AutoShoulder", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7AutoShoulder:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Composition", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSComposition", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSComposition:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7CharScale", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7CharScale:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSMin", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMin:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSZoom", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSZoom:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSIn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSIn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSOut", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSOut:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Shoulder", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Shoulder:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch13(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7BaseDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BaseHeight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseHeight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BaseSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7IdleSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ReadySide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadySide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7RunSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SprintSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7TacticalSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SlideSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7IdleDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ReadyDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadyDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7RunDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SprintDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7TacticalDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SlideDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDistance:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch14(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7ADSDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSHeight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSHeight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7WalkBob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WalkBob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7TacticalBob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalBob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Period", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Period:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Pelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Pelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Landing", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Landing:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Rebound", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rebound:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Reload", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Reload:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SlideDrop", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDrop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SlideDelay", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDelay:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SlideSideLag", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSideLag:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7SlideStability", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideStability:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7RiseDelay", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseDelay:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7RiseBounce", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseBounce:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Model", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Model:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch15(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7GainGeneral", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainGeneral:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GainPistol", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainPistol:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GainSMG", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSMG:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GainRifle", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainRifle:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GainShotgun", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainShotgun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GainSniper", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSniper:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GainHeavy", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainHeavy:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Look74", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7Breath", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Breath:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7FootImpulse", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FootImpulse:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MicroSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MicroUp", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroUp:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ShotImpulse", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ShotImpulse:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ADSMicro", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMicro:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7ImpactMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ImpactMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MassFrequency", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFrequency:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch16(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7MassDamping", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassDamping:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MassLag", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassLag:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MassAccel", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassAccel:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MassStop", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassStop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MassTurn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassTurn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MassFoot", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFoot:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7MassRecovery", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassRecovery:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BonePreset", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneMode", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneGain", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneGain:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BonePosPelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosPelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRotPelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotPelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BonePosSpine1", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine1:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRotSpine1", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine1:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BonePosSpine2", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine2:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRotSpine2", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine2:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch17(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7BonePosNeck", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosNeck:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRotNeck", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotNeck:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BonePosLeft", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosLeft:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRotLeft", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotLeft:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BonePosRight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosRight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRotRight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotRight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneX", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneX:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneY", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneY:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneZ", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneZ:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRotate", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotate:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRhythm", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRhythm:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneADS", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneFilter", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneFilter:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneLimit", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneLimit:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7BoneRoll", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRoll:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bCam7GunEnable", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7GunEnable:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch18(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7GunPreset", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunOverride", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunOverride:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunVertical", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunVertical:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunBack", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBack:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunRoll", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunRoll:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunAbsorb", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAbsorb:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunReturn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReturn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunDown", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunDown:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunTail", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunTail:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunADS", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunBone", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBone:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunReload", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReload:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunGeneral", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunGeneral:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunPistol", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPistol:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunSMG", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSMG:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8Batch19(Int tx) Global
    Bool ok = true
    if !WOFShare.Put(tx, "iCam7GunAssault", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAssault:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunShotgun", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunShotgun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunSniper", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSniper:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunMG", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunMG:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunHeavy", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunHeavy:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunBattle", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBattle:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "iCam7GunEnergy", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunEnergy:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Put(tx, "bMotionTransitions", (MCM.GetModSettingBool("WastelandOmnimovement", "bMotionTransitions:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function SharePut8(Int tx) Global
    Bool ok = true
    if !SharePut8Batch0(tx)
        ok = false
    endif
    if !SharePut8Batch1(tx)
        ok = false
    endif
    if !SharePut8Batch2(tx)
        ok = false
    endif
    if !SharePut8Batch3(tx)
        ok = false
    endif
    if !SharePut8Batch4(tx)
        ok = false
    endif
    if !SharePut8Batch5(tx)
        ok = false
    endif
    if !SharePut8Batch6(tx)
        ok = false
    endif
    if !SharePut8Batch7(tx)
        ok = false
    endif
    if !SharePut8Batch8(tx)
        ok = false
    endif
    if !SharePut8Batch9(tx)
        ok = false
    endif
    if !SharePut8Batch10(tx)
        ok = false
    endif
    if !SharePut8Batch11(tx)
        ok = false
    endif
    if !SharePut8Batch12(tx)
        ok = false
    endif
    if !SharePut8Batch13(tx)
        ok = false
    endif
    if !SharePut8Batch14(tx)
        ok = false
    endif
    if !SharePut8Batch15(tx)
        ok = false
    endif
    if !SharePut8Batch16(tx)
        ok = false
    endif
    if !SharePut8Batch17(tx)
        ok = false
    endif
    if !SharePut8Batch18(tx)
        ok = false
    endif
    if !SharePut8Batch19(tx)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch0(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iSprintControl")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSprintControl:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSprintControl:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bSpeed")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSpeed:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSpeed:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bOmni")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bOmni:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bOmni:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bAnimation")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bAnimation:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bAnimation:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bInertia")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bInertia:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bInertia:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iPreset")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iPreset:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iPreset:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iWalk")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iWalk:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iWalk:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCrouch")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCrouch:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCrouch:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iADS")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iADS:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iADS:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iRun")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iRun:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iRun:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSprint")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSprint:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSprint:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iTactical")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iTactical:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iTactical:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iDirectionMode")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iDirectionMode:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iDirectionMode:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iRearMode")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iRearMode:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iRearMode:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bSmoothRear")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSmoothRear:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSmoothRear:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fRearRun")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRearRun:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRearRun:WOF", target)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch1(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "fRearRunDiagonal")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRearRunDiagonal:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRearRunDiagonal:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRearSprint")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRearSprint:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRearSprint:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRearSprintDiagonal")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRearSprintDiagonal:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRearSprintDiagonal:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRearTactical")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRearTactical:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRearTactical:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRearTacticalDiagonal")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRearTacticalDiagonal:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRearTacticalDiagonal:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSideGait")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSideGait:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSideGait:WOF", target)
    endif
    target = WOFShare.Read(tx, "fForward")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fForward:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fForward:WOF", target)
    endif
    target = WOFShare.Read(tx, "fForwardLeft")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fForwardLeft:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fForwardLeft:WOF", target)
    endif
    target = WOFShare.Read(tx, "fForwardRight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fForwardRight:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fForwardRight:WOF", target)
    endif
    target = WOFShare.Read(tx, "fLeft")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fLeft:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fLeft:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRight:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRight:WOF", target)
    endif
    target = WOFShare.Read(tx, "fBackwardLeft")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fBackwardLeft:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fBackwardLeft:WOF", target)
    endif
    target = WOFShare.Read(tx, "fBackwardRight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fBackwardRight:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fBackwardRight:WOF", target)
    endif
    target = WOFShare.Read(tx, "fBackward")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fBackward:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fBackward:WOF", target)
    endif
    target = WOFShare.Read(tx, "bTactical")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bTactical:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bTactical:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iDoubleTapMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iDoubleTapMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iDoubleTapMs:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch2(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iAccelerationMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iAccelerationMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iAccelerationMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iDecelerationMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iDecelerationMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iDecelerationMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "fRetention45")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention45:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention45:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRetention90")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention90:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention90:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRetention135")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention135:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention135:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRetention180")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention180:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention180:WOF", target)
    endif
    target = WOFShare.Read(tx, "fTurnStrength")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTurnStrength:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTurnStrength:WOF", target)
    endif
    target = WOFShare.Read(tx, "iTacticalInMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalInMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalInMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iTacticalOutMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalOutMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalOutMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bPoseForward")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseForward:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bPoseForward:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bPoseFrontDiagonal")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseFrontDiagonal:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bPoseFrontDiagonal:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bPoseSide")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseSide:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bPoseSide:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bPoseRearDiagonal")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseRearDiagonal:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bPoseRearDiagonal:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bPoseBackward")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseBackward:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bPoseBackward:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bParentYaw")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bParentYaw:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bParentYaw:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fPoseStrength")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fPoseStrength:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fPoseStrength:WOF", target)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch3(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iPoseSmoothingMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iPoseSmoothingMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iPoseSmoothingMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iForwardHandoffMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iForwardHandoffMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iForwardHandoffMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bAP")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bAP:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bAP:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fNormalAP")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fNormalAP:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fNormalAP:WOF", target)
    endif
    target = WOFShare.Read(tx, "fTacticalAP")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTacticalAP:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTacticalAP:WOF", target)
    endif
    target = WOFShare.Read(tx, "fDuration")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fDuration:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fDuration:WOF", target)
    endif
    target = WOFShare.Read(tx, "fCooldown")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fCooldown:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fCooldown:WOF", target)
    endif
    target = WOFShare.Read(tx, "iExhaustion")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iExhaustion:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iExhaustion:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bAutoResume")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bAutoResume:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bAutoResume:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iSlidePreset")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlidePreset:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlidePreset:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSlideBrake")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideBrake:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideBrake:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSlideAPScale")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideAPScale:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideAPScale:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bSlideAutoTime")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAutoTime:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAutoTime:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSlideScaleSprint")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideScaleSprint:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideScaleSprint:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSlideScaleTactical")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideScaleTactical:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideScaleTactical:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iSlideSteering")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideSteering:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideSteering:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch4(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "bSlides")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlides:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlides:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iSlideMode")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideMode:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideMode:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bSlideOmni")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideOmni:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideOmni:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fSlideMinimum")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMinimum:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideMinimum:WOF", target)
    endif
    target = WOFShare.Read(tx, "bSlidePoseSmoothing")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlidePoseSmoothing:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlidePoseSmoothing:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iSlideEntryBlendMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideEntryBlendMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideEntryBlendMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSlideAnticipationMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideAnticipationMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideAnticipationMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSlideEntryCurve")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideEntryCurve:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideEntryCurve:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSlideGlideMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideGlideMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideGlideMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iTacSlideGlideMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iTacSlideGlideMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iTacSlideGlideMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSlideExitBlendMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSlideExitBlendMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSlideExitBlendMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bSlideHip")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideHip:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideHip:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSlideADS")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideADS:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideADS:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSlideReload")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideReload:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideReload:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSlideCancel")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideCancel:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideCancel:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fSlideCancelTime")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCancelTime:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideCancelTime:WOF", target)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch5(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "bSlideJump")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideJump:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideJump:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSlideAgain")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAgain:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAgain:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSlideResume")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideResume:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideResume:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fSlideInitial")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideInitial:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideInitial:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideInherit")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideInherit:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideInherit:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideTargetMeters")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideTargetMeters:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideTargetMeters:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideCooldown")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCooldown:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideCooldown:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideEnd")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideEnd:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideEnd:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideLimit")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideLimit:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideLimit:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideStrength")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideStrength:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideStrength:WOF", target)
    endif
    target = WOFShare.Read(tx, "bSlideTactical")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideTactical:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideTactical:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fTacSlideInitial")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideInitial:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideInitial:WOF", target)
    endif
    target = WOFShare.Read(tx, "fTacSlideTargetMeters")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideTargetMeters:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideTargetMeters:WOF", target)
    endif
    target = WOFShare.Read(tx, "fTacSlideCooldown")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideCooldown:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideCooldown:WOF", target)
    endif
    target = WOFShare.Read(tx, "bSlideAP")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAP:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAP:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fSlideCost")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCost:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideCost:WOF", target)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch6(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "fTacSlideCost")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideCost:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideCost:WOF", target)
    endif
    target = WOFShare.Read(tx, "bSlideAudio")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAudio:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAudio:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fSlideMaster")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMaster:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideMaster:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideHit")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideHit:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideHit:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideMoving")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMoving:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideMoving:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideGear")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideGear:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideGear:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideExit")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideExit:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideExit:WOF", target)
    endif
    target = WOFShare.Read(tx, "iBodyMode63")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "fStartGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fStartGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fStartGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fStopGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fStopGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fStopGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSideGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSideGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSideGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fTurnGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTurnGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTurnGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fCurveGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fCurveGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fCurveGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fPhaseGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fPhaseGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fPhaseGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fFireRetain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fFireRetain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fFireRetain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fReloadRetain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fReloadRetain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fReloadRetain:WOF", target)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch7(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "fSlideBodyGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideBodyGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideBodyGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fTorsoLimit")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fTorsoLimit:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fTorsoLimit:WOF", target)
    endif
    target = WOFShare.Read(tx, "iPelvisHalfMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iPelvisHalfMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iPelvisHalfMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSpine1HalfMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSpine1HalfMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSpine1HalfMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iSpine2HalfMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSpine2HalfMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSpine2HalfMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iLeftClavicleHalfMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLeftClavicleHalfMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLeftClavicleHalfMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iRightClavicleHalfMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iRightClavicleHalfMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iRightClavicleHalfMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iNeckHalfMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iNeckHalfMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iNeckHalfMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "fPelvisGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fPelvisGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fPelvisGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSpine1Gain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSpine1Gain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSpine1Gain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSpine2Gain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSpine2Gain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSpine2Gain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fLeftClavicleGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fLeftClavicleGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fLeftClavicleGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRightClavicleGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRightClavicleGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRightClavicleGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fNeckGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fNeckGain:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fNeckGain:WOF", target)
    endif
    target = WOFShare.Read(tx, "fBodyStrength")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fBodyStrength:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fBodyStrength:WOF", target)
    endif
    target = WOFShare.Read(tx, "bAdvancedInertialization")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bAdvancedInertialization:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bAdvancedInertialization:WOF", (target as Int) as Bool)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch8(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "bAccelerationLean")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bAccelerationLean:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bAccelerationLean:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bDecelerationLean")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bDecelerationLean:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bDecelerationLean:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bDirectionalLean")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bDirectionalLean:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bDirectionalLean:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bTurnInertia")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bTurnInertia:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bTurnInertia:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bShoulderInertia")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bShoulderInertia:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bShoulderInertia:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bWeaponWeight")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bWeaponWeight:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bWeaponWeight:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bHeadStabilization")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bHeadStabilization:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bHeadStabilization:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "fADSMotionStrength")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fADSMotionStrength:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fADSMotionStrength:WOF", target)
    endif
    target = WOFShare.Read(tx, "fSlideTransitionStrength")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideTransitionStrength:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideTransitionStrength:WOF", target)
    endif
    target = WOFShare.Read(tx, "fRecoveryStrength")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fRecoveryStrength:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fRecoveryStrength:WOF", target)
    endif
    target = WOFShare.Read(tx, "bLabBody")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bLabBody:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabBody:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bLabLive")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bLabLive:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabLive:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bLabIndependent")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bLabSync")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bLabSync:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabSync:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bLabPhase")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bLabPhase:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabPhase:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bLabActions")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bLabActions:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabActions:WOF", (target as Int) as Bool)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch9(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "fLabTiming")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fLabTiming:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fLabTiming:WOF", target)
    endif
    target = WOFShare.Read(tx, "fLabDamping")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingFloat("WastelandOmnimovement", "fLabDamping:WOF")
        MCM.SetModSettingFloat("WastelandOmnimovement", "fLabDamping:WOF", target)
    endif
    target = WOFShare.Read(tx, "iLabGlobal")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iLabPelvis")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iLabSpine1")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iLabSpine2")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iLabNeck")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iLabLeft")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iLabRight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabRight:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabRight:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainWalk")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainWalk:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainWalk:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainRun")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainRun:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainRun:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainSprint")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainSprint:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainSprint:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainLaunch")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainLaunch:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainLaunch:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainStop")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainStop:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainStop:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainLateral")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainLateral:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainLateral:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainReverse")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainReverse:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainReverse:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch10(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iGainCircle")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainCircle:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainCircle:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainEntry")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainEntry:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainEntry:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainGlide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainGlide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainGlide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainRise")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainRise:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainRise:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainADS")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainADS:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainADS:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainFire")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainFire:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainFire:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iGainReload")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iGainReload:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iGainReload:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bLabCustom")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bLabCustom:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bLabCustom:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iLabApplied")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iLabApplied:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iLabApplied:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bSprintBuffer")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iSprintBufferMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iTacticalBufferMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bSprintHoldRetry")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintHoldRetry:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSprintHoldRetry:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSprintRapid")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintRapid:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSprintRapid:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bSprintAfterSlide")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintAfterSlide:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bSprintAfterSlide:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "bCam7Enable")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF", (target as Int) as Bool)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch11(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7Preset")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Custom")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Custom:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Custom:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Side")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Side:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Side:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Forward")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Forward:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Forward:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Accel")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Accel:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Accel:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Vertical")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Vertical:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Vertical:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Stop")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Stop:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Stop:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Turn")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Turn:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Turn:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Distance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Distance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Distance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Bob")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Bob:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Bob:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SprintBob")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintBob:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintBob:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bCam7Slide")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Slide:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Slide:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iCam7Rise")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rise:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Rise:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADS")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADS:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADS:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bCam7Weight")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Weight:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Weight:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iCam7WeightInfluence")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WeightInfluence:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7WeightInfluence:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch12(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7HorizontalMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7HorizontalMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7HorizontalMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7VerticalMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7VerticalMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7VerticalMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7DepthMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7DepthMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7DepthMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7StopMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7StopMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7StopMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7LimitX")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitX:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitX:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7LimitY")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitY:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitY:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7LimitZ")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitZ:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitZ:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bCam7AutoShoulder")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7AutoShoulder:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bCam7AutoShoulder:WOF", (target as Int) as Bool)
    endif
    target = WOFShare.Read(tx, "iCam7Composition")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSComposition")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSComposition:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSComposition:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7CharScale")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7CharScale:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7CharScale:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSMin")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMin:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSMin:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSZoom")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSZoom:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSZoom:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSIn")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSIn:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSIn:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSOut")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSOut:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSOut:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Shoulder")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Shoulder:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Shoulder:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch13(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7BaseDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseDistance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BaseHeight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseHeight:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseHeight:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BaseSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7IdleSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7IdleSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ReadySide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadySide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ReadySide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7RunSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RunSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SprintSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7TacticalSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SlideSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7IdleDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7IdleDistance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ReadyDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadyDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ReadyDistance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7RunDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RunDistance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SprintDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintDistance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7TacticalDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalDistance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SlideDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDistance:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch14(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7ADSDistance")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSDistance:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSDistance:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSHeight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSHeight:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSHeight:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7WalkBob")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WalkBob:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7WalkBob:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7TacticalBob")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalBob:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalBob:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Period")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Period:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Period:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Pelvis")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Pelvis:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Pelvis:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Landing")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Landing:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Landing:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Rebound")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rebound:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Rebound:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Reload")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Reload:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Reload:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SlideDrop")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDrop:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDrop:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SlideDelay")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDelay:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDelay:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SlideSideLag")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSideLag:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideSideLag:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7SlideStability")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideStability:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideStability:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7RiseDelay")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseDelay:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RiseDelay:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7RiseBounce")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseBounce:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RiseBounce:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Model")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Model:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Model:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch15(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7GainGeneral")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainGeneral:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainGeneral:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GainPistol")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainPistol:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainPistol:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GainSMG")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSMG:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainSMG:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GainRifle")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainRifle:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainRifle:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GainShotgun")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainShotgun:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainShotgun:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GainSniper")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSniper:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainSniper:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GainHeavy")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainHeavy:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainHeavy:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Look74")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7Breath")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Breath:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Breath:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7FootImpulse")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FootImpulse:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FootImpulse:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MicroSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MicroSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MicroUp")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroUp:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MicroUp:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ShotImpulse")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ShotImpulse:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ShotImpulse:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ADSMicro")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMicro:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSMicro:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7ImpactMs")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ImpactMs:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ImpactMs:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MassFrequency")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFrequency:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassFrequency:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch16(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7MassDamping")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassDamping:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassDamping:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MassLag")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassLag:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassLag:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MassAccel")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassAccel:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassAccel:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MassStop")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassStop:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassStop:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MassTurn")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassTurn:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassTurn:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MassFoot")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFoot:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassFoot:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7MassRecovery")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassRecovery:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassRecovery:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BonePreset")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneMode")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneMode:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneMode:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneGain")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneGain:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneGain:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BonePosPelvis")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosPelvis:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosPelvis:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRotPelvis")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotPelvis:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotPelvis:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BonePosSpine1")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine1:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine1:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRotSpine1")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine1:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine1:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BonePosSpine2")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine2:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine2:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRotSpine2")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine2:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine2:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch17(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7BonePosNeck")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosNeck:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosNeck:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRotNeck")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotNeck:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotNeck:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BonePosLeft")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosLeft:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosLeft:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRotLeft")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotLeft:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotLeft:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BonePosRight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosRight:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosRight:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRotRight")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotRight:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotRight:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneX")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneX:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneX:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneY")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneY:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneY:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneZ")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneZ:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneZ:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRotate")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotate:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotate:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRhythm")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRhythm:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRhythm:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneADS")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneADS:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneADS:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneFilter")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneFilter:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneFilter:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneLimit")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneLimit:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneLimit:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7BoneRoll")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRoll:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRoll:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bCam7GunEnable")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7GunEnable:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bCam7GunEnable:WOF", (target as Int) as Bool)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch18(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7GunPreset")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunOverride")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunOverride:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunOverride:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunVertical")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunVertical:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunVertical:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunBack")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBack:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBack:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunSide")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSide:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSide:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunRoll")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunRoll:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunRoll:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunAbsorb")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAbsorb:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunAbsorb:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunReturn")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReturn:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunReturn:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunDown")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunDown:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunDown:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunTail")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunTail:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunTail:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunADS")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunADS:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunADS:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunBone")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBone:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBone:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunReload")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReload:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunReload:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunGeneral")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunGeneral:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunGeneral:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunPistol")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPistol:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunPistol:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunSMG")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSMG:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSMG:WOF", target as Int)
    endif
    return ok
EndFunction

Bool Function ShareApply8Batch19(Int tx) Global
    Bool ok = true
    Float target
    target = WOFShare.Read(tx, "iCam7GunAssault")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAssault:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunAssault:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunShotgun")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunShotgun:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunShotgun:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunSniper")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSniper:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSniper:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunMG")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunMG:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunMG:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunHeavy")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunHeavy:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunHeavy:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunBattle")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBattle:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBattle:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "iCam7GunEnergy")
    if target == -999999.0
        ok = false
    elseif target != MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunEnergy:WOF") as Float
        MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunEnergy:WOF", target as Int)
    endif
    target = WOFShare.Read(tx, "bMotionTransitions")
    if target == -999999.0
        ok = false
    elseif target != (MCM.GetModSettingBool("WastelandOmnimovement", "bMotionTransitions:WOF") as Int) as Float
        MCM.SetModSettingBool("WastelandOmnimovement", "bMotionTransitions:WOF", (target as Int) as Bool)
    endif
    return ok
EndFunction

Bool Function ShareApply8(Int tx) Global
    Bool ok = true
    if !ShareApply8Batch0(tx)
        ok = false
    endif
    if !ShareApply8Batch1(tx)
        ok = false
    endif
    if !ShareApply8Batch2(tx)
        ok = false
    endif
    if !ShareApply8Batch3(tx)
        ok = false
    endif
    if !ShareApply8Batch4(tx)
        ok = false
    endif
    if !ShareApply8Batch5(tx)
        ok = false
    endif
    if !ShareApply8Batch6(tx)
        ok = false
    endif
    if !ShareApply8Batch7(tx)
        ok = false
    endif
    if !ShareApply8Batch8(tx)
        ok = false
    endif
    if !ShareApply8Batch9(tx)
        ok = false
    endif
    if !ShareApply8Batch10(tx)
        ok = false
    endif
    if !ShareApply8Batch11(tx)
        ok = false
    endif
    if !ShareApply8Batch12(tx)
        ok = false
    endif
    if !ShareApply8Batch13(tx)
        ok = false
    endif
    if !ShareApply8Batch14(tx)
        ok = false
    endif
    if !ShareApply8Batch15(tx)
        ok = false
    endif
    if !ShareApply8Batch16(tx)
        ok = false
    endif
    if !ShareApply8Batch17(tx)
        ok = false
    endif
    if !ShareApply8Batch18(tx)
        ok = false
    endif
    if !ShareApply8Batch19(tx)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch0(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iSprintControl", MCM.GetModSettingInt("WastelandOmnimovement", "iSprintControl:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSpeed", (MCM.GetModSettingBool("WastelandOmnimovement", "bSpeed:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bOmni", (MCM.GetModSettingBool("WastelandOmnimovement", "bOmni:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bAnimation", (MCM.GetModSettingBool("WastelandOmnimovement", "bAnimation:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bInertia", (MCM.GetModSettingBool("WastelandOmnimovement", "bInertia:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iPreset", MCM.GetModSettingInt("WastelandOmnimovement", "iPreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iWalk", MCM.GetModSettingInt("WastelandOmnimovement", "iWalk:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCrouch", MCM.GetModSettingInt("WastelandOmnimovement", "iCrouch:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iADS", MCM.GetModSettingInt("WastelandOmnimovement", "iADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iRun", MCM.GetModSettingInt("WastelandOmnimovement", "iRun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSprint", MCM.GetModSettingInt("WastelandOmnimovement", "iSprint:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iTactical", MCM.GetModSettingInt("WastelandOmnimovement", "iTactical:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iDirectionMode", MCM.GetModSettingInt("WastelandOmnimovement", "iDirectionMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iRearMode", MCM.GetModSettingInt("WastelandOmnimovement", "iRearMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSmoothRear", (MCM.GetModSettingBool("WastelandOmnimovement", "bSmoothRear:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fRearRun", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearRun:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch1(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "fRearRunDiagonal", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearRunDiagonal:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRearSprint", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearSprint:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRearSprintDiagonal", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearSprintDiagonal:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRearTactical", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearTactical:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRearTacticalDiagonal", MCM.GetModSettingFloat("WastelandOmnimovement", "fRearTacticalDiagonal:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSideGait", MCM.GetModSettingFloat("WastelandOmnimovement", "fSideGait:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fForward", MCM.GetModSettingFloat("WastelandOmnimovement", "fForward:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fForwardLeft", MCM.GetModSettingFloat("WastelandOmnimovement", "fForwardLeft:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fForwardRight", MCM.GetModSettingFloat("WastelandOmnimovement", "fForwardRight:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fLeft", MCM.GetModSettingFloat("WastelandOmnimovement", "fLeft:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRight", MCM.GetModSettingFloat("WastelandOmnimovement", "fRight:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fBackwardLeft", MCM.GetModSettingFloat("WastelandOmnimovement", "fBackwardLeft:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fBackwardRight", MCM.GetModSettingFloat("WastelandOmnimovement", "fBackwardRight:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fBackward", MCM.GetModSettingFloat("WastelandOmnimovement", "fBackward:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "bTactical", (MCM.GetModSettingBool("WastelandOmnimovement", "bTactical:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iDoubleTapMs", MCM.GetModSettingInt("WastelandOmnimovement", "iDoubleTapMs:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch2(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iAccelerationMs", MCM.GetModSettingInt("WastelandOmnimovement", "iAccelerationMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iDecelerationMs", MCM.GetModSettingInt("WastelandOmnimovement", "iDecelerationMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fRetention45", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention45:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRetention90", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention90:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRetention135", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention135:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRetention180", MCM.GetModSettingFloat("WastelandOmnimovement", "fRetention180:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fTurnStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fTurnStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "iTacticalInMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalInMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iTacticalOutMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalOutMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bPoseForward", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseForward:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bPoseFrontDiagonal", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseFrontDiagonal:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bPoseSide", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseSide:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bPoseRearDiagonal", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseRearDiagonal:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bPoseBackward", (MCM.GetModSettingBool("WastelandOmnimovement", "bPoseBackward:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bParentYaw", (MCM.GetModSettingBool("WastelandOmnimovement", "bParentYaw:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fPoseStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fPoseStrength:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch3(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iPoseSmoothingMs", MCM.GetModSettingInt("WastelandOmnimovement", "iPoseSmoothingMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iForwardHandoffMs", MCM.GetModSettingInt("WastelandOmnimovement", "iForwardHandoffMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bAP", (MCM.GetModSettingBool("WastelandOmnimovement", "bAP:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fNormalAP", MCM.GetModSettingFloat("WastelandOmnimovement", "fNormalAP:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fTacticalAP", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacticalAP:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fDuration", MCM.GetModSettingFloat("WastelandOmnimovement", "fDuration:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fCooldown", MCM.GetModSettingFloat("WastelandOmnimovement", "fCooldown:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "iExhaustion", MCM.GetModSettingInt("WastelandOmnimovement", "iExhaustion:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bAutoResume", (MCM.GetModSettingBool("WastelandOmnimovement", "bAutoResume:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlidePreset", MCM.GetModSettingInt("WastelandOmnimovement", "iSlidePreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideBrake", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideBrake:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideAPScale", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideAPScale:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideAutoTime", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAutoTime:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideScaleSprint", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideScaleSprint:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideScaleTactical", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideScaleTactical:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideSteering", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideSteering:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch4(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "bSlides", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlides:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideMode", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideOmni", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideOmni:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideMinimum", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMinimum:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlidePoseSmoothing", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlidePoseSmoothing:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideEntryBlendMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideEntryBlendMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideAnticipationMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideAnticipationMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideEntryCurve", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideEntryCurve:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideGlideMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideGlideMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iTacSlideGlideMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacSlideGlideMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSlideExitBlendMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSlideExitBlendMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideHip", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideHip:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideADS", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideADS:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideReload", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideReload:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideCancel", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideCancel:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideCancelTime", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCancelTime:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch5(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "bSlideJump", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideJump:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideAgain", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAgain:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideResume", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideResume:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideInitial", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideInitial:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideInherit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideInherit:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideTargetMeters", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideTargetMeters:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideCooldown", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCooldown:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideEnd", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideEnd:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideLimit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideLimit:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideTactical", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideTactical:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fTacSlideInitial", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideInitial:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fTacSlideTargetMeters", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideTargetMeters:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fTacSlideCooldown", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideCooldown:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideAP", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAP:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideCost", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideCost:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch6(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "fTacSlideCost", MCM.GetModSettingFloat("WastelandOmnimovement", "fTacSlideCost:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "bSlideAudio", (MCM.GetModSettingBool("WastelandOmnimovement", "bSlideAudio:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideMaster", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMaster:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideHit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideHit:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideMoving", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideMoving:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideGear", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideGear:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideExit", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideExit:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "iBodyMode63", MCM.GetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fStartGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fStartGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fStopGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fStopGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSideGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSideGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fTurnGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fTurnGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fCurveGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fCurveGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fPhaseGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fPhaseGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fFireRetain", MCM.GetModSettingFloat("WastelandOmnimovement", "fFireRetain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fReloadRetain", MCM.GetModSettingFloat("WastelandOmnimovement", "fReloadRetain:WOF"))
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch7(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "fSlideBodyGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideBodyGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fTorsoLimit", MCM.GetModSettingFloat("WastelandOmnimovement", "fTorsoLimit:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "iPelvisHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iPelvisHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSpine1HalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSpine1HalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSpine2HalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSpine2HalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLeftClavicleHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iLeftClavicleHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iRightClavicleHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iRightClavicleHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iNeckHalfMs", MCM.GetModSettingInt("WastelandOmnimovement", "iNeckHalfMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fPelvisGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fPelvisGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSpine1Gain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSpine1Gain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSpine2Gain", MCM.GetModSettingFloat("WastelandOmnimovement", "fSpine2Gain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fLeftClavicleGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fLeftClavicleGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRightClavicleGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fRightClavicleGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fNeckGain", MCM.GetModSettingFloat("WastelandOmnimovement", "fNeckGain:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fBodyStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fBodyStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "bAdvancedInertialization", (MCM.GetModSettingBool("WastelandOmnimovement", "bAdvancedInertialization:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch8(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "bAccelerationLean", (MCM.GetModSettingBool("WastelandOmnimovement", "bAccelerationLean:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bDecelerationLean", (MCM.GetModSettingBool("WastelandOmnimovement", "bDecelerationLean:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bDirectionalLean", (MCM.GetModSettingBool("WastelandOmnimovement", "bDirectionalLean:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bTurnInertia", (MCM.GetModSettingBool("WastelandOmnimovement", "bTurnInertia:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bShoulderInertia", (MCM.GetModSettingBool("WastelandOmnimovement", "bShoulderInertia:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bWeaponWeight", (MCM.GetModSettingBool("WastelandOmnimovement", "bWeaponWeight:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bHeadStabilization", (MCM.GetModSettingBool("WastelandOmnimovement", "bHeadStabilization:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "fADSMotionStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fADSMotionStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fSlideTransitionStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fSlideTransitionStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fRecoveryStrength", MCM.GetModSettingFloat("WastelandOmnimovement", "fRecoveryStrength:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "bLabBody", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabBody:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bLabLive", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabLive:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bLabIndependent", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bLabSync", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabSync:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bLabPhase", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabPhase:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bLabActions", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabActions:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch9(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "fLabTiming", MCM.GetModSettingFloat("WastelandOmnimovement", "fLabTiming:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "fLabDamping", MCM.GetModSettingFloat("WastelandOmnimovement", "fLabDamping:WOF"))
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabGlobal", MCM.GetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabPelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabSpine1", MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabSpine2", MCM.GetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabNeck", MCM.GetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabLeft", MCM.GetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabRight", MCM.GetModSettingInt("WastelandOmnimovement", "iLabRight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainWalk", MCM.GetModSettingInt("WastelandOmnimovement", "iGainWalk:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainRun", MCM.GetModSettingInt("WastelandOmnimovement", "iGainRun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainSprint", MCM.GetModSettingInt("WastelandOmnimovement", "iGainSprint:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainLaunch", MCM.GetModSettingInt("WastelandOmnimovement", "iGainLaunch:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainStop", MCM.GetModSettingInt("WastelandOmnimovement", "iGainStop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainLateral", MCM.GetModSettingInt("WastelandOmnimovement", "iGainLateral:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainReverse", MCM.GetModSettingInt("WastelandOmnimovement", "iGainReverse:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch10(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iGainCircle", MCM.GetModSettingInt("WastelandOmnimovement", "iGainCircle:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainEntry", MCM.GetModSettingInt("WastelandOmnimovement", "iGainEntry:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainGlide", MCM.GetModSettingInt("WastelandOmnimovement", "iGainGlide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainRise", MCM.GetModSettingInt("WastelandOmnimovement", "iGainRise:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainADS", MCM.GetModSettingInt("WastelandOmnimovement", "iGainADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainFire", MCM.GetModSettingInt("WastelandOmnimovement", "iGainFire:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iGainReload", MCM.GetModSettingInt("WastelandOmnimovement", "iGainReload:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bLabCustom", (MCM.GetModSettingBool("WastelandOmnimovement", "bLabCustom:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iLabApplied", MCM.GetModSettingInt("WastelandOmnimovement", "iLabApplied:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSprintBuffer", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iSprintBufferMs", MCM.GetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iTacticalBufferMs", MCM.GetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSprintHoldRetry", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintHoldRetry:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSprintRapid", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintRapid:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bSprintAfterSlide", (MCM.GetModSettingBool("WastelandOmnimovement", "bSprintAfterSlide:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bCam7Enable", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch11(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7Preset", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Custom", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Custom:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Side", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Side:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Forward", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Forward:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Accel", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Accel:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Vertical", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Vertical:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Stop", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Stop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Turn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Turn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Distance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Distance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Bob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Bob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SprintBob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintBob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bCam7Slide", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Slide:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Rise", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rise:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADS", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bCam7Weight", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7Weight:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7WeightInfluence", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WeightInfluence:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch12(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7HorizontalMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7HorizontalMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7VerticalMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7VerticalMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7DepthMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7DepthMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7StopMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7StopMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7LimitX", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitX:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7LimitY", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitY:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7LimitZ", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7LimitZ:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bCam7AutoShoulder", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7AutoShoulder:WOF") as Int) as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Composition", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSComposition", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSComposition:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7CharScale", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7CharScale:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSMin", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMin:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSZoom", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSZoom:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSIn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSIn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSOut", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSOut:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Shoulder", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Shoulder:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch13(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7BaseDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BaseHeight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseHeight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BaseSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BaseSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7IdleSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ReadySide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadySide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7RunSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SprintSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7TacticalSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SlideSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7IdleDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7IdleDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ReadyDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ReadyDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7RunDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RunDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SprintDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SprintDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7TacticalDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SlideDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDistance:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch14(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7ADSDistance", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSDistance:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSHeight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSHeight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7WalkBob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7WalkBob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7TacticalBob", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7TacticalBob:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Period", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Period:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Pelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Pelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Landing", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Landing:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Rebound", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Rebound:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Reload", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Reload:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SlideDrop", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDrop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SlideDelay", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideDelay:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SlideSideLag", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideSideLag:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7SlideStability", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7SlideStability:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7RiseDelay", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseDelay:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7RiseBounce", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7RiseBounce:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Model", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Model:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch15(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7GainGeneral", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainGeneral:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GainPistol", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainPistol:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GainSMG", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSMG:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GainRifle", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainRifle:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GainShotgun", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainShotgun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GainSniper", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainSniper:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GainHeavy", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GainHeavy:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Look74", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7Breath", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7Breath:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7FootImpulse", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7FootImpulse:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MicroSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MicroUp", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MicroUp:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ShotImpulse", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ShotImpulse:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ADSMicro", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ADSMicro:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7ImpactMs", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7ImpactMs:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MassFrequency", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFrequency:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch16(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7MassDamping", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassDamping:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MassLag", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassLag:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MassAccel", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassAccel:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MassStop", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassStop:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MassTurn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassTurn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MassFoot", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassFoot:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7MassRecovery", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7MassRecovery:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BonePreset", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneMode", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneMode:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneGain", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneGain:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BonePosPelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosPelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRotPelvis", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotPelvis:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BonePosSpine1", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine1:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRotSpine1", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine1:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BonePosSpine2", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine2:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRotSpine2", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine2:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch17(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7BonePosNeck", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosNeck:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRotNeck", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotNeck:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BonePosLeft", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosLeft:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRotLeft", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotLeft:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BonePosRight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BonePosRight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRotRight", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotRight:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneX", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneX:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneY", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneY:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneZ", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneZ:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRotate", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRotate:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRhythm", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRhythm:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneADS", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneFilter", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneFilter:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneLimit", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneLimit:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7BoneRoll", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7BoneRoll:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bCam7GunEnable", (MCM.GetModSettingBool("WastelandOmnimovement", "bCam7GunEnable:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch18(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7GunPreset", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunOverride", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunOverride:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunVertical", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunVertical:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunBack", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBack:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunSide", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSide:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunRoll", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunRoll:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunAbsorb", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAbsorb:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunReturn", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReturn:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunDown", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunDown:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunTail", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunTail:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunADS", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunADS:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunBone", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBone:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunReload", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunReload:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunGeneral", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunGeneral:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunPistol", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunPistol:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunSMG", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSMG:WOF") as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8Batch19(Int tx) Global
    Bool ok = true
    if !WOFShare.Check(tx, "iCam7GunAssault", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunAssault:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunShotgun", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunShotgun:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunSniper", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunSniper:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunMG", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunMG:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunHeavy", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunHeavy:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunBattle", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunBattle:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "iCam7GunEnergy", MCM.GetModSettingInt("WastelandOmnimovement", "iCam7GunEnergy:WOF") as Float)
        ok = false
    endif
    if !WOFShare.Check(tx, "bMotionTransitions", (MCM.GetModSettingBool("WastelandOmnimovement", "bMotionTransitions:WOF") as Int) as Float)
        ok = false
    endif
    return ok
EndFunction

Bool Function ShareCheck8(Int tx) Global
    Bool ok = true
    if !ShareCheck8Batch0(tx)
        ok = false
    endif
    if !ShareCheck8Batch1(tx)
        ok = false
    endif
    if !ShareCheck8Batch2(tx)
        ok = false
    endif
    if !ShareCheck8Batch3(tx)
        ok = false
    endif
    if !ShareCheck8Batch4(tx)
        ok = false
    endif
    if !ShareCheck8Batch5(tx)
        ok = false
    endif
    if !ShareCheck8Batch6(tx)
        ok = false
    endif
    if !ShareCheck8Batch7(tx)
        ok = false
    endif
    if !ShareCheck8Batch8(tx)
        ok = false
    endif
    if !ShareCheck8Batch9(tx)
        ok = false
    endif
    if !ShareCheck8Batch10(tx)
        ok = false
    endif
    if !ShareCheck8Batch11(tx)
        ok = false
    endif
    if !ShareCheck8Batch12(tx)
        ok = false
    endif
    if !ShareCheck8Batch13(tx)
        ok = false
    endif
    if !ShareCheck8Batch14(tx)
        ok = false
    endif
    if !ShareCheck8Batch15(tx)
        ok = false
    endif
    if !ShareCheck8Batch16(tx)
        ok = false
    endif
    if !ShareCheck8Batch17(tx)
        ok = false
    endif
    if !ShareCheck8Batch18(tx)
        ok = false
    endif
    if !ShareCheck8Batch19(tx)
        ok = false
    endif
    return ok
EndFunction

Function ClearDelete8() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iShareDelete8:WOF", 0)
    MCM.RefreshMenu()
EndFunction

Function ShareRun8(Int code, Int slot, Int scope) Global
    Int op = code % 100
    if op == 6
        Int confirm = MCM.GetModSettingInt("WastelandOmnimovement", "iShareDelete8:WOF")
        ClearDelete8()
        if confirm != slot
            if code > 100
                Debug.MessageBox("WOF - Enter the selected slot number to confirm deletion.")
            else
                Debug.MessageBox("WOF - 삭제할 슬롯 번호를 먼저 확인하세요.")
            endif
            return
        endif
    endif
    Int tx = WOFShare.Begin(code, slot, scope)
    if tx > 0
        Bool ok = SharePut8(tx)
        if op == 2 || op == 7
            if !WOFShare.Name(tx, MCM.GetModSettingString("WastelandOmnimovement", "sShareTitle8:WOF"), MCM.GetModSettingString("WastelandOmnimovement", "sShareDescription8:WOF"), MCM.GetModSettingString("WastelandOmnimovement", "sShareAuthor8:WOF"))
                ok = false
            endif
        endif
        if ok
            if WOFShare.Prepare(tx) == 1
                ok = ShareApply8(tx)
                if !ShareCheck8(tx)
                    ok = false
                endif
                if !ok
                    ShareApply8(-tx)
                endif
                MCM.RefreshMenu()
            endif
        endif
        String result = WOFShare.End(tx, ok)
        Debug.MessageBox(result)
    elseif code > 100
        Debug.MessageBox("WOF - Preset service unavailable or busy. Check the DLL or try again.")
    else
        Debug.MessageBox("WOF - 프리셋 기능이 준비되지 않았습니다. 잠시 후 다시 시도하거나 DLL 설치를 확인하세요.")
    endif
EndFunction

Function ListKO() Global
    Debug.MessageBox(WOFShare.ListSlots(0))
EndFunction

Function CommunityKO() Global
    Debug.MessageBox(WOFShare.ListSlots(1))
EndFunction

Function AuthorKO() Global
    ShareRun8(1, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function PartKO() Global
    ShareRun8(1, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function SaveKO() Global
    ShareRun8(2, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function LoadKO() Global
    ShareRun8(3, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function ImportKO() Global
    ShareRun8(4, MCM.GetModSettingInt("WastelandOmnimovement", "iShareCommunity8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function DuplicateKO() Global
    ShareRun8(5, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function DeleteKO() Global
    ShareRun8(6, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function ExportKO() Global
    ShareRun8(7, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function UndoKO() Global
    ShareRun8(8, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function OriginalKO() Global
    ShareRun8(9, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function PreviewAuthorKO() Global
    ShareRun8(10, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function PreviewUserKO() Global
    ShareRun8(11, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function PreviewCommunityKO() Global
    ShareRun8(12, MCM.GetModSettingInt("WastelandOmnimovement", "iShareCommunity8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function StatusKO() Global
    ShareRun8(13, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function ListEN() Global
    Debug.MessageBox(WOFShare.ListSlots(100))
EndFunction

Function CommunityEN() Global
    Debug.MessageBox(WOFShare.ListSlots(101))
EndFunction

Function AuthorEN() Global
    ShareRun8(101, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function PartEN() Global
    ShareRun8(101, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function SaveEN() Global
    ShareRun8(102, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function LoadEN() Global
    ShareRun8(103, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function ImportEN() Global
    ShareRun8(104, MCM.GetModSettingInt("WastelandOmnimovement", "iShareCommunity8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function DuplicateEN() Global
    ShareRun8(105, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function DeleteEN() Global
    ShareRun8(106, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function ExportEN() Global
    ShareRun8(107, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function UndoEN() Global
    ShareRun8(108, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function OriginalEN() Global
    ShareRun8(109, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function PreviewAuthorEN() Global
    ShareRun8(110, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function PreviewUserEN() Global
    ShareRun8(111, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function PreviewCommunityEN() Global
    ShareRun8(112, MCM.GetModSettingInt("WastelandOmnimovement", "iShareCommunity8:WOF"), MCM.GetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF"))
EndFunction

Function StatusEN() Global
    ShareRun8(113, MCM.GetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF"), 0)
EndFunction

Function Defaults1() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iShareSlot8:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iShareCategory8:WOF", 0)
    MCM.SetModSettingString("WastelandOmnimovement", "sShareTitle8:WOF", "")
    MCM.SetModSettingString("WastelandOmnimovement", "sShareDescription8:WOF", "")
    MCM.SetModSettingString("WastelandOmnimovement", "sShareAuthor8:WOF", "")
    MCM.SetModSettingInt("WastelandOmnimovement", "iShareCommunity8:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iShareDelete8:WOF", 0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bEnabled:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprintControl:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iPreset:WOF", 2)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSpeed:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bOmni:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bAnimation:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bInertia:WOF", true)
EndFunction

Function Reset1() Global
    Defaults1()
    Signal("bReset1:WOF")
EndFunction

Function Defaults2() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iWalk:WOF", 120)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCrouch:WOF", 160)
    MCM.SetModSettingInt("WastelandOmnimovement", "iADS:WOF", 205)
    MCM.SetModSettingInt("WastelandOmnimovement", "iRun:WOF", 350)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprint:WOF", 525)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTactical:WOF", 635)
EndFunction

Function Reset2() Global
    Defaults2()
    Signal("bReset2:WOF")
EndFunction

Function Defaults3() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iDirectionMode:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iRearMode:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRearRun:WOF", 0.80)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRearRunDiagonal:WOF", 0.90)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRearSprint:WOF", 0.80)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRearSprintDiagonal:WOF", 0.90)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRearTactical:WOF", 0.80)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRearTacticalDiagonal:WOF", 0.90)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSideGait:WOF", 1.00)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSmoothRear:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fForward:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fForwardLeft:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fForwardRight:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fLeft:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRight:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fBackwardLeft:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fBackwardRight:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fBackward:WOF", 1.0)
EndFunction

Function Reset3() Global
    Defaults3()
    Signal("bReset3:WOF")
EndFunction

Function Defaults4() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bTactical:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iActivation:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iDoubleTapMs:WOF", 300)
    MCM.SetModSettingInt("WastelandOmnimovement", "iHotkey:WOF", 0)
EndFunction

Function Reset4() Global
    Defaults4()
    Signal("bReset4:WOF")
EndFunction

Function Defaults5() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iAccelerationMs:WOF", 120)
    MCM.SetModSettingInt("WastelandOmnimovement", "iDecelerationMs:WOF", 150)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention45:WOF", 0.98)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention90:WOF", 0.92)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention135:WOF", 0.85)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRetention180:WOF", 0.78)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTurnStrength:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalInMs:WOF", 120)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalOutMs:WOF", 150)
EndFunction

Function Reset5() Global
    Defaults5()
    Signal("bReset5:WOF")
EndFunction

Function Defaults6() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bPoseForward:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bPoseFrontDiagonal:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bPoseSide:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bPoseRearDiagonal:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bPoseBackward:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bParentYaw:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fPoseStrength:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iPoseSmoothingMs:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iForwardHandoffMs:WOF", 100)
EndFunction

Function Reset6() Global
    Defaults6()
    Signal("bReset6:WOF")
EndFunction

Function Defaults7() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bAP:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fNormalAP:WOF", 1.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTacticalAP:WOF", 1.8)
    MCM.SetModSettingInt("WastelandOmnimovement", "iExhaustion:WOF", 0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fDuration:WOF", 4.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fCooldown:WOF", 5.0)
EndFunction

Function Reset7() Global
    Defaults7()
    Signal("bReset7:WOF")
EndFunction

Function Defaults8() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bZK:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bAutoResume:WOF", true)
EndFunction

Function Reset8() Global
    Defaults8()
    Signal("bReset8:WOF")
EndFunction

Function Defaults9() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bLog:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCSV:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bTransitions:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bAnimationTrace:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSpeedTrace:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bAPTrace:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bZKTrace:WOF", false)
EndFunction

Function Reset9() Global
    Defaults9()
    Signal("bReset9:WOF")
EndFunction

Function Defaults10() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlides:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideMode:WOF", 4)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideKey:WOF", 67)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideTicket:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideOmni:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideMinimum:WOF", 0.35)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideLog:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideHigh:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlidePreset:WOF", 3)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAutoTime:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideBrake:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideAPScale:WOF", 100)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideScaleSprint:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideScaleTactical:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideSteering:WOF", 0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlidePoseSmoothing:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideEntryBlendMs:WOF", 280)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideAnticipationMs:WOF", 70)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideEntryCurve:WOF", 2)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideGlideMs:WOF", 950)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacSlideGlideMs:WOF", 1200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSlideExitBlendMs:WOF", 320)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideHip:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideADS:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideReload:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideCancel:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideCancelTime:WOF", 0.20)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideJump:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAgain:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideResume:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideInitial:WOF", 600)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideInherit:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideTargetMeters:WOF", 7.5)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideCooldown:WOF", 0.4)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideEnd:WOF", 0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideLimit:WOF", 15)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideStrength:WOF", 0.25)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideTactical:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideInitial:WOF", 720)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideTargetMeters:WOF", 9.0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideCooldown:WOF", 0.7)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAP:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideCost:WOF", 20)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTacSlideCost:WOF", 30)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAudio:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideMaster:WOF", 0.65)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideHit:WOF", 0.80)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideMoving:WOF", 0.75)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideGear:WOF", 0.45)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideExit:WOF", 0.65)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideAudioLog:WOF", false)
EndFunction

Function Reset10() Global
    Defaults10()
    Signal("bReset10:WOF")
EndFunction

Function Defaults11() Global
    DisarmTrial()
    MCM.SetModSettingInt("WastelandOmnimovement", "iJointSet:WOF", 0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionDetail:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCycleKey65:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iEmergencyKey65:WOF", 0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSlideStatus65:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iBodyKey64:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iProofKey:WOF", 0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fStartGain:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fStopGain:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSideGain:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTurnGain:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fCurveGain:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fPhaseGain:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fFireRetain:WOF", 0.05)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fReloadRetain:WOF", 0.04)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideBodyGain:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fTorsoLimit:WOF", 5.45)
    MCM.SetModSettingBool("WastelandOmnimovement", "bXYZCalibration:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionTransitions:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fBodyStrength:WOF", 1.0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bAccelerationLean:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bDecelerationLean:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bDirectionalLean:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bTurnInertia:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bShoulderInertia:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bHeadStabilization:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fADSMotionStrength:WOF", 0.08)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRecoveryStrength:WOF", 1.0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bAdvancedInertialization:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSlideTransitionStrength:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iPelvisHalfMs:WOF", 45)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fPelvisGain:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSpine1HalfMs:WOF", 60)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSpine1Gain:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSpine2HalfMs:WOF", 80)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fSpine2Gain:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iNeckHalfMs:WOF", 55)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fNeckGain:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLeftClavicleHalfMs:WOF", 95)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fLeftClavicleGain:WOF", 1.0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iRightClavicleHalfMs:WOF", 95)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fRightClavicleGain:WOF", 1.0)
EndFunction

Function Reset11() Global
    Defaults11()
    Signal("bReset11:WOF")
EndFunction

Function Defaults12() Global
    DisarmTrial()
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionEmergency:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bMotionDiagnostics:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iBoneTarget:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iBoneAxis:WOF", 0)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fBoneDegrees:WOF", 2.0)
EndFunction

Function Reset12() Global
    Defaults12()
    Signal("bReset12:WOF")
EndFunction

Function Defaults13() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabCustom:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabApplied:WOF", 430)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabBody:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iBodyMode63:WOF", 16)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCalibratedStage:WOF", 4)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabLive:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabGlobal:WOF", 430)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabStep:WOF", 5)
    MCM.SetModSettingBool("WastelandOmnimovement", "bWeaponWeight:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabPhase:WOF", true)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fLabTiming:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fLabDamping:WOF", 1)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabCycle:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabCycleSec:WOF", 20)
    MCM.SetModSettingBool("WastelandOmnimovement", "bBodyHUD:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabLang:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabRefresh:WOF", 3)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabCorner:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSize:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabDuration:WOF", 4)
    MCM.SetModSettingInt("WastelandOmnimovement", "iProofMode65:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iProofJoint65:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iProofAxis65:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCountdown65:WOF", 3)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fProofTiming65:WOF", 1)
    MCM.SetModSettingFloat("WastelandOmnimovement", "fProofGain:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabRepeats:WOF", 1)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabObserve:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabHUD:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabIndependent:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabSync:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabPelvis:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine1:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabSpine2:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabNeck:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabLeft:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iLabRight:WOF", 200)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLabActions:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainWalk:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainRun:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainSprint:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainLaunch:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainStop:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainLateral:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainReverse:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainCircle:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainEntry:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainGlide:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainRise:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainADS:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainFire:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iGainReload:WOF", 100)
EndFunction

Function Reset13() Global
    Defaults13()
    Signal("bReset13:WOF")
EndFunction

Function Defaults14() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iOwnershipMode:WOF", 3)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintBuffer:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iSprintBufferMs:WOF", 150)
    MCM.SetModSettingInt("WastelandOmnimovement", "iTacticalBufferMs:WOF", 150)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintHoldRetry:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintRapid:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintAfterSlide:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintTrace:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bSprintHUD:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bOwnershipHUD:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bOwnershipDiff:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bLeaseTrace:WOF", false)
EndFunction

Function Reset14() Global
    Defaults14()
    Signal("bReset14:WOF")
EndFunction

Function Defaults15() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Enable:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Preset:WOF", 7)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Custom:WOF", 500)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Legacy:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Shoulder:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ShoulderKey:WOF", 0)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7AutoShoulder:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseDistance:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseHeight:WOF", 8)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BaseSide:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7IdleSide:WOF", 8)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7IdleDistance:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ReadySide:WOF", 12)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ReadyDistance:WOF", 95)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RunSide:WOF", 10)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RunDistance:WOF", 105)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintSide:WOF", 9)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintDistance:WOF", 115)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalSide:WOF", 8)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalDistance:WOF", 120)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7HUD:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Detail:WOF", false)
EndFunction

Function Reset15() Global
    Defaults15()
    Signal("bReset15:WOF")
EndFunction

Function Defaults16() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitX:WOF", 118)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitY:WOF", 112)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7LimitZ:WOF", 52)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Collision:WOF", true)
EndFunction

Function Reset16() Global
    Defaults16()
    Signal("bReset16:WOF")
EndFunction

Function Defaults17() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Side:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Forward:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Vertical:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Accel:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Stop:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Rebound:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Turn:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Distance:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Model:WOF", 1)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7HorizontalMs:WOF", 280)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7VerticalMs:WOF", 235)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7DepthMs:WOF", 300)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7StopMs:WOF", 220)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7WalkBob:WOF", 55)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Bob:WOF", 65)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SprintBob:WOF", 85)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7TacticalBob:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Pelvis:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Landing:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Period:WOF", 100)
EndFunction

Function Reset17() Global
    Defaults17()
    Signal("bReset17:WOF")
EndFunction

Function Defaults18() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Reload:WOF", 100)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Weight:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7WeightInfluence:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainGeneral:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainPistol:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainSMG:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainRifle:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainShotgun:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainSniper:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GainHeavy:WOF", 100)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Slide:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideSide:WOF", 10)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDistance:WOF", 115)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDrop:WOF", 26)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideDelay:WOF", 70)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RiseDelay:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideSideLag:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7SlideStability:WOF", 65)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Rise:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7RiseBounce:WOF", 100)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7FOV:WOF", false)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVRun:WOF", 15)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVSprint:WOF", 40)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVTactical:WOF", 55)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FOVSlide:WOF", 30)
EndFunction

Function Reset18() Global
    Defaults18()
    Signal("bReset18:WOF")
EndFunction

Function Defaults19() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Composition:WOF", 8)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7CharScale:WOF", 100)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7AspectAuto:WOF", true)
EndFunction

Function Reset19() Global
    Defaults19()
    Signal("bReset19:WOF")
EndFunction

Function Defaults20() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSComposition:WOF", 2)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSMin:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSZoom:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSIn:WOF", 180)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSOut:WOF", 240)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADS:WOF", 90)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7FramingGuard:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSDistance:WOF", 80)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSSide:WOF", 16)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSHeight:WOF", 0)
EndFunction

Function Reset20() Global
    Defaults20()
    Signal("bReset20:WOF")
EndFunction

Function Defaults21() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7Calibrate:WOF", false)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7CorrectHead:WOF", true)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7CorrectShoulder:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7CorrectionMax:WOF", 6)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7CorrectionMs:WOF", 350)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Deadzone:WOF", 2)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7CompositionHUD:WOF", false)
EndFunction

Function Reset21() Global
    Defaults21()
    Signal("bReset21:WOF")
EndFunction

Function Defaults22() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Look74:WOF", 1)
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7PreventCenter:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ADSMicro:WOF", 100)
EndFunction

Function Reset22() Global
    Defaults22()
    Signal("bReset22:WOF")
EndFunction

Function Defaults23() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7Breath:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MicroSide:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MicroUp:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7FootImpulse:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ImpactMs:WOF", 150)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassFrequency:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassDamping:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassLag:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassAccel:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassStop:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassTurn:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassFoot:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7MassRecovery:WOF", 100)
EndFunction

Function Reset23() Global
    Defaults23()
    Signal("bReset23:WOF")
EndFunction

Function Defaults24() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePreset:WOF", 5)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneMode:WOF", 3)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneGain:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneX:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneY:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneZ:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotate:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRhythm:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneADS:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneFilter:WOF", 50)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneLimit:WOF", 30)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRoll:WOF", 5)
EndFunction

Function Reset24() Global
    Defaults24()
    Signal("bReset24:WOF")
EndFunction

Function Defaults25() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosPelvis:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotPelvis:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine1:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine1:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosSpine2:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotSpine2:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosNeck:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotNeck:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosLeft:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotLeft:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BonePosRight:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7BoneRotRight:WOF", 100)
EndFunction

Function Reset25() Global
    Defaults25()
    Signal("bReset25:WOF")
EndFunction

Function Defaults26() Global
    MCM.SetModSettingBool("WastelandOmnimovement", "bCam7GunEnable:WOF", true)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunPreset:WOF", 4)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7ShotImpulse:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunVertical:WOF", 95)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBack:WOF", 160)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSide:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunRoll:WOF", 120)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunAbsorb:WOF", 95)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunReturn:WOF", 90)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunDown:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunTail:WOF", 120)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunADS:WOF", 45)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBone:WOF", 100)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunReload:WOF", 200)
EndFunction

Function Reset26() Global
    Defaults26()
    Signal("bReset26:WOF")
EndFunction

Function Defaults27() Global
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunOverride:WOF", 0)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunGeneral:WOF", 130)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunPistol:WOF", 120)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSMG:WOF", 125)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunAssault:WOF", 140)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunShotgun:WOF", 200)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunSniper:WOF", 155)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunMG:WOF", 130)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunHeavy:WOF", 135)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunBattle:WOF", 160)
    MCM.SetModSettingInt("WastelandOmnimovement", "iCam7GunEnergy:WOF", 80)
EndFunction

Function Reset27() Global
    Defaults27()
    Signal("bReset27:WOF")
EndFunction

Function ResetAll() Global
    Defaults1()
    Defaults2()
    Defaults3()
    Defaults4()
    Defaults5()
    Defaults6()
    Defaults7()
    Defaults8()
    Defaults9()
    Defaults10()
    Defaults11()
    Defaults12()
    Defaults13()
    Defaults14()
    Defaults15()
    Defaults16()
    Defaults17()
    Defaults18()
    Defaults19()
    Defaults20()
    Defaults21()
    Defaults22()
    Defaults23()
    Defaults24()
    Defaults25()
    Defaults26()
    Defaults27()
    Signal("bResetAll:WOF")
EndFunction
