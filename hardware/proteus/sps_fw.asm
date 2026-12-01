.include "m328Pdef.inc"

; Pin mapping via S.MDF:
; PC4 (SDA) -> GPIO 21
; PC5 (SCL) -> GPIO 22
; PC0..PC2  -> GPIO 27, 26, 25 (HC-SR04 Slot 1, 2, 3)
; PB0       -> GPIO 32 (Entry Servo)
; PB1       -> GPIO 4  (Exit Servo)
; PB2       -> GPIO 12 (Entry Green LED)
; PB3       -> GPIO 13 (Entry Red LED)
; PB4       -> GPIO 14 (Entry Buzzer)
; PB5       -> GPIO 2  (Exit Green LED)
; PD2       -> GPIO 0  (Exit Red LED)
; PD3       -> GPIO 15 (Exit Buzzer)

.equ I2C_ADDR = 0x7C
.equ SDA_BIT  = 4
.equ SCL_BIT  = 5

.def r_tmp    = r16
.def r_arg    = r17
.def r_cnt    = r18
.def r_data   = r19
.def r_s1     = r20  ; Entry servo pulse units (10us): 150=0deg, 200=+90deg
.def r_s2     = r21  ; Exit servo pulse units (10us): 150=0deg, 200=+90deg
.def r_led_b  = r22  ; PORTB LED mask (PB2=Green1, PB3=Red1, PB5=Green2)
.def r_buz    = r23  ; Buzzer select: 0=none, 1=Entry(PB4), 2=Exit(PD3)

.cseg
.org 0x0000
    rjmp reset

reset:
    ; Stack init
    ldi r_tmp, high(RAMEND)
    out SPH, r_tmp
    ldi r_tmp, low(RAMEND)
    out SPL, r_tmp

    ; PORTB: PB0..PB5 outputs, all LOW
    ldi r_tmp, 0b00111111
    out DDRB, r_tmp
    clr r_tmp
    out PORTB, r_tmp

    ; PORTD: PD2(Red2), PD3(Buz2) outputs, all LOW
    ldi r_tmp, 0b00001100
    out DDRD, r_tmp
    clr r_tmp
    out PORTD, r_tmp

    ; PORTC: PC4/PC5 outputs HIGH (idle I2C), PC0..PC2 inputs
    ldi r_tmp, (1<<SDA_BIT)|(1<<SCL_BIT)
    out PORTC, r_tmp
    out DDRC, r_tmp

    ; Power-on wait 80ms for JHD-2X16-I2C controller ready
    ldi r24, 80
    rcall delay_ms

    ; Initialize I2C LCD
    rcall lcd_init

    ldi r_s1, 150
    ldi r_s2, 150
    clr r_led_b
    clr r_buz

    ; --- STAGE 1: Boot & WiFi/OTA (2.5s) ---
    ldi ZH, high(str_boot1*2)
    ldi ZL, low(str_boot1*2)
    ldi r_arg, 0x80
    rcall lcd_print_line
    ldi ZH, high(str_boot2*2)
    ldi ZL, low(str_boot2*2)
    ldi r_arg, 0xC0
    rcall lcd_print_line

    ldi r24, 40         ; ~0.8s
    rcall run_frames

main_loop:
    ; --- STAGE 2: Slot Monitoring (~1.0s) ---
    rcall trigger_sonars
    ldi ZH, high(str_hdr*2)
    ldi ZL, low(str_hdr*2)
    ldi r_arg, 0x80
    rcall lcd_print_line
    ldi ZH, high(str_free*2)
    ldi ZL, low(str_free*2)
    ldi r_arg, 0xC0
    rcall lcd_print_line
    ldi r24, 50
    rcall run_frames

    ; --- STAGE 3: Entry Gate Access Granted (Nowrin) ---
    ldi r_led_b, (1<<2) ; Entry Green LED ON (GPIO 12)
    out PORTB, r_led_b
    ldi ZH, high(str_grant1*2)
    ldi ZL, low(str_grant1*2)
    ldi r_arg, 0x80
    rcall lcd_print_line
    ldi ZH, high(str_grant2*2)
    ldi ZL, low(str_grant2*2)
    ldi r_arg, 0xC0
    rcall lcd_print_line

    ldi r_buz, 1
    ldi r24, 15
    rcall run_frames
    clr r_buz

    ; Sweep Entry Servo Open (150 -> 200 = +90.0 deg)
    ldi r_cnt, 10
open_s1:
    ldi r_tmp, 5
    add r_s1, r_tmp
    push r_cnt
    ldi r24, 2
    rcall run_frames
    pop r_cnt
    dec r_cnt
    brne open_s1

    ; Hold gate open ~1.4s
    ldi r24, 70
    rcall run_frames

    ; Sweep Entry Servo Close (200 -> 150 = 00.0 deg)
    ldi r_cnt, 10
close_s1:
    ldi r_tmp, 5
    sub r_s1, r_tmp
    push r_cnt
    ldi r24, 2
    rcall run_frames
    pop r_cnt
    dec r_cnt
    brne close_s1

    clr r_led_b
    out PORTB, r_led_b

    ; --- STAGE 4: Slot 1 Used Update (~1.0s) ---
    rcall trigger_sonars
    ldi ZH, high(str_hdr*2)
    ldi ZL, low(str_hdr*2)
    ldi r_arg, 0x80
    rcall lcd_print_line
    ldi ZH, high(str_used1*2)
    ldi ZL, low(str_used1*2)
    ldi r_arg, 0xC0
    rcall lcd_print_line
    ldi r24, 50
    rcall run_frames

    ; --- STAGE 5: Entry Gate Access Denied (~1.4s) ---
    ldi r_led_b, (1<<3) ; Entry Red LED ON (GPIO 13)
    out PORTB, r_led_b
    ldi ZH, high(str_deny1*2)
    ldi ZL, low(str_deny1*2)
    ldi r_arg, 0x80
    rcall lcd_print_line
    ldi ZH, high(str_deny2*2)
    ldi ZL, low(str_deny2*2)
    ldi r_arg, 0xC0
    rcall lcd_print_line

    ldi r_buz, 1
    ldi r24, 15
    rcall run_frames
    clr r_buz
    ldi r24, 55
    rcall run_frames

    clr r_led_b
    out PORTB, r_led_b

    ; --- STAGE 6: Exit Gate Open (~2.0s) ---
    ldi r_led_b, (1<<5) ; Exit Green LED ON (GPIO 2)
    out PORTB, r_led_b
    ldi ZH, high(str_exit1*2)
    ldi ZL, low(str_exit1*2)
    ldi r_arg, 0x80
    rcall lcd_print_line
    ldi ZH, high(str_exit2*2)
    ldi ZL, low(str_exit2*2)
    ldi r_arg, 0xC0
    rcall lcd_print_line

    ldi r_buz, 2
    ldi r24, 15
    rcall run_frames
    clr r_buz

    ; Sweep Exit Servo Open (150 -> 200 = +90.0 deg)
    ldi r_cnt, 10
open_s2:
    ldi r_tmp, 5
    add r_s2, r_tmp
    push r_cnt
    ldi r24, 2
    rcall run_frames
    pop r_cnt
    dec r_cnt
    brne open_s2

    ldi r24, 70
    rcall run_frames

    ; Sweep Exit Servo Close (200 -> 150 = 00.0 deg)
    ldi r_cnt, 10
close_s2:
    ldi r_tmp, 5
    sub r_s2, r_tmp
    push r_cnt
    ldi r24, 2
    rcall run_frames
    pop r_cnt
    dec r_cnt
    brne close_s2

    clr r_led_b
    out PORTB, r_led_b

    ; --- STAGE 7: OTA Status & 3/3 Free (~1.2s) ---
    ldi ZH, high(str_ota1*2)
    ldi ZL, low(str_ota1*2)
    ldi r_arg, 0x80
    rcall lcd_print_line
    ldi ZH, high(str_ota2*2)
    ldi ZL, low(str_ota2*2)
    ldi r_arg, 0xC0
    rcall lcd_print_line
    ldi r24, 60
    rcall run_frames

    rjmp main_loop

; ==========================================
; Run r24 x 20ms servo + buzzer PWM frames
; ==========================================
run_frames:
    push r24
rf_loop:
    sbi PORTB, 0
    mov r25, r_s1
    rcall delay_10us_n
    cbi PORTB, 0

    sbi PORTB, 1
    mov r25, r_s2
    rcall delay_10us_n
    cbi PORTB, 1

    cpi r_buz, 0
    brne rf_buz
    ldi r25, 165
rf_wait_no_buz:
    push r25
    ldi r25, 10
    rcall delay_10us_n
    pop r25
    dec r25
    brne rf_wait_no_buz
    rjmp rf_next

rf_buz:
    ldi r25, 32
rf_buz_loop:
    cpi r_buz, 1
    brne rf_buz2
    sbi PORTB, 4
    rjmp rf_b_w1
rf_buz2:
    sbi PORTD, 3
rf_b_w1:
    push r25
    ldi r25, 25
    rcall delay_10us_n
    pop r25
    cbi PORTB, 4
    cbi PORTD, 3
    push r25
    ldi r25, 25
    rcall delay_10us_n
    pop r25
    dec r25
    brne rf_buz_loop

rf_next:
    dec r24
    brne rf_loop
    pop r24
    ret

; ==========================================
; Pulse HC-SR04 triggers on PC0, PC1, PC2
; ==========================================
trigger_sonars:
    ldi r_tmp, 0b00110111
    out DDRC, r_tmp
    out PORTC, r_tmp
    ldi r25, 2
    rcall delay_10us_n
    ldi r_tmp, (1<<SDA_BIT)|(1<<SCL_BIT)
    out PORTC, r_tmp
    out DDRC, r_tmp
    ret

; ==========================================
; Bit-bang I2C (PC4=SDA, PC5=SCL)
; ==========================================
sda_hi:
    sbi PORTC, SDA_BIT
    sbi DDRC, SDA_BIT
    ret
sda_lo:
    cbi PORTC, SDA_BIT
    sbi DDRC, SDA_BIT
    ret
scl_hi:
    sbi PORTC, SCL_BIT
    sbi DDRC, SCL_BIT
    ret
scl_lo:
    cbi PORTC, SCL_BIT
    sbi DDRC, SCL_BIT
    ret

i2c_delay:
    ldi r25, 1
    rjmp delay_10us_n

i2c_start:
    rcall sda_hi
    rcall scl_hi
    rcall i2c_delay
    rcall sda_lo
    rcall i2c_delay
    rcall scl_lo
    rcall i2c_delay
    ret

i2c_stop:
    rcall sda_lo
    rcall i2c_delay
    rcall scl_hi
    rcall i2c_delay
    rcall sda_hi
    rcall i2c_delay
    ret

i2c_write:
    ldi r_cnt, 8
i2c_bit:
    sbrc r_data, 7
    rcall sda_hi
    sbrs r_data, 7
    rcall sda_lo
    lsl r_data
    rcall i2c_delay
    rcall scl_hi
    rcall i2c_delay
    rcall scl_lo
    rcall i2c_delay
    dec r_cnt
    brne i2c_bit
    ; 9th clock (ACK)
    cbi DDRC, SDA_BIT
    sbi PORTC, SDA_BIT
    rcall i2c_delay
    rcall scl_hi
    rcall i2c_delay
    rcall scl_lo
    rcall i2c_delay
    sbi DDRC, SDA_BIT
    ret

; ==========================================
; JHD-2X16-I2C (HD44780_I2C) Driver
; ==========================================
lcd_cmd:
    push r_arg
    rcall i2c_start
    ldi r_data, I2C_ADDR
    rcall i2c_write
    ldi r_data, 0x80
    rcall i2c_write
    pop r_data
    push r_data
    rcall i2c_write
    rcall i2c_stop
    pop r_tmp
    cpi r_tmp, 0x03
    brsh lcd_cmd_fast
    ldi r24, 5
    rcall delay_ms
    ret
lcd_cmd_fast:
    ldi r25, 10
    rcall delay_10us_n
    ret

lcd_init:
    ldi r_arg, 0x28
    rcall lcd_cmd
    ldi r24, 5
    rcall delay_ms
    ldi r_arg, 0x28
    rcall lcd_cmd
    ldi r24, 2
    rcall delay_ms
    ldi r_arg, 0x28
    rcall lcd_cmd
    ldi r_arg, 0x28
    rcall lcd_cmd
    ldi r_arg, 0x0C
    rcall lcd_cmd
    ldi r_arg, 0x01
    rcall lcd_cmd
    ldi r_arg, 0x06
    rcall lcd_cmd
    ret

lcd_print_line:
    rcall lcd_cmd
    rcall i2c_start
    ldi r_data, I2C_ADDR
    rcall i2c_write
    ldi r_data, 0x40
    rcall i2c_write
lp_char:
    lpm r_data, Z+
    tst r_data
    breq lp_done
    rcall i2c_write
    rjmp lp_char
lp_done:
    rcall i2c_stop
    ldi r25, 10
    rcall delay_10us_n
    ret

; ==========================================
; Timing helpers @ 16 MHz
; ==========================================
delay_10us_n:
    tst r25
    breq d10_ret
d10_outer:
    ldi r_tmp, 52
d10_inner:
    dec r_tmp
    brne d10_inner
    dec r25
    brne d10_outer
d10_ret:
    ret

delay_ms:
    tst r24
    breq dm_ret
dm_outer:
    push r25
    ldi r25, 100
    rcall delay_10us_n
    pop r25
    dec r24
    brne dm_outer
dm_ret:
    ret

; ==========================================
; LCD Strings (16 chars each)
; ==========================================
str_boot1:  .db " Smart  Parking ", 0, 0
str_boot2:  .db "IP:192.168.1.50 ", 0, 0
str_hdr:    .db "  S1   S2   S3  ", 0, 0
str_free:   .db " free free free ", 0, 0
str_grant1: .db "Access Granted! ", 0, 0
str_grant2: .db "Welcome, Nowrin.", 0, 0
str_used1:  .db " used free free ", 0, 0
str_deny1:  .db "Access Denied!  ", 0, 0
str_deny2:  .db "Invalid Card UID", 0, 0
str_exit1:  .db "Exit Gate Open  ", 0, 0
str_exit2:  .db "Thank You!      ", 0, 0
str_ota1:   .db "FW:v2.0 [OTA OK]", 0, 0
str_ota2:   .db "Free Slot: 3/3  ", 0, 0
