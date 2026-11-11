; raster.inc -- the line interrupt that recolours the screen band by band.
;
; The Astrocade interrupts the Z80 when the scanline counter matches INLIN
; (port 0FH, counted in scanlines: a pixel row is two). Each interrupt
; loads one 6-byte entry of the current band table: HORCB (the left/right
; palette split, in byte columns), colours 2 and 1 of the left palette
; (registers 6, 5) and of the right (2, 1), and the INLIN of the next
; entry's interrupt. Colour 0 (the sea, the background) and colour 3 (the
; overlays) are never in a band entry; the frame interrupt cycles colour 3.
;
; Timing. Colour writes take effect at once, so a band's five writes must
; fall inside the band's first scanline: after the scanline above it ends,
; before its own ends (113.75 CPU cycles a scanline). The interrupt fires
; at the START of the scanline above (BANDOFS = 1); the ISR pads with NOPs
; (BPAD) so its first write lands just past that scanline, and the five
; writes span 70 cycles, which leaves ~40 cycles for interrupt latency: a
; long instruction in the main program (the idle loop HALTs, so then there
; is none). MAME draws a scanline when the next begins, from whatever the
; registers hold then, and runs whole instructions -- so in MAME it is an
; instruction's START that must clear the boundary. Measured in MAME with
; the program idle (README.md, "Checking the raster"): BPAD 4-13 gives
; clean edges, 3 or less paints the row above, 14 or more misses the
; band's first scanline. 5 sits at the low end of that window, so the
; worst latency of a busy main program (23 cycles, under 6 NOPs) still
; lands inside it.
;
; The colour block port (0BH) takes the register number on A8-A10, which
; OUTI drives from B after decrementing it: B=7 writes 6, then 5; B=3
; writes 2, then 1.

BPAD    EQU     5               ; NOPs before the first write (measured)

; INTON: IM 2 through VECTOR; the frame interrupt starts the chain.
INTON:  DI
        LD      HL,VBISR
        LD      (VECTOR),HL
        LD      A,4FH           ; I: refresh cycles stay in screen RAM
        LD      I,A
        IM      2
        LD      A,VECTOR AND 0FFH
        OUT     (INFBK),A
        LD      A,VBLLN
        OUT     (INLIN),A
        LD      A,08H           ; screen interrupt on, held until taken
        OUT     (INMOD),A
        EI
        RET

; BANDISR: load the next band. Timed -- see above.
BANDISR: PUSH   AF
        PUSH    BC
        PUSH    HL
        LD      HL,(BANDP)
        LD      A,(HL)          ; HORCB
        INC     HL
        LD      BC,070BH
        DS      BPAD            ; NOPs (zero bytes)
        OUT     (HORCB),A
        OUTI                    ; colour 6: left 2
        OUTI                    ; colour 5: left 1
        LD      B,3
        OUTI                    ; colour 2: right 2
        OUTI                    ; colour 1: right 1
        LD      A,(HL)          ; the next interrupt's line
        INC     HL
        LD      (BANDP),HL
        OUT     (INLIN),A
        CP      VBLLN
        JR      NZ,BISR1
        LD      HL,VBISR        ; that was the last band: the frame next
        LD      (VECTOR),HL
BISR1:  POP     HL
        POP     BC
        POP     AF
        EI
        RETI

; VBISR: the frame interrupt, below the picture. Loads the table's first
; entry (the top text band; nothing is on screen, so no timing), counts
; the frame and steps the overlay colour every 8 frames.
VBISR:  PUSH    AF
        PUSH    BC
        PUSH    HL
        LD      HL,(BANDTB)
        LD      A,(HL)
        INC     HL
        LD      BC,070BH
        OUT     (HORCB),A
        OUTI
        OUTI
        LD      B,3
        OUTI
        OUTI
        LD      A,(HL)
        INC     HL
        LD      (BANDP),HL
        OUT     (INLIN),A
        LD      HL,(FRAMES)
        INC     HL
        LD      (FRAMES),HL
        LD      A,L
        RRCA
        RRCA
        RRCA
        AND     3
        LD      C,A
        LD      B,0
        LD      HL,OVLCYC
        ADD     HL,BC
        LD      A,(HL)
        OUT     (COL3R),A
        OUT     (COL3L),A
        LD      HL,BANDISR
        LD      (VECTOR),HL
        POP     HL
        POP     BC
        POP     AF
        EI
        RETI

; The overlay pulse: red, pink, magenta, pink. tools/mkmap.py keeps every
; map colour clear of these (its OVERLAY list -- change both together).
OVLCYC: DB      52H,4CH,2BH,4CH

; WAITFR: wait A frames. HALTs between interrupts, so the band ISRs start
; with no latency while the program idles. Clobbers A,B,HL.
WAITFR: LD      B,A
WF0:    LD      HL,FRAMES
        LD      A,(HL)
WF1:    HALT
        CP      (HL)
        JR      Z,WF1
        DJNZ    WF0
        RET
