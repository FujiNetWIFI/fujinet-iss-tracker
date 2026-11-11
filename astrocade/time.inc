; time.inc -- epoch seconds to a UTC date, and small number helpers.
;
; The epoch (~1.8e9) does not fit 16 bits, so -- as in the Intellivision
; client -- seconds, minutes and hours are peeled off by long division of
; the decimal string; only the day count (~20,800) ever becomes binary.
; Leap years by year mod 4, right for 1901-2099.

; TSDATE: TS -> DTSTR "YYYY-MM-DD HH:MM:SS". Carry if TS has no digits.
TSDATE: LD      HL,TS
        LD      DE,WORK
        LD      B,0
TD1:    LD      A,(HL)
        SUB     '0'
        CP      10
        JR      NC,TD2
        LD      (DE),A          ; binary digits
        INC     HL
        INC     DE
        INC     B
        LD      A,B
        CP      11
        JR      C,TD1
TD2:    LD      A,B
        CP      6
        RET     C               ; too short to be a time (carry set)
        LD      (TMPX),A        ; digit count
        LD      C,60
        CALL    LDIV
        PUSH    AF              ; seconds
        LD      C,60
        CALL    LDIV
        PUSH    AF              ; minutes
        LD      C,24
        CALL    LDIV
        PUSH    AF              ; hours
        LD      HL,WORK         ; what is left is days since 1970
        LD      A,(TMPX)
        LD      B,A
        LD      DE,0
TD3:    LD      A,(HL)
        CALL    DEX10A
        INC     HL
        DJNZ    TD3
        EX      DE,HL           ; HL = days
        LD      BC,1970
TY1:    LD      DE,365
        LD      A,C
        AND     3
        JR      NZ,TY2
        INC     DE              ; leap year
TY2:    OR      A
        SBC     HL,DE
        JR      C,TY3
        INC     BC
        JR      TY1
TY3:    ADD     HL,DE           ; HL = day of the year, 0-based
        LD      A,C
        AND     3
        LD      (TMPY),A        ; 0: leap year
        PUSH    HL
        LD      H,B
        LD      L,C
        LD      DE,DTSTR+3      ; the year, right to left
        LD      B,4
TY4:    PUSH    BC
        LD      C,10
        CALL    DIV8
        POP     BC
        ADD     A,'0'
        LD      (DE),A
        DEC     DE
        DJNZ    TY4
        POP     HL
        LD      DE,MDAYS
        LD      B,1             ; month
TM1:    LD      A,(DE)
        CP      28
        JR      NZ,TM2
        LD      A,(TMPY)
        CP      1               ; carry if 0: leap
        LD      A,28
        ADC     A,0
TM2:    LD      C,A
        LD      A,L
        SUB     C
        LD      L,A
        LD      A,H
        SBC     A,0
        LD      H,A
        JR      C,TM3
        INC     DE
        INC     B
        JR      TM1
TM3:    LD      A,L
        ADD     A,C             ; day of the month, 0-based
        INC     A
        LD      C,A
        LD      HL,DTSTR+4
        LD      (HL),'-'
        INC     HL
        LD      A,B
        CALL    FMT2
        LD      (HL),'-'
        INC     HL
        LD      A,C
        CALL    FMT2
        LD      (HL),' '
        INC     HL
        POP     AF              ; hours
        CALL    FMT2
        LD      (HL),':'
        INC     HL
        POP     AF              ; minutes
        CALL    FMT2
        LD      (HL),':'
        INC     HL
        POP     AF              ; seconds
        CALL    FMT2
        LD      (HL),0
        OR      A
        RET

MDAYS:  DB      31,28,31,30,31,30,31,31,30,31,30,31

; LDIV: divide the TMPX binary digits at WORK by C in place; A = the
; remainder. Clobbers B,DE,HL,IX.
LDIV:   LD      IX,WORK
        LD      A,(TMPX)
        LD      B,A
        LD      HL,0            ; remainder so far
LV1:    ADD     HL,HL           ; remainder*10 + digit
        LD      D,H
        LD      E,L
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
        LD      E,(IX+0)
        LD      D,0
        ADD     HL,DE
        LD      E,0             ; this quotient digit (<10)
LV2:    LD      A,L
        SUB     C
        LD      A,H
        SBC     A,0
        JR      C,LV3
        LD      H,A
        LD      A,L
        SUB     C
        LD      L,A
        INC     E
        JR      LV2
LV3:    LD      (IX+0),E
        INC     IX
        DJNZ    LV1
        LD      A,L
        RET

; FMT2: A (0-99) as two digits at HL, HL advanced. Clobbers A,B.
FMT2:   LD      B,'0'-1
F21:    INC     B
        SUB     10
        JR      NC,F21
        ADD     A,'0'+10
        LD      (HL),B
        INC     HL
        LD      (HL),A
        INC     HL
        RET

; TSADD: add 300 (5 minutes) to the decimal string at TBUF.
TSADD:  LD      HL,TBUF
TA1:    LD      A,(HL)
        OR      A
        JR      Z,TA2
        INC     HL
        JR      TA1
TA2:    DEC     HL              ; units
        DEC     HL              ; tens
        DEC     HL              ; hundreds
        LD      A,3
TA3:    ADD     A,(HL)
        CP      '9'+1
        JR      C,TA4
        SUB     10
        LD      (HL),A
        DEC     HL
        LD      A,1
        JR      TA3
TA4:    LD      (HL),A
        RET

; DIV8: HL = HL / C, A = remainder (C < 128). Clobbers B.
DIV8:   XOR     A
        LD      B,16
DV1:    ADD     HL,HL
        RLA
        CP      C
        JR      C,DV2
        SUB     C
        INC     L
DV2:    DJNZ    DV1
        RET

; DEX10A: DE = DE*10 + A. Preserves BC,HL.
DEX10A: PUSH    HL
        LD      H,D
        LD      L,E
        ADD     HL,HL
        ADD     HL,HL
        ADD     HL,DE
        ADD     HL,HL
        LD      E,A
        LD      D,0
        ADD     HL,DE
        EX      DE,HL
        POP     HL
        RET

; PU8: decimal string at HL -> A (0-255). Clobbers DE,HL.
PU8:    LD      DE,0
PU1:    LD      A,(HL)
        SUB     '0'
        CP      10
        JR      NC,PU2
        CALL    DEX10A
        INC     HL
        JR      PU1
PU2:    LD      A,D
        OR      A
        LD      A,E
        RET     Z
        LD      A,0FFH
        RET

; STRNCP: copy the string at HL to DE, at most B (1+) characters, NUL-
; terminated; HL ends past the source's NUL. Clobbers A,B,DE.
STRNCP: LD      A,(HL)
        OR      A
        JR      Z,SN2
        LD      (DE),A
        INC     HL
        INC     DE
        DJNZ    STRNCP
SN1:    LD      A,(HL)          ; truncated: skip the rest
        OR      A
        JR      Z,SN2
        INC     HL
        JR      SN1
SN2:    LD      (DE),A
        INC     HL
        RET
