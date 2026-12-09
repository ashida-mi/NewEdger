#pragma once

#define SERIAL_DEFAULT_BUFSIZE   128
#define SERIAL_BLOCKING_READ_TIMEOUT    (4096)

typedef enum ser_port_e {
    SERIAL_COM1,
    SERIAL_COM2,
    SERIAL_COM3,
} ser_port_e;

typedef struct serial_port_t {
    uint32_t baud_rate;
    uint16_t parity;
    uint16_t stop_bits;

    uint32_t usart;
    volatile uint8_t *rx_buf;
    volatile uint32_t rx_head;
    volatile uint32_t rx_tail;
} serial_port_t;

serial_port_t *serial_open(ser_port_e port, uint32_t baud);
serial_port_t *serial_close(ser_port_e port); //Ashida
bool serial_write(serial_port_t *s, uint8_t ch);
bool serial_read(serial_port_t *s, uint8_t *ch);
//void serialPrint(serial_port_t *s, const char *str);
int serial_available(serial_port_t *s);
void serial_flash(serial_port_t *s); //Ashida Add
uint8_t serial_read_dly(serial_port_t *s, bool *flag, int delay); //Ashida Add