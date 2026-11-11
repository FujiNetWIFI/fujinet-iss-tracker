; track.inc -- the ground track: where the ISS will be, every 5 minutes
; for the next 100 (about one orbit), as the Atari and ADAM clients draw
; it. wheretheiss.at takes at most 10 timestamps a call and about one call
; a second, so it is two calls, each after a pause.

; GETTRK: refill TRACK from the last fix's timestamp. Carry on failure
; (the points that did land stay on the map).
GETTRK: LD      HL,TRACK        ; forget the old track
        LD      B,TRACKN
GK0:    LD      (HL),0
        INC     HL
        LD      (HL),0FFH
        INC     HL
        DJNZ    GK0
        XOR     A
        LD      (TKN),A
        IF      DEMO
        LD      HL,DMTRK
        LD      B,TRACKN
GKD:    PUSH    BC
        LD      DE,TLAT
        LD      B,12
        CALL    STRNCP
        LD      DE,TLON
        LD      B,12
        CALL    STRNCP
        PUSH    HL
        CALL    TKPUT
        POP     HL
        POP     BC
        DJNZ    GKD
        ELSE
        LD      HL,TS           ; the streamer steps this 5 minutes a point
        LD      DE,TBUF
        LD      B,11
        CALL    STRNCP
        LD      A,2             ; two calls of 10
GK1:    LD      (TMPY),A
        LD      A,75            ; the API's rate limit
        CALL    WAITFR
        LD      IX,UTRK
        CALL    NGET
        RET     C
        LD      HL,SSLASH
        LD      (QPRE),HL
        XOR     A
        LD      (QIDX),A
GK2:    LD      HL,SQLAT
        LD      DE,TLAT
        LD      B,12
        CALL    QVALUE
        RET     C
        LD      HL,SQLON
        LD      DE,TLON
        LD      B,12
        CALL    QVALUE
        RET     C
        CALL    TKPUT
        LD      HL,QIDX
        INC     (HL)
        LD      A,(HL)
        CP      10
        JR      C,GK2
        LD      A,(TMPY)
        DEC     A
        JR      NZ,GK1
        ENDIF
        XOR     A
        LD      (TKAGE),A
        RET

; TKPUT: TLAT/TLON -> the next TRACK point.
TKPUT:  LD      HL,TLON
        CALL    LONX
        LD      (TMPX),A
        LD      HL,TLAT
        CALL    LATY
        LD      B,A
        LD      A,(TKN)
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,TRACK
        ADD     HL,DE
        LD      A,(TMPX)
        LD      (HL),A
        INC     HL
        LD      (HL),B
        LD      HL,TKN
        INC     (HL)
        RET

; UTRK: stream the positions URL with the next 10 timestamps.
UTRK:   LD      HL,SUTRK
        CALL    FNTXSTR
        LD      C,10
UT1:    PUSH    BC
        CALL    TSADD
        LD      HL,TBUF
        CALL    FNTXSTR
        POP     BC
        DEC     C
        RET     Z
        LD      A,','
        CALL    FNTXBYT
        JR      UT1
