; input.inc -- keypad and hand-controller scanning.
;
; From fujinet-news/clients/astrocade (netcat's full matrix), trimmed to
; the edge-detected poll: the tracker only takes single key presses.
;
; The 24-key keypad reads as four column ports (KEY0 14H rightmost .. KEY3
; 17H leftmost), active-high bits 0-5; the player 1 handle is port 10H,
; active-high U/D/L/R/T in bits 0-4. Everything folds into one event space.

EVNONE  EQU     0
EVUP    EQU     1
EVDOWN  EQU     2
EVLEFT  EQU     3
EVRIGHT EQU     4
EVTRIG  EQU     5
EVCE    EQU     6               ; CE  -- backspace / delete
EVEQ    EQU     7               ; =   -- accept / send
EVDOT   EQU     8               ; .
EVCLR   EQU     9               ; C   -- hang up / cancel
EVMR    EQU     0AH             ; MR
EVMS    EQU     0BH             ; MS
EVCH    EQU     0CH             ; CH
EVPCT   EQU     0DH             ; %
EVDIV   EQU     0EH             ; /
EVMUL   EQU     0FH             ; x
EVMIN   EQU     10H             ; -
EVPLU   EQU     11H             ; +
EVD0    EQU     20H             ; digits: EVD0+n

; INPOLL: A = a freshly pressed event, or EVNONE. No auto-repeat.
INPOLL: CALL    KEYRAW
        LD      HL,V_KEY
        CP      (HL)
        JR      NZ,IPNEW
        XOR     A               ; held: already reported
        RET
IPNEW:  LD      (HL),A          ; HL = V_KEY; a release reads EVNONE
        OR      A
        RET

; KEYRAW: A = the event for whatever is pressed right now, or EVNONE.
; First match wins; a diagonal on the stick reduces to its lowest set bit so
; it cannot look like two keys. Clobbers A,B,C,D,E,H,L.
KEYRAW: LD      HL,KPTAB
        LD      B,4
KRCOL:  LD      C,(HL)
        INC     HL
        IN      A,(C)
        LD      D,A
        LD      E,6
KRBIT:  LD      A,(HL)
        INC     HL
        SRL     D
        JR      NC,KRB2
        OR      A
        RET     NZ              ; pressed, and mapped
KRB2:   DEC     E
        JR      NZ,KRBIT
        DJNZ    KRCOL
        IN      A,(SW0)         ; the stick
        AND     1FH
        RET     Z
        LD      D,A
        NEG
        AND     D
        LD      HL,STKMAP
KRSTK:  SRL     A
        JR      C,KRSTK1
        INC     HL
        JR      KRSTK
KRSTK1: LD      A,(HL)
        RET

; Column port, then its six bit codes, bit 0 (bottom key) first.
KPTAB:  DB      KEY0
        DB      EVPCT,EVDIV,EVMUL,EVMIN,EVPLU,EVEQ      ; % / x - + =
        DB      KEY1
        DB      EVDOWN,EVCH,EVD0+9,EVD0+6,EVD0+3,EVDOT  ; v CH 9 6 3 .
        DB      KEY2
        DB      EVUP,EVMS,EVD0+8,EVD0+5,EVD0+2,EVD0     ; ^ MS 8 5 2 0
        DB      KEY3
        DB      EVCLR,EVMR,EVD0+7,EVD0+4,EVD0+1,EVCE    ; C MR 7 4 1 CE
STKMAP: DB      EVUP,EVDOWN,EVLEFT,EVRIGHT,EVTRIG
