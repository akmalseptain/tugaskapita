.include "m328Pdef.inc"

.def r_tmp   = r16
.def r_s1    = r20
.def r_s2    = r21

.cseg
.org 0x0000
    rjmp reset

reset:
    ldi r_tmp, high(RAMEND)
    out SPH, r_tmp
    ldi r_tmp, low(RAMEND)
    out SPL, r_tmp

    ldi r_tmp, 0b00111111
    out DDRB, r_tmp
    clr r_tmp
    out PORTB, r_tmp

    ldi r_tmp, 0b00001100
    out DDRD, r_tmp
    clr r_tmp
    out PORTD, r_tmp

loop:
    ; Phase 1: Entry Green LED ON, Entry Servo +90 deg (2.0ms), Exit Servo 0 deg (1.5ms)
    ldi r_tmp, (1<<2)
    out PORTB, r_tmp
    ldi r_s1, 200
    ldi r_s2, 150
    ldi r24, 25
    rcall run_pwm

    ; Phase 2: Entry Red LED ON, Entry Servo 0 deg (1.5ms), Exit Servo +90 deg (2.0ms)
    ldi r_tmp, (1<<3)
    out PORTB, r_tmp
    ldi r_s1, 150
    ldi r_s2, 200
    ldi r24, 25
    rcall run_pwm

    ; Phase 3: Exit Green LED ON, both Servos 0 deg
    ldi r_tmp, (1<<5)
    out PORTB, r_tmp
    ldi r_s1, 150
    ldi r_s2, 150
    ldi r24, 25
    rcall run_pwm

    rjmp loop

run_pwm:
    push r24
rp_l:
    sbi PORTB, 0
    mov r25, r_s1
    rcall d10us
    cbi PORTB, 0

    sbi PORTB, 1
    mov r25, r_s2
    rcall d10us
    cbi PORTB, 1

    ldi r25, 165
rp_w:
    push r25
    ldi r25, 10
    rcall d10us
    pop r25
    dec r25
    brne rp_w

    dec r24
    brne rp_l
    pop r24
    ret

d10us:
    tst r25
    breq d_ret
d_o:
    ldi r_tmp, 52
d_i:
    dec r_tmp
    brne d_i
    dec r25
    brne d_o
d_ret:
    ret
