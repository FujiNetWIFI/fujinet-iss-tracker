; gfx.inc -- the 4x6 text renderer.
;
; From netcat/astrocade/gfx.inc (itself from the card games): at 2bpp four
; pixels are one byte and a character cell is 4 pixels wide, so every
; glyph row is one byte write and nothing shifts. Text goes through the
; magic EXPANDER: OUT the fg/bg pair to XPAND, reset the expander's nibble
; flip-flop by writing the MAGIC register, and each write through magic
; memory (0000H + screen offset) paints the HIGH nibble of the data as 4
; pixels in those two colours. Drawing is opaque, so a field redraws
; without a clear. The line ISR touches neither MAGIC nor XPAND.
;
; Rows (ROWTAB): text rows 0-13 sit at pixel rows 6*r, row 14 at 86 -- the
; position line is row 0, the time line row 14, the crew list rows 1-13.

MAGEXP  EQU     08H             ; MAGIC value: expand, no shift/rotate/or/xor

; TXTAT: string at HL (NUL-terminated) at char col E, row D, colours C
; (an XPAND pair). TXTN: exactly B cells of the string -- stops at the NUL
; and pads with spaces, so fixed-width fields redraw opaquely. Anything
; outside 20H-7FH draws as '?'. Clobbers everything.
TXTAT:  LD      B,0             ; 0: no pad, stop at NUL
        JR      TXT0
TXTN:   LD      A,B
        OR      A
        RET     Z
TXT0:   LD      A,C
        OUT     (XPAND),A
        CALL    TXTPOS
TXT1:   LD      A,(HL)
        OR      A
        JR      Z,TXT3          ; NUL: pad or stop
        INC     HL
        SUB     20H
        CP      60H
        JR      C,TXT4
        LD      A,'?'-20H
TXT4:   CALL    GLYPH
        LD      A,B
        OR      A
        JR      Z,TXT1          ; unbounded (TXTAT)
        DJNZ    TXT1
        RET
TXT3:   LD      A,B
        OR      A
        RET     Z               ; TXTAT: done at NUL
TXT5:   XOR     A               ; TXTN: space-pad the remainder
        CALL    GLYPH
        DJNZ    TXT5
        RET

; TXTPOS: D,E char row/col -> shadow DE = magic address; preserves the
; primary registers (HL string, B count, C colours).
TXTPOS: PUSH    HL
        PUSH    BC
        LD      A,D
        ADD     A,A
        LD      H,0
        LD      L,A
        LD      BC,ROWTAB
        ADD     HL,BC
        LD      A,(HL)
        INC     HL
        LD      H,(HL)
        LD      L,A
        LD      B,0
        LD      C,E
        ADD     HL,BC           ; HL = row offset + col
        PUSH    HL
        EXX
        POP     DE              ; shadow DE = magic address
        EXX
        POP     BC
        POP     HL
        RET

; GLYPH: draw glyph index A (0-5FH) at the shadow-DE magic address and
; advance it one cell right. Preserves primary HL/BC.
GLYPH:  EXX
        LD      L,A
        LD      H,0
        ADD     HL,HL           ; A*2
        LD      B,H
        LD      C,L
        ADD     HL,HL           ; A*4
        ADD     HL,BC           ; A*6
        LD      BC,FONT46
        ADD     HL,BC           ; HL = glyph rows
        LD      B,6
GLYRW:  LD      A,MAGEXP
        OUT     (MAGIC),A       ; reset the expander nibble flip-flop
        LD      A,(HL)
        LD      (DE),A          ; one row: 4 pixels
        INC     HL
        LD      A,E             ; down one line
        ADD     A,BYTEPL
        LD      E,A
        JR      NC,GLYRW1
        INC     D
GLYRW1: DJNZ    GLYRW
        LD      A,E             ; back up 6 lines, over 1 col
        SUB     6*BYTEPL-1
        LD      E,A
        JR      NC,GLYRW2
        DEC     D
GLYRW2: EXX
        RET

; CLRSCR: the whole picture back to colour 0 (the sea). Clobbers A,BC,DE,HL.
CLRSCR: LD      HL,NORMEM
        LD      DE,NORMEM+1
        LD      BC,LINES*BYTEPL-1
        LD      (HL),0
        LDIR
        RET

ROWTAB: DW      0*240,1*240,2*240,3*240,4*240,5*240,6*240
        DW      7*240,8*240,9*240,10*240,11*240,12*240,13*240
        DW      86*BYTEPL
