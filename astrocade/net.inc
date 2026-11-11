; net.inc -- the N: device round trip.
;
; From fujinet-news/clients/astrocade/net.inc (5cardstud's APICALL lineage),
; trimmed: OPEN takes its devicespec from a streaming routine (IX), so the
; ground track can stream timestamps it computes on the fly; the settle
; loop and JSON mode are json.inc's. The rules carried forward:
;
;  * CLOSE belongs at the START of the next request: the first one earns
;    a NAK, which is ignored.
;  * FNRXLL/FNRXLH belong to the most recent transaction, so the reply
;    length is captured immediately after the READ.
;  * The 4th STATUS reply byte is nDevStatus_t and is checked: an HTTP
;    error page still has a readable body. END_OF_FILE is as good as
;    SUCCESS (the server closes after sending; in JSON mode it marks the
;    end of a query result).
;
; All routines return carry SET on failure, clear on success.

; NCMD: begin a network-device transaction. E = command, L = nparam.
NCMD:   LD      A,NETDEV
        JP      FNBEGIN

; NACK: commit with timeout B, then demand an ACK. Carry on failure.
NACK:   CALL    FNCOMMIT
        RET     C
        JR      NZ,NAKBAD
        LD      A,(FNREPLY)
        CP      FCACK
        RET     Z               ; equal: carry already clear
NAKBAD: SCF
        RET

; NCLOSE: close the previous request's connection; the result is ignored.
NCLOSE: LD      E,NCCLOSE
        LD      L,0
        CALL    NCMD
        LD      B,3             ; ~6 s
        JP      FNCOMMIT

; NOPEN: OPEN, as HTTP GET, no translation, the devicespec the routine at
; IX streams.
NOPEN:  LD      E,NCOPEN
        LD      L,2
        CALL    NCMD
        LD      A,NMHTTPG
        CALL    FNPARB
        LD      A,NTRNONE
        CALL    FNPARB
        CALL    CALLIX
        LD      B,8             ; TLS handshakes take a while
        JR      NACK

CALLIX: JP      (IX)

; NSTATUS: one STATUS poll. On success AVAIL = bytes waiting.
NSTATUS: LD     E,NCSTAT
        LD      L,2
        CALL    NCMD
        XOR     A
        CALL    FNPARB
        XOR     A
        CALL    FNPARB
        LD      B,4
        CALL    NACK
        RET     C
        LD      A,(FNRDATA+NSDEVST)
        CP      NDSOK
        JR      Z,NSOK1
        CP      NDSEOF
        JR      NZ,NAKBAD
NSOK1:  LD      HL,(FNRDATA+NSAVLO)
        LD      (AVAIL),HL
        OR      A               ; clear carry
        RET

; NREAD: READ min(AVAIL, RXMAX) bytes into the reply window and capture
; the reply length.
NREAD:  LD      HL,(AVAIL)
        LD      DE,RXMAX
        OR      A
        SBC     HL,DE
        JR      C,NRD1          ; avail < clamp: take avail
        LD      H,D
        LD      L,E
        JR      NRD2
NRD1:   ADD     HL,DE
NRD2:   PUSH    HL
        LD      E,NCREAD
        LD      L,1
        CALL    NCMD
        LD      A,2             ; one 2-byte parameter: the length, LE
        CALL    FNTXBYT
        POP     HL
        PUSH    HL
        LD      A,L
        CALL    FNTXBYT
        POP     HL
        LD      A,H
        CALL    FNTXBYT
        LD      B,8
        CALL    NACK
        RET     C
        LD      HL,(FNRXLL)     ; capture NOW: the next transaction's
        LD      (RXLEN),HL      ; reply length would replace it
        RET                     ; carry clear (NACK)
