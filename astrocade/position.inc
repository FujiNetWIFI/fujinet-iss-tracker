; position.inc -- the ISS's position: fetch, map and print it.
;
; The feed is wheretheiss.at, as the CoCo client's: its position agrees
; with the ground track (track.inc) from the same service. JSON is parsed
; FujiNet-side, the repository's convention (json.inc).

; GETPOS: the current position into LAT, LON and TS. Carry on failure.
GETPOS:
        IF      DEMO
        LD      HL,DMLAT
        LD      DE,LAT
        LD      B,12
        CALL    STRNCP
        LD      HL,DMLON
        LD      DE,LON
        LD      B,12
        CALL    STRNCP
        LD      HL,DMTS
        LD      DE,TS
        LD      B,11
        CALL    STRNCP
        OR      A
        RET
        ELSE
        LD      IX,UPOS
        CALL    NGET
        RET     C
        LD      HL,SEMPTY
        LD      (QPRE),HL
        LD      A,0FFH
        LD      (QIDX),A
        LD      HL,SQLAT
        LD      DE,LAT
        LD      B,12
        CALL    QVALUE
        RET     C
        LD      HL,SQLON
        LD      DE,LON
        LD      B,12
        CALL    QVALUE
        RET     C
        LD      HL,SQTS
        LD      DE,TS
        LD      B,11
        JP      QVALUE
        ENDIF

; NEWFIX: LAT/LON/TS just landed: the old fix joins the trail, the
; satellite moves, the text is redrawn.
NEWFIX: LD      HL,LON
        CALL    LONX
        LD      (TMPX),A
        LD      HL,LAT
        CALL    LATY
        LD      (TMPY),A
        LD      A,(FIX)
        OR      A
        JR      Z,NF1
        LD      A,(SATX)
        LD      C,A
        LD      A,(SATY)
        LD      B,A
        CALL    TRPUSH
NF1:    LD      A,(TMPX)
        LD      (SATX),A
        LD      A,(TMPY)
        LD      (SATY),A
        LD      A,1
        LD      (FIX),A
        LD      A,(TKAGE)       ; one fix older; saturates at 0FFH
        INC     A
        JR      Z,DRAWTXT
        LD      (TKAGE),A
        ; fall through

; DRAWTXT: the position line, then the time line. The degree sign and
; hemisphere go in the label colour: in 4x6 an S is a 5 with a pixel off.
DRAWTXT: LD     HL,LAT
        LD      BC,'N'*256+'S'
        LD      A,7
        CALL    FMTCO
        LD      HL,FMTBUF
        LD      DE,TROW*256+8
        LD      BC,7*256+XVAL
        CALL    TXTN
        LD      HL,HEMI
        LD      DE,TROW*256+15
        LD      C,XLBL
        CALL    TXTAT
        LD      HL,LON
        LD      BC,'E'*256+'W'
        LD      A,8
        CALL    FMTCO
        LD      HL,FMTBUF
        LD      DE,TROW*256+23
        LD      BC,8*256+XVAL
        CALL    TXTN
        LD      HL,HEMI
        LD      DE,TROW*256+31
        LD      C,XLBL
        CALL    TXTAT
        ; fall through

; DRAWBOT: the time line: the fix's UTC date and time.
DRAWBOT: CALL   TSDATE
        RET     C
        LD      HL,DTSTR
        LD      DE,BROW*256+0
        LD      BC,20*256+XVAL
        CALL    TXTN
        LD      HL,SUTC
        LD      DE,BROW*256+20
        LD      BC,4*256+XLBL
        JP      TXTN

; LONX: longitude string HL -> map x in A (0-159).
LONX:   CALL    PARS10
        LD      HL,1800
        ADD     HL,DE
        LD      C,MW-1
        JR      SCALE

; LATY: latitude string HL -> map y in A (0-79).
LATY:   CALL    PARS10
        LD      HL,900
        OR      A
        SBC     HL,DE
        LD      C,MAPH-1
        ; fall through

; SCALE: A = min(C, round(HL * 2 / 45)), HL tenths of a degree from the
; map's left or top edge (negative reads 0). 160/360 = 80/180 = 2/45.
SCALE:  BIT     7,H
        JR      Z,SC1
        LD      HL,0
SC1:    ADD     HL,HL
        LD      DE,22
        ADD     HL,DE
        PUSH    BC
        LD      C,45
        CALL    DIV8
        POP     BC
        LD      A,H
        OR      A
        JR      NZ,SC2
        LD      A,L
        CP      C
        RET     C
SC2:    LD      A,C
        RET

; PARS10: "[-]ddd[.d...]" at HL -> DE = signed tenths of a degree,
; truncated. cJSON prints tiny magnitudes with an exponent ("1.2e-05");
; any 'e' reads as 0. Clobbers A,BC,HL.
PARS10: LD      C,0             ; C: negative
        LD      A,(HL)
        CP      '-'
        JR      NZ,PT0
        INC     C
        INC     HL
PT0:    PUSH    HL
        LD      DE,0
PT1:    LD      A,(HL)
        SUB     '0'
        CP      10
        JR      NC,PT2
        CALL    DEX10A
        INC     HL
        JR      PT1
PT2:    LD      A,(HL)
        CP      '.'
        LD      A,0
        JR      NZ,PT3
        INC     HL
        LD      A,(HL)
        SUB     '0'
        CP      10
        JR      C,PT3
        XOR     A
PT3:    CALL    DEX10A          ; integer*10 + tenths
        POP     HL
PT4:    LD      A,(HL)          ; an exponent anywhere: 0
        OR      A
        JR      Z,PT5
        INC     HL
        OR      20H
        CP      'e'
        JR      NZ,PT4
        LD      DE,0
PT5:    DEC     C
        RET     NZ
        LD      A,E             ; negate
        CPL
        LD      E,A
        LD      A,D
        CPL
        LD      D,A
        INC     DE
        RET

; FMTCO: coordinate string HL -> FMTBUF, "ddd.dddd" right-justified in
; A cells, without the sign; HEMI gets the degree sign and hemisphere
; letter (B if positive, C if negative). At most 4 decimals.
FMTCO:  PUSH    AF
        LD      A,(HL)
        CP      '-'
        JR      NZ,FC0
        LD      B,C
        INC     HL
FC0:    LD      A,B
        LD      (HEMI+1),A
        LD      DE,ROWBUF+16
        CALL    CPDIG
        LD      A,(HL)
        CP      '.'
        JR      NZ,FC3
        LD      (DE),A
        INC     HL
        INC     DE
        LD      C,4
FC2:    LD      A,(HL)
        SUB     '0'
        CP      10
        JR      NC,FC3
        LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DEC     C
        JR      NZ,FC2
FC3:    XOR     A
        LD      (DE),A
        LD      A,E
        SUB     (ROWBUF+16) AND 0FFH
        LD      C,A             ; length
        POP     AF
        SUB     C               ; leading spaces
        LD      HL,FMTBUF
        JR      C,FC5
        JR      Z,FC5
        LD      B,A
FC4:    LD      (HL),' '
        INC     HL
        DJNZ    FC4
FC5:    EX      DE,HL           ; DE = destination
        LD      HL,ROWBUF+16
        LD      B,0
        INC     C               ; and the NUL
        LDIR
        LD      A,7FH           ; the font's degree sign
        LD      (HEMI),A
        RET

; CPDIG: copy decimal digits from HL to DE. Clobbers A.
CPDIG:  LD      A,(HL)
        SUB     '0'
        CP      10
        RET     NC
        LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        JR      CPDIG
