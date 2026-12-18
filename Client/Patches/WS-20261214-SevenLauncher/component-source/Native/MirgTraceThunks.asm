option casemap:none
EXTERN OriginalMirgSlots:QWORD
EXTERN LogMirgCall:PROC
.code
TRACE_THUNK MACRO number
PUBLIC MirgTrace&number
MirgTrace&number PROC
 pushfq
 sub rsp,0D0h
 mov [rsp+20h],rax
 mov [rsp+28h],rcx
 mov [rsp+30h],rdx
 mov [rsp+38h],r8
 mov [rsp+40h],r9
 mov [rsp+48h],r10
 mov [rsp+50h],r11
 movdqu [rsp+60h],xmm0
 movdqu [rsp+70h],xmm1
 movdqu [rsp+80h],xmm2
 movdqu [rsp+90h],xmm3
 movdqu [rsp+0A0h],xmm4
 movdqu [rsp+0B0h],xmm5
 mov ecx,number
 mov rdx,[rsp+28h]
 mov r8,[rsp+30h]
 mov r9,[rsp+38h]
 call LogMirgCall
 movdqu xmm0,[rsp+60h]
 movdqu xmm1,[rsp+70h]
 movdqu xmm2,[rsp+80h]
 movdqu xmm3,[rsp+90h]
 movdqu xmm4,[rsp+0A0h]
 movdqu xmm5,[rsp+0B0h]
 mov rax,[rsp+20h]
 mov rcx,[rsp+28h]
 mov rdx,[rsp+30h]
 mov r8,[rsp+38h]
 mov r9,[rsp+40h]
 mov r10,[rsp+48h]
 mov r11,[rsp+50h]
 add rsp,0D0h
 popfq
 jmp QWORD PTR [OriginalMirgSlots+number*8]
MirgTrace&number ENDP
ENDM
TRACE_THUNK 0
TRACE_THUNK 1
TRACE_THUNK 2
TRACE_THUNK 3
TRACE_THUNK 4
TRACE_THUNK 5
TRACE_THUNK 6
TRACE_THUNK 7
TRACE_THUNK 8
TRACE_THUNK 9
TRACE_THUNK 10
TRACE_THUNK 11
TRACE_THUNK 12
TRACE_THUNK 13
TRACE_THUNK 14
END
