; iss.asm -- ISS Tracker for the Bally Astrocade + FujiNet.
;
; A world map in as much colour as the machine can show, the ISS on it, a
; trail of where it has been and the ground track of where it is going,
; latitude/longitude and UTC time, refreshed every minute; keypad 1 lists
; the people in space, keypad 2 refetches the ground track.
;
; Colour: the Astrocade has 2 bits per pixel and 8 colour registers, 4 for
; the left of the HORCB column and 4 for the right. A line interrupt
; reloads them band by band down the screen (raster.inc), from a table
; tools/mkmap.py fits to NASA's Blue Marble (map.inc): eight terrain and
; sea colours on the map at once, four of them on any one line. Colour 0
; is the sea everywhere (the text bands' background too), colour 3 the
; overlays (satellite, trail, track) in every band, cycled red-pink-magenta;
; the map's colours stay clear of those, so land, sea and the ISS are
; always distinct.
;
; ROM: 0000H-1AFFH of the 8K window (6,912 bytes); 1B00H+ is the mailbox,
; build.sh stamps the "FUJI" claim at 1CFCH. RAM: screen RAM past the 92
; visible lines (4E60H-4FBFH).
;
; Interrupts are ON (IM 2, I = 4FH, vector in screen RAM) -- the family's
; DI rule bent the way the M.U.L.E. client bends it: the ISR reads no cart
; hotspot, so mailbox transactions are safe with it running, and with
; I = 4FH refresh cycles land in screen RAM, never on a hotspot page.

        INCLUDE "HVGLIB.H"
        INCLUDE "fujinet.inc"
        INCLUDE "build/flags.inc"       ; DEMO EQU 0/1, from build.sh

; ---- screen geometry ----------------------------------------------------
LINES   EQU     92              ; visible rows
MAPTOP  EQU     6               ; map rows 6-85; text rows 0-5 and 86-91
MAPH    EQU     80              ; 160x80 map, 2:1 like the world
BANDOFS EQU     1               ; a band's line interrupt fires on the last
                                ; scanline of the row above it (a row is
                                ; two scanlines); the ISR then writes into
                                ; the band's own first scanline
TXTLN   EQU     2*(MAPTOP+MAPH)-BANDOFS ; the bottom text band
VBLLN   EQU     255             ; the frame interrupt: below the picture,
                                ; reloads the top text band for next frame
TROW    EQU     0               ; text row of the position line
BROW    EQU     14              ; text row of the time / status line
TRAILN  EQU     32              ; trail fixes kept (one a minute)
TRACKN  EQU     20              ; ground-track points (every 5 minutes)

; ---- colours (byte = hue<<3 | luma; MAME's palette) ---------------------
TXWHT   EQU     07H             ; text, colour 1
TXYEL   EQU     76H             ; labels, colour 2
TXORG   EQU     5FH             ; crew spacecraft, colour 1 right of HORCB
; XPAND pairs: foreground*4 + background; the background is always the sea
XVAL    EQU     1*4             ; white values
XLBL    EQU     2*4             ; yellow labels
XOVL    EQU     3*4             ; overlay colour: the "ISS" legend

; ---- RAM ----------------------------------------------------------------
; 4000H-4E5FH is the picture. Everything below it is ours. ROWBUF must
; not cross a page (COMPOSE ends a row on its low byte).
ROWBUF  EQU     4E60H           ; 40: COMPOSE's row; text scratch otherwise
TRAIL   EQU     4E88H           ; 64: TRAILN x,y ring (y 0FFH = empty)
TRACK   EQU     TRAIL+2*TRAILN  ; 40: TRACKN x,y -- contiguous with TRAIL:
                                ; COMPOSE scans both as one list
LAT     EQU     TRACK+2*TRACKN  ; 13: latitude, as the JSON gave it
LON     EQU     LAT+13          ; 13: longitude
TS      EQU     LON+13          ; 12: epoch seconds, decimal
VECTOR  EQU     4F16H           ; 2: IM 2 vector (I = 4FH), even
FRAMES  EQU     4F18H           ; 2: frame count (frame ISR)
BANDP   EQU     4F1AH           ; 2: next band entry to load
BANDTB  EQU     4F1CH           ; 2: this screen's band table
V_KEY   EQU     4F1EH           ; input: last raw key, for edges

AVAIL   EQU     4F20H           ; 2: NET_STATUS bytes waiting
RXLEN   EQU     4F22H           ; 2: reply length, captured after READ
PRVAVL  EQU     4F24H           ; 2: settle loop's previous reading
FIX     EQU     4F26H           ; nonzero once a position has landed
SATX    EQU     4F27H           ; satellite map x (0-159)
SATY    EQU     4F28H           ; satellite map y (0-79)
TRH     EQU     4F29H           ; trail ring head: next slot to write
TKN     EQU     4F2AH           ; track points held
TKAGE   EQU     4F2BH           ; fixes since the track was fetched
WAITC   EQU     4F2CH           ; 2: frames left before the next fetch
QPRE    EQU     4F2EH           ; 2: query path prefix (string)
QIDX    EQU     4F30H           ; query path index, 0FFH = none
QSUF    EQU     4F31H           ; 2: query path suffix (string)
CRN     EQU     4F33H           ; crew: people listed
CROW    EQU     4F34H           ; COMPOSE: map row
CRLE    EQU     4F35H           ; 2: COMPOSE: RLE pointer
CDST    EQU     4F37H           ; 2: COMPOSE: screen pointer
TMPX    EQU     4F39H           ; scratch
TMPY    EQU     4F3AH
HEMI    EQU     4F3BH           ; 3: degree sign, hemisphere letter, NUL
VAREND  EQU     4F3EH
STACK   EQU     4FC0H           ; grows down; 4FC0H+ is the BIOS's

; scratch inside ROWBUF (never live during a COMPOSE)
WORK    EQU     ROWBUF          ; 12: epoch digits under long division
DTSTR   EQU     ROWBUF+12       ; 20: "YYYY-MM-DD HH:MM:SS"
FMTBUF  EQU     ROWBUF          ; 12: a coordinate formatted for display
TBUF    EQU     ROWBUF          ; 12: track timestamp being streamed
TLAT    EQU     ROWBUF+12       ; 13: a track point's latitude
TLON    EQU     ROWBUF+25       ; 13: and longitude (ends ROWBUF+38)
CRBUF   EQU     ROWBUF          ; 26: a crew name or spacecraft

        IF      (ROWBUF AND 0FFH) > 0FFH-40
        ERROR   "ROWBUF crosses a page"
        ENDIF
        IF      VAREND > STACK-64
        ERROR   "variables run into the stack"
        ENDIF
        IF      ROWBUF < NORMEM+LINES*BYTEPL
        ERROR   "RAM overlaps the picture"
        ENDIF

; MB_* labels are module fences for tools/checksize.py's budget table.
        ORG     FIRSTC
MB_MAIN:
        DB      55H             ; menued-cartridge sentinel
        DW      MENUST          ; chain to the on-board SELECT GAME list
        DW      PRGNAM
        DW      PRGSTR
PRGNAM: DB      "ISS TRACKER"
        DB      0

PRGSTR: DI
        LD      SP,STACK
        SYSTEM  INTPC
        DO      SETOUT
        DB      LINES*2
        DB      0               ; HORCB: the band table takes over
        DB      0               ; INMOD: no interrupts until INTON
        DO      COLSET
        DW      PALBOOT
        DO      FILL            ; picture and the RAM below it, through
        DW      NORMEM          ; 4EFFH: SELECT GAME leaves stale text
        DW      0F00H
        DB      0
        EXIT
        LD      HL,4F00H        ; the rest of the variables
        LD      B,VAREND-4F00H
CLRV:   LD      (HL),0
        INC     HL
        DJNZ    CLRV
        LD      HL,TRAIL        ; trail and track empty: y = 0FFH
        LD      B,TRAILN+TRACKN
CLRT:   INC     HL
        LD      (HL),0FFH
        INC     HL
        DJNZ    CLRT
        LD      A,0FFH
        LD      (TKAGE),A

        ; The keypress that picked us off the on-board menu is still
        ; down. Drain it, or the main loop takes it as a command.
KWAIT:  CALL    KEYRAW
        OR      A
        JR      NZ,KWAIT

        LD      HL,MAPTB
        LD      (BANDTB),HL
        CALL    INTON
        CALL    MAPSCR          ; map, labels, "connecting"
        IF      DEMO
        CALL    DEMOTRL
        ELSE
BOOTCK: CALL    FNCHECK
        JR      Z,MAIN
        LD      HL,SNOFN
        CALL    STATUS
        CALL    KEYWAIT
        LD      HL,SCONN
        CALL    STATUS
        JR      BOOTCK
        ENDIF

; ---- the minute loop ------------------------------------------------------
MAIN:   CALL    GETPOS
        JR      C,MFAIL
        CALL    NEWFIX
        LD      A,(TKN)         ; no track yet, or 15 fixes old: refetch
        OR      A
        JR      Z,MTRK
        LD      A,(TKAGE)
        CP      15
        JR      C,MDRAW
MTRK:   CALL    GETTRK
MDRAW:  CALL    COMPOSE
        LD      HL,60*60        ; a minute of frames
        JR      IDLE
MFAIL:  LD      HL,SFAIL        ; keep the last position; retry soon
        CALL    STATUS
        LD      HL,5*60
IDLE:   LD      (WAITC),HL
IDL1:   LD      A,1
        CALL    WAITFR
        CALL    INPOLL
        CP      EVD0+1
        JR      Z,ICREW
        CP      EVD0+2
        JR      Z,ITRK
        LD      HL,(WAITC)
        DEC     HL
        LD      (WAITC),HL
        LD      A,H
        OR      L
        JR      NZ,IDL1
        JR      MAIN
ICREW:  CALL    CREW
        CALL    MAPSCR
        JR      IDL1
ITRK:   LD      A,(FIX)         ; the track starts from the last fix
        OR      A
        JR      Z,IDL1
        LD      HL,STRKG
        CALL    STATUS
        CALL    GETTRK
        CALL    DRAWBOT
        CALL    COMPOSE
        JR      IDL1

; MAPSCR: the map screen from scratch: band table, labels, the last fix's
; text (or "connecting"), map + overlays.
MAPSCR: LD      HL,MAPTB
        LD      (BANDTB),HL
        CALL    CLRSCR
        LD      HL,SISS
        LD      DE,TROW*256+0
        LD      C,XOVL
        CALL    TXTAT
        LD      HL,SLAT
        LD      DE,TROW*256+4
        LD      C,XLBL
        CALL    TXTAT
        LD      HL,SLON
        LD      DE,TROW*256+19
        LD      C,XLBL
        CALL    TXTAT
        LD      HL,SKEYS
        LD      DE,BROW*256+25
        LD      C,XLBL
        CALL    TXTAT
        LD      A,(FIX)         ; the last fix's text, if there is one
        OR      A
        JR      Z,MS1
        CALL    DRAWTXT
        JP      COMPOSE
MS1:    LD      HL,SCONN
        CALL    STATUS
        JP      COMPOSE

; STATUS: message HL over the time field of the bottom line.
STATUS: LD      DE,BROW*256+0
        LD      C,XVAL
        LD      B,24
        JP      TXTN

; KEYWAIT: wait for a fresh key press.
KEYWAIT: LD     A,1
        CALL    WAITFR
        CALL    INPOLL
        OR      A
        JR      Z,KEYWAIT
        RET

; ---- data -----------------------------------------------------------------
MB_DATA:
; COLSET order: left colours 3,2,1,0 then right 3,2,1,0.
PALBOOT: DB     52H,TXYEL,TXWHT,MAPSEA
        DB      52H,TXYEL,TXWHT,MAPSEA

; Band tables (raster.inc): 6 bytes an entry -- HORCB, left colours 2,1,
; right colours 2,1, then the INLIN of the next entry's interrupt. The
; first entry is loaded by the frame interrupt; the entry whose next line
; is VBLLN is the last. Colours 0 and 3 never change band to band.
MAPTB:  DB      0,TXYEL,TXWHT,TXYEL,TXWHT,2*MAPTOP-BANDOFS  ; top text
        INCLUDE "bands.inc"                                 ; MAPBND...
        DB      0,TXYEL,TXWHT,TXYEL,TXWHT,VBLLN             ; bottom text

; The crew screen: names left of column 25 in white, their spacecraft
; right of it in orange -- one HORCB split, no extra drawing.
CREWTB: DB      0,TXYEL,TXWHT,TXYEL,TXWHT,2*MAPTOP-BANDOFS
        DB      25,TXYEL,TXWHT,TXYEL,TXORG,TXTLN
        DB      0,TXYEL,TXWHT,TXYEL,TXWHT,VBLLN

; The shared 8x8 ISS bitmap (every FujiNet ISS client draws this one).
SATBMP: DB      20H,50H,0A4H,58H,1AH,05H,0AH,04H

SISS:   DB      "ISS",0
SLAT:   DB      "LAT",0
SLON:   DB      "LON",0
SUTC:   DB      "UTC",0
SKEYS:  DB      "1 CREW 2 TRACK",0
SCONN:  DB      "CONNECTING...",0
SFAIL:  DB      "FETCH FAILED, RETRYING",0
STRKG:  DB      "FETCHING GROUND TRACK",0
SNOFN:  DB      "NO FUJINET - ANY KEY",0
SCREWT: DB      "PEOPLE IN SPACE",0
SCREWK: DB      "ANY KEY: MAP",0
SLOAD:  DB      "LOADING...",0

        IF      DEMO
MB_DEMO:
        INCLUDE "demo.inc"
        ENDIF

MB_RASTER:
        INCLUDE "raster.inc"
MB_DRAW:
        INCLUDE "mapdraw.inc"
MB_MAP:
        INCLUDE "map.inc"
MB_POS:
        INCLUDE "position.inc"
MB_TIME:
        INCLUDE "time.inc"
MB_TRACK:
        INCLUDE "track.inc"
MB_CREW:
        INCLUDE "crew.inc"
MB_JSON:
        INCLUDE "json.inc"
MB_NET:
        INCLUDE "net.inc"
MB_INPUT:
        INCLUDE "input.inc"
MB_GFX:
        INCLUDE "gfx.inc"
MB_FONT:
        INCLUDE "font.inc"
MB_FUJILIB:
        INCLUDE "fujilib.inc"
MB_END:
