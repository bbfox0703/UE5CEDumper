; The exports of the stand-ins for the System32 DLLs: each records which function was reached and with what (FxRealCall
; in proxyfx.h), and answers what the test chose. The stand-ins are linked with the proxies' own .def files, so the
; functions carry the names those give: f0.. for dxgi / winmm, Proxy_* for version / dinput8.
option casemap:none
extern g_fxReal:BYTE
.code

FxRecord proc
    lea  rax, g_fxReal
    mov  [rax+8],  r11
    mov  [rax+16], rcx
    mov  [rax+24], rdx
    mov  [rax+32], r8
    mov  [rax+40], r9
    movups [rax+48], xmm0
    movups [rax+64], xmm1
    movups [rax+80], xmm2
    movups [rax+96], xmm3
    mov  r11, [rsp+40]
    mov  [rax+112], r11
    mov  r11, [rsp+48]
    mov  [rax+120], r11
    mov  r11, [rsp+56]
    mov  [rax+128], r11
    mov  r11, [rsp+64]
    mov  [rax+136], r11
    lock inc qword ptr [rax]
    mov  rax, [rax+144]
    ret
FxRecord endp

REAL macro nm
public nm
nm proc
    lea  r11, nm
    jmp  FxRecord
nm endp
endm

NUMBERED macro n
    REAL f&n
endm

idx = 0
REPT 180
    NUMBERED %idx
    idx = idx + 1
ENDM

REAL Proxy_GetFileVersionInfoA
REAL Proxy_GetFileVersionInfoW
REAL Proxy_GetFileVersionInfoSizeA
REAL Proxy_GetFileVersionInfoSizeW
REAL Proxy_GetFileVersionInfoExA
REAL Proxy_GetFileVersionInfoExW
REAL Proxy_GetFileVersionInfoSizeExA
REAL Proxy_GetFileVersionInfoSizeExW
REAL Proxy_GetFileVersionInfoByHandle
REAL Proxy_VerQueryValueA
REAL Proxy_VerQueryValueW
REAL Proxy_VerFindFileA
REAL Proxy_VerFindFileW
REAL Proxy_VerInstallFileA
REAL Proxy_VerInstallFileW
REAL Proxy_VerLanguageNameA
REAL Proxy_VerLanguageNameW
REAL Proxy_DirectInput8Create
REAL Proxy_DllCanUnloadNow
REAL Proxy_DllGetClassObject
REAL Proxy_DllRegisterServer
REAL Proxy_DllUnregisterServer
REAL Proxy_GetdfDIJoystick

end
