; crt0.asm -- LS-DOS 6 start-up for FUJIBLOG/CMD (loaded at 3000h, built by
; support/model4/build.sh). After the nio-config TRS-80 crt0, as in
; fujinet-fujitzee and fujinet-battleship.
;
; Memory: the program 3000h-CFFFh, its stack growing down from D000h; the
; FujiNet client (nioclient, fujinet-nio build only) D000h-DFFFh; FUJIDRV,
; when LS-DOS was booted from the FujiNet, from E000h up.
;
; The splash screen (splash/) is loaded at A000h, inside bss, and runs before bss
; is cleared.
;
; Every stored section comes before bss, so the /CMD can end where bss starts
; (support/model4/mkcmd.py checks it); bss is cleared here.
        MODULE  crt0
        EXTERN  _main
        EXTERN  __bss_compiler_head, __tail
        PUBLIC  ls_exit
        DEFC    SPLASH = 0xA000 ; as in support/model4/mkcmd.py

        SECTION CODE
        SECTION code_compiler
        SECTION code_clib
        SECTION code_string
        SECTION code_l_sccz80
        SECTION code_l
        SECTION code_math
        SECTION code_error
        SECTION code_stdlib
        SECTION code_ctype
        SECTION rodata_compiler
        SECTION rodata_clib
        SECTION data_compiler
        SECTION data_clib
        SECTION data_stdlib
        SECTION bss_compiler
        SECTION bss_clib
        SECTION bss_error
        SECTION bss_stdlib

        SECTION CODE
start:
        ld      (saved_sp),sp
        ld      sp,0xD000       ; LS-DOS enters on a small system stack
        call    SPLASH
        ld      hl,__tail
        ld      de,__bss_compiler_head
        or      a
        sbc     hl,de           ; HL = bytes of bss (every bss section follows bss_compiler)
        ld      b,h
        ld      c,l
        ld      a,b
        or      c
        jr      z,nobss
        ld      h,d
        ld      l,e
        ld      (hl),0
        dec     bc
        ld      a,b
        or      c
        jr      z,nobss
        inc     de
        ldir
nobss:
        call    _main           ; HL = main's return value, the @EXIT code
ls_exit:                        ; HL = return code
        ld      sp,(saved_sp)
        ld      a,22            ; @EXIT
        rst     0x28
hang:   jr      hang

        SECTION data_compiler
saved_sp:  defw 0
