; entry.asm -- the splash screen as a program of its own, linked at SPLASH (A000h) and called from
; ../crt0.asm before bss is cleared: it lies where the program's bss goes, so it takes no memory
; once it has run. Linked first (support/model4/build.sh).
        MODULE  splash_entry
        EXTERN  _splash

        SECTION CODE
        jp      _splash
