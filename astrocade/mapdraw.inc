; mapdraw.inc -- the map with its overlays, rebuilt row by row.
;
; There is no save-under: COMPOSE decodes each map row from ROM (map.inc's
; row RLE) into ROWBUF, ORs in colour-3 pixels for any trail or track point
; on that row and the satellite's sprite row, and copies the row to the
; screen. A byte that did not change is rewritten with the value it
; already had, so the redraw is invisible and only the overlays move.
; About 11 frames for the 80 rows; it runs once a minute.

MW      EQU     160             ; map width, pixels

COMPOSE: LD     HL,MAPRLE
        LD      (CRLE),HL
        LD      HL,NORMEM+MAPTOP*BYTEPL
        LD      (CDST),HL
        XOR     A
        LD      (CROW),A
CMROW:  LD      HL,(CRLE)       ; decode one row into ROWBUF
        LD      DE,ROWBUF
CMDEC:  LD      A,(HL)
        INC     HL
        OR      A
        JP      M,CMRUN
        LD      B,A             ; literal: B bytes follow
CMLIT:  LD      A,(HL)
        LD      (DE),A
        INC     HL
        INC     DE
        DJNZ    CMLIT
        JR      CMCHK
CMRUN:  AND     7FH             ; run: B copies of the next byte
        LD      B,A
        LD      A,(HL)
        INC     HL
CMRN1:  LD      (DE),A
        INC     DE
        DJNZ    CMRN1
CMCHK:  LD      A,E
        CP      (ROWBUF+BYTEPL) AND 0FFH
        JR      NZ,CMDEC
        LD      (CRLE),HL

        LD      A,(CROW)        ; trail and track points on this row
        LD      E,A
        LD      HL,TRAIL
        LD      B,TRAILN+TRACKN
CMOV1:  LD      C,(HL)
        INC     HL
        LD      A,(HL)
        INC     HL
        CP      E
        JR      NZ,CMOV2
        LD      A,C
        CALL    PLOTX
CMOV2:  DJNZ    CMOV1

        LD      A,(FIX)         ; the satellite, centred on the fix
        OR      A
        JR      Z,CMCPY
        LD      A,(CROW)
        ADD     A,4
        LD      HL,SATY
        SUB     (HL)            ; sprite row = row + 4 - SATY
        JR      C,CMCPY
        CP      8
        JR      NC,CMCPY
        LD      C,A
        LD      B,0
        LD      HL,SATBMP
        ADD     HL,BC
        LD      C,(HL)          ; MSB = leftmost pixel
        LD      A,(SATX)
        LD      E,A             ; E = SATX + i; the pixel is E - 4
        LD      B,8
CMSP1:  SLA     C
        JR      NC,CMSP2
        LD      A,E
        SUB     4
        JR      C,CMSP2         ; off the left edge
        CP      MW
        JR      NC,CMSP2        ; off the right edge
        CALL    PLOTX
CMSP2:  INC     E
        DJNZ    CMSP1

CMCPY:  LD      HL,ROWBUF
        LD      DE,(CDST)
        LD      BC,BYTEPL
        LDIR
        LD      (CDST),DE
        LD      HL,CROW
        INC     (HL)
        LD      A,(HL)
        CP      MAPH
        JP      C,CMROW
        RET

; PLOTX: set pixel A (0-159) of ROWBUF to colour 3. Preserves BC,DE,HL.
PLOTX:  PUSH    HL
        PUSH    BC
        LD      C,A
        AND     3
        LD      B,A             ; pixel within the byte, 0 = leftmost
        LD      A,0C0H
        JR      Z,PX2
PX1:    RRCA
        RRCA
        DJNZ    PX1
PX2:    LD      B,A             ; mask
        LD      A,C
        RRCA
        RRCA
        AND     3FH             ; byte
        ADD     A,ROWBUF AND 0FFH
        LD      L,A
        LD      H,ROWBUF/256
        LD      A,(HL)
        OR      B
        LD      (HL),A
        POP     BC
        POP     HL
        RET

; TRPUSH: add map point C=x, B=y to the trail ring, over the oldest.
TRPUSH: LD      A,(TRH)
        ADD     A,A
        LD      E,A
        LD      D,0
        LD      HL,TRAIL
        ADD     HL,DE
        LD      (HL),C
        INC     HL
        LD      (HL),B
        LD      A,(TRH)
        INC     A
        AND     TRAILN-1
        LD      (TRH),A
        RET

        IF      DEMO
; DEMOTRL: the canned 32-minute trail.
DEMOTRL: LD     HL,DMTRL
        LD      DE,TRAIL
        LD      BC,2*TRAILN
        LDIR
        RET
        ENDIF
