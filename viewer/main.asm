.pc=$9000 "IXFLI-200"
start:
    sei
    lda #$35
    sta $01
    lda #$7f
    sta $dc0d
    sta $dd0d
    lda $dc0d
    lda $dd0d
    sta $d418
    lda #0
    sta $d011
    sta $d015
    sta $d020
    sta $d021
    // Relocate the bottom picture pages before enabling the IRQ.
    dec $01
    ldx #0
!:

    .for(var i=0;i<14;i++){
        lda $42c0+(i&7)*1024+floor(i/8)*$8000,x
        sta (i+2)*256,x
    }
    inx
    bne !-
    inc $01
    ldx #0
    lda #(black ? 0 : 15)
!:  sta $d800,x
    sta $d900,x
    sta $da00,x
    sta $db00,x
    // Clear the blank sprite block at $ff40 in the second field.
    .if (black) {sta $ff00,x}
    inx
    bne !-
sprite_positions:
    .for(var s=0;s<8;s++){
        lda #0  // X coordinate filled by the converter
        sta $d000+2*s
        lda #(47-full)
        sta $d001+2*s
    }
sprite_msb:
    lda #0
    sta $d010
    // Only the dedicated 7+1 mask is hires and in front of the bitmap.
sprite_underlays:
    lda #0
    sta $d01b
    sta $d01c
sprite_expanded:
    lda #0
    sta $d01d
    lda #8
    sta $d016
    lda #0
    sta $dd00
    sta $dd02
    // Prime the vertical border before the first picture. Enable DEN after
    // line 48 so this blank frame opens at 51 without fetching any cells.
!high:
    bit $d011
    bpl !high-
!low:
    bit $d011
    bmi !low-
    lda #49
!:  cmp $d012
    bne !-
    lda #$18
    sta $d011
    lda #249
!:  cmp $d012
    bne !-
    lda #$10
    sta $d011
!:  bit $d011
    bpl !-
    lda #<302
!:  cmp $d012
    bne !-
    sei
    lda #<tick
    sta $fffe
    lda #>tick
    sta $ffff
    lda #0
    sta $d012
    lda #2
    sta $dd00
    lda #3
    sta $dd02
    lda #$53
    sta $d011
    lda #1
    sta $d019
    sta $d01a
    cli
idle:
    jmp idle

tick:
    pha
    txa
    pha
    tya
    pha
    lda #(47-full)
    .for(var s=0;s<8;s++){ sta $d001+2*s }
    lda #38
    sta $d012
    lda #<first
    sta $fffe
    lda #>first
    sta $ffff
    lda #1
    sta $d019
    // PA1 selects the field. 2 selects A, 0 selects B.
    lda field
    eor #2
    sta field
    sta $dd00

    ldx #0
    cmp #2
    beq !+
    ldx #10
!:  .for(var i=0;i<10;i++){
        lda inks+i,x
        sta $d025+i
    }
    jmp return_irq
field: .byte 0
inks:
    .fill 20,0
// Discard the second interrupt's stack frame and resolve the remaining
// one-cycle phase difference with the raster comparison.
.align $100
first:
    pha
    txa
    pha
    tya
    pha
    lda #<stable
    sta $fffe
    inc $d012
    lda #1
    sta $d019
    tsx
    cli
    .fill 24,$ea
stable:
    bit $ea
    txs
    ldx #8
!:  dex
    bne !-
    lda $d012
    cmp $d012
    beq !+
!:

    lda #3
    sta $dd02
    // Blank pointers during the extra line of Loud sprite DMA.
    lda #(black ? $88 : $08+full*$60)
    sta $d018
    lda #$ff
    sta $d017
    sta $d015
    lda #$38
    sta $d011
    // Loud starts DMA one line earlier, stealing 18 more CPU cycles.
    .if (full==1) {nop}
    ldx #(89-4*full)
!:  dex
    bne !-
    lda field
    beq second
    bit $ea
    .if (black) {
        lda #($08+full*$60)
        sta $d018
    } else {
        lda #15
        sta $d020
    }
    jmp raster_a
second:
    nop
    .if (black) {
        lda #($08+full*$60)
        sta $d018
    } else {
        lda #15
        sta $d020
    }
    jmp raster_b
finish:
    lda #$70
    sta $d020
    sta $d011
    // Hide residual sprite DMA in a blank block of the upper bank.
    lda #$88
    sta $d018
    lda #3
    sta $dd02
    lda #0
    sta $d015
    sta $d017
    sta $d012
    lda #2
    sta $dd00
!:  bit $d011
    bpl !-
    lda #3
    sta $dd02
    lda #$53
    sta $d011
    lda #<tick
    sta $fffe
    lda #>tick
    sta $ffff
    lda #1
    sta $d019
    lda #<302
!:  cmp $d012
    bne !-
picture_complete:
return_irq:
    pla
    tay
    pla
    tax
    pla
    rti
