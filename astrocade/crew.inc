; crew.inc -- keypad 1: the people in space, as the Lynx, Atari, CoCo and
; ADAM clients list them. Names left of column 25, spacecraft right of it;
; the crew band table splits the palette there, so each column has its
; own colour without drawing it twice. Up to 13 people fit.

CRMAX   EQU     13

CREW:   LD      HL,CREWTB
        LD      (BANDTB),HL     ; from the next frame
        CALL    CLRSCR
        LD      HL,SCREWT
        LD      DE,0*256+0
        LD      C,XLBL
        CALL    TXTAT
        LD      HL,SCREWK
        LD      DE,BROW*256+0
        LD      C,XLBL
        CALL    TXTAT
        LD      HL,SLOAD
        LD      DE,1*256+0
        LD      C,XVAL
        CALL    TXTAT
        IF      DEMO
        LD      HL,DMCN
        LD      DE,CRBUF
        LD      B,3
        CALL    STRNCP
        LD      HL,DMCREW
        LD      (QPRE),HL       ; DEMO: the walk through the canned names
        ELSE
        LD      IX,UCREW
        CALL    NGET
        JP      C,CRFAIL
        LD      HL,SEMPTY
        LD      (QPRE),HL
        LD      A,0FFH
        LD      (QIDX),A
        LD      HL,SQNUM
        LD      DE,CRBUF
        LD      B,3
        CALL    QVALUE
        JP      C,CRFAIL
        ENDIF
        LD      HL,CRBUF        ; "PEOPLE IN SPACE: n"
        LD      DE,0*256+16
        LD      C,XVAL
        CALL    TXTAT
        LD      HL,CRBUF
        CALL    PU8
        CP      CRMAX+1
        JR      C,CR0
        LD      A,CRMAX
CR0:    LD      (CRN),A
        XOR     A
        LD      (QIDX),A
CR1:    LD      A,(QIDX)
        LD      HL,CRN
        CP      (HL)
        JR      NC,CRDONE
        IF      DEMO
        LD      HL,(QPRE)
        LD      DE,CRBUF
        LD      B,24
        CALL    STRNCP
        LD      (QPRE),HL
        ELSE
        LD      HL,SPEOPL
        LD      (QPRE),HL
        LD      HL,SQNAME
        LD      DE,CRBUF
        LD      B,24
        CALL    QVALUE
        JP      C,CRFAIL
        ENDIF
        LD      A,(QIDX)
        INC     A
        LD      D,A
        LD      E,0
        LD      HL,CRBUF
        LD      BC,25*256+XVAL
        CALL    TXTN
        IF      DEMO
        LD      HL,(QPRE)
        LD      DE,CRBUF
        LD      B,15
        CALL    STRNCP
        LD      (QPRE),HL
        ELSE
        LD      HL,SQCRFT
        LD      DE,CRBUF
        LD      B,15
        CALL    QVALUE
        JP      C,CRFAIL
        ENDIF
        LD      A,(QIDX)
        INC     A
        LD      D,A
        LD      E,25
        LD      HL,CRBUF
        LD      BC,15*256+XVAL
        CALL    TXTN
        LD      HL,QIDX
        INC     (HL)
        JR      CR1
CRFAIL: LD      HL,SFAIL
        LD      DE,1*256+0
        LD      BC,24*256+XVAL
        CALL    TXTN
CRDONE: JP      KEYWAIT
