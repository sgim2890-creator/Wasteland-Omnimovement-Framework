; Only the previous-sprint comparison is replaced. Its caller has already
; established a new crouch edge, no active slide, and R14B == 0.
; R11 is volatile and overwritten on all successor paths before use.
option casemap:none
EXTERN gatePlayer:QWORD
EXTERN gateCamera:QWORD
EXTERN gatePasses:DWORD
.code
PUBLIC WofAdmission
WofAdmission PROC
    cmp byte ptr [rcx+2ach], r14b
    jne done
    cmp rdi, qword ptr [gatePlayer]
    jne refused
    test rdi,rdi
    jz refused
    mov r11, qword ptr [gateCamera]
    test r11,r11
    jz refused
    mov r11, [r11]
    test r11,r11
    jz refused
    mov r11,[r11+28h]
    test r11,r11
    jz refused
    cmp dword ptr [r11+20h],8
    jne refused
    cmp byte ptr [r11+129h],0
    jne refused
    test byte ptr [rdi+0e02h],36h
    jnz refused
    lock inc dword ptr [gatePasses]
    test rdi,rdi
done:
    ret
refused:
    cmp rdi,rdi
    ret
WofAdmission ENDP

IFDEF WOF_TEST
; Exercise the five-byte call relay in the test executable only.
PUBLIC TestTimingLoop
PUBLIC TestTimingSite
PUBLIC TestTimingReturn
EXTERN TestEndTiming:PROC
TestTimingLoop PROC FRAME
    sub rsp,28h
    .allocstack 28h
    .endprolog
TestTimingSite LABEL NEAR
    call TestEndTiming
TestTimingReturn LABEL NEAR
    add rsp,28h
    ret
TestTimingLoop ENDP

PUBLIC TestAdmission
TestAdmission PROC FRAME
    push rdi
    .pushreg rdi
    push r14
    .pushreg r14
    sub rsp,28h
    .allocstack 28h
    .endprolog
    mov rdi,rdx
    xor r14d,r14d
    call WofAdmission
    setne al
    add rsp,28h
    pop r14
    pop rdi
    ret
TestAdmission ENDP
; Local test surrogate for the flag contract. No game or mod DLL loaded.
PUBLIC TestRedirect
PUBLIC TestSlot
TestRedirect PROC FRAME
    push rdi
    .pushreg rdi
    push r14
    .pushreg r14
    sub rsp,28h
    .allocstack 28h
    .endprolog
    mov rdi,rdx
    xor r14d,r14d
TestSlot LABEL NEAR
    cmp byte ptr [rcx+2ach],r14b
    setne al
    add rsp,28h
    pop r14
    pop rdi
    ret
TestRedirect ENDP
ENDIF
END
