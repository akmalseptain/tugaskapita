#include <avr/io.h>
#include <util/delay.h>

static void twi_init(void) {
    TWSR = 0;
    TWBR = 72; // 100 kHz I2C @ 16 MHz F_CPU
    TWCR = (1 << TWEN);
}

static void twi_start(uint8_t addr) {
    TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
    while (!(TWCR & (1 << TWINT)));
    TWDR = addr;
    TWCR = (1 << TWINT) | (1 << TWEN);
    while (!(TWCR & (1 << TWINT)));
}

static void twi_write(uint8_t data) {
    TWDR = data;
    TWCR = (1 << TWINT) | (1 << TWEN);
    while (!(TWCR & (1 << TWINT)));
}

static void twi_stop(void) {
    TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
    _delay_us(150);
}

static void lcd_send2(uint8_t ctrl, uint8_t val) {
    twi_start(0x7C); // JHD-2X16-I2C 7-bit addr 0x3E << 1
    twi_write(ctrl);
    twi_write(val);
    twi_stop();
    _delay_us(120);
}

static void lcd_cmd(uint8_t c) { lcd_send2(0x80, c); }
static void lcd_data(uint8_t d) { lcd_send2(0x40, d); }

static void lcd_init(void) {
    _delay_ms(60);
    lcd_cmd(0x28); _delay_ms(5);
    lcd_cmd(0x28); _delay_us(200);
    lcd_cmd(0x28);
    lcd_cmd(0x28);
    lcd_cmd(0x0C); // Display ON, Cursor OFF
    lcd_cmd(0x01); _delay_ms(4); // Clear Display
    lcd_cmd(0x06); // Entry Mode Set
}

static void lcd_print_line(uint8_t row, const char *s) {
    lcd_cmd(row ? 0xC0 : 0x80);
    for (uint8_t i = 0; i < 16; i++) {
        char ch = *s ? *s++ : ' ';
        lcd_data((uint8_t)ch);
    }
}

int main(void) {
    // PB1 (D9/OC1A) = PWM Servo Gerbang, PB5 (D13) = LED Indikator
    DDRB |= (1 << PB1) | (1 << PB5);

    // Timer1 Fast PWM mode 14 (TOP = ICR1), prescaler 8 -> 2 MHz (0.5 us/tick)
    TCCR1A = (1 << COM1A1) | (1 << WGM11);
    TCCR1B = (1 << WGM13) | (1 << WGM12) | (1 << CS11);
    ICR1 = 39999; // 20 ms (50 Hz)

    twi_init();
    lcd_init();

    while (1) {
        // Tahap 1: Standby & Kapasitas Awal (3/3 Free), Gerbang Tertutup (-90 deg)
        PORTB &= ~(1 << PB5);
        OCR1A = 2000; // 1.0 ms
        lcd_print_line(0, "Smart Parking");
        lcd_print_line(1, "Slots Free: 3/3");
        _delay_ms(750);

        // Tahap 2: Sensor IR Entry mendeteksi kendaraan
        PORTB &= ~(1 << PB5);
        OCR1A = 2000;
        lcd_print_line(0, "IR Entry: Car In");
        lcd_print_line(1, "Scan RFID Card");
        _delay_ms(750);

        // Tahap 3: RFID Valid (Nowrin) -> LED ON, Servo Buka (+90 deg)
        PORTB |= (1 << PB5);
        OCR1A = 4000; // 2.0 ms
        lcd_print_line(0, "Welcome Nowrin!");
        lcd_print_line(1, "Access Granted!");
        _delay_ms(900);

        // Tahap 4: Palang terbuka (+90 deg), slot tersedia berkurang ke 2/3
        PORTB |= (1 << PB5);
        OCR1A = 4000;
        lcd_print_line(0, "Gate Open: +90");
        lcd_print_line(1, "Slots Free: 2/3");
        _delay_ms(800);

        // Tahap 5: RFID Unknown -> Access Denied, Servo Tutup (-90 deg), LED OFF
        PORTB &= ~(1 << PB5);
        OCR1A = 2000;
        lcd_print_line(0, "RFID: Unknown");
        lcd_print_line(1, "Access Denied!");
        _delay_ms(850);

        // Tahap 6: Gerbang Keluar (Exit: Nowrin) -> Servo Buka (+90 deg), 3/3 Free
        PORTB |= (1 << PB5);
        OCR1A = 4000;
        lcd_print_line(0, "Exit: Nowrin");
        lcd_print_line(1, "Gate Open->3/3");
        _delay_ms(900);
    }
}
