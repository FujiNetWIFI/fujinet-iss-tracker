; json.inc -- FujiNet-side JSON: GET, parse, query.
;
; The Intellivision client's flow (intv/fujinet.bas), on the Astrocade
; mailbox. The network device takes three commands for it:
;
;   0FCH channel mode  two 1-byte params; the mode is the second (JSON = 1)
;   50H  PARSE         no params: parse the body FujiNet-side
;   51H  QUERY         no params; the path is the payload. STATUS then
;                      reports the value's length and READ fetches it.
;
; Two traps, both from the Intellivision port:
;  * settle the deferred HTTP GET with STATUS BEFORE switching to JSON
;    mode: in JSON mode STATUS reports the query result (zero, EOF) and
;    the settle loop would never see the body arrive;
;  * end every QUERY payload with an explicit NUL: the firmware copies it
;    into an uninitialised buffer and reads it as a C string, so a
;    shorter path would inherit the tail of the previous, longer one.

NCJSON  EQU     0FCH            ; channel mode
NCPARSE EQU     50H
NCQUERY EQU     51H

; NGET: GET the devicespec the routine at IX streams, let the body land,
; parse it as JSON. Carry on failure.
NGET:   CALL    NCLOSE          ; the previous request's connection
        CALL    NOPEN
        RET     C
        LD      HL,0
        LD      (PRVAVL),HL
        LD      B,40            ; settle bound: ~40 x 4 frames
NG1:    PUSH    BC
        CALL    NSTATUS
        POP     BC
        RET     C
        LD      HL,(AVAIL)
        LD      A,H
        OR      L
        JR      Z,NG2           ; nothing has arrived yet
        LD      DE,(PRVAVL)
        OR      A
        SBC     HL,DE
        JR      Z,NG3           ; two readings agree: it has landed
NG2:    LD      HL,(AVAIL)
        LD      (PRVAVL),HL
        PUSH    BC
        LD      A,4
        CALL    WAITFR
        POP     BC
        DJNZ    NG1
        SCF
        RET
NG3:    LD      E,NCJSON
        LD      L,2
        CALL    NCMD
        XOR     A
        CALL    FNPARB
        LD      A,1
        CALL    FNPARB
        LD      B,4
        CALL    NACK
        RET     C
        LD      E,NCPARSE
        LD      L,0
        CALL    NCMD
        LD      B,8
        JP      NACK

; QVALUE: QSUF = HL, then NQUERY.
QVALUE: LD      (QSUF),HL
        ; fall through

; NQUERY: query QPRE + [QIDX, decimal, unless 0FFH] + QSUF and copy the
; value -- at most B (1+) characters, up to its CR/LF -- to DE, NUL-
; terminated. Carry on failure or an empty value.
NQUERY: PUSH    DE
        PUSH    BC
        LD      E,NCQUERY
        LD      L,0
        CALL    NCMD
        LD      HL,(QPRE)
        CALL    FNTXSTR
        LD      A,(QIDX)
        CP      0FFH
        JR      Z,NQ1
        CP      10
        JR      C,NQ0
        LD      B,'0'-1         ; two digits (crew lists, 10-12)
NQ00:   INC     B
        SUB     10
        JR      NC,NQ00
        ADD     A,10
        PUSH    AF
        LD      A,B
        CALL    FNTXBYT
        POP     AF
NQ0:    ADD     A,'0'
        CALL    FNTXBYT
NQ1:    LD      HL,(QSUF)
        CALL    FNTXSTR
        XOR     A               ; the NUL (see above)
        CALL    FNTXBYT
        LD      B,4
        CALL    NACK
        JR      C,NQF
        CALL    NSTATUS
        JR      C,NQF
        LD      HL,(AVAIL)
        LD      A,H
        OR      L
        JR      Z,NQF
        CALL    NREAD
        JR      C,NQF
        POP     BC
        POP     DE
        LD      HL,(RXLEN)      ; B = min(B, RXLEN)
        LD      A,H
        OR      A
        JR      NZ,NQ2
        LD      A,L
        OR      A
        SCF
        RET     Z
        CP      B
        JR      NC,NQ2
        LD      B,A
NQ2:    LD      HL,FNRDATA      ; the value sits in slice 0
NQ3:    LD      A,(HL)
        CP      20H
        JR      C,NQ4           ; CR/LF ends it
        LD      (DE),A
        INC     HL
        INC     DE
        DJNZ    NQ3
NQ4:    XOR     A
        LD      (DE),A
        RET
NQF:    POP     BC
        POP     DE
        SCF
        RET

; ---- devicespecs and paths -------------------------------------------------
; Position and ground track from wheretheiss.at (TLS only: plain HTTP
; answers 301). The crew from the community people-in-space feed, which
; tracks crew changes; open-notify's astros.json, the other clients'
; source, has not been updated since 2024.

UPOS:   LD      HL,SUPOS
        JP      FNTXSTR
UCREW:  LD      HL,SUCREW
        JP      FNTXSTR

SUPOS:  DB      "N:HTTPS://api.wheretheiss.at/v1/satellites/25544",0
SUTRK:  DB      "N:HTTPS://api.wheretheiss.at/v1/satellites/25544"
        DB      "/positions?timestamps=",0
SUCREW: DB      "N:HTTPS://corquaid.github.io/international-space-"
        DB      "station-APIs/JSON/people-in-space.json",0
SQLAT:  DB      "/latitude",0
SQLON:  DB      "/longitude",0
SQTS:   DB      "/timestamp",0
SQNUM:  DB      "/number",0
SPEOPL: DB      "/people/",0
SQNAME: DB      "/name",0
SQCRFT: DB      "/spacecraft",0
SSLASH: DB      "/"
SEMPTY: DB      0
