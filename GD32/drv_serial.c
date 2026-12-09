#include "board.h"

/* Serial port driver

    USART1_TX   PB6     AF7
    USART1_RX   PB7     AF7

    USART2_TX   PA2     AF7
    USART2_RX   PA3     AF7

    USART3_TX   PB10    AF7
    USART3_RX   PB11    AF7
*/

static serial_port_t serialPort1;
static serial_port_t serialPort2;
static serial_port_t serialPort3;

volatile uint8_t serial1RxBuffer[SERIAL_DEFAULT_BUFSIZE];
volatile uint8_t serial2RxBuffer[SERIAL_DEFAULT_BUFSIZE];
volatile uint8_t serial3RxBuffer[SERIAL_DEFAULT_BUFSIZE];

static void serial_configure(serial_port_t *s)
{
    usart_deinit(s->usart);
    usart_baudrate_set(s->usart, s->baud_rate);
    usart_parity_config(s->usart, USART_PM_NONE);
    usart_word_length_set(s->usart, USART_WL_8BIT);
    usart_stop_bit_set(s->usart, USART_STB_1BIT);
    usart_receive_config(s->usart, USART_RECEIVE_ENABLE);
    usart_transmit_config(s->usart, USART_TRANSMIT_ENABLE);
    usart_enable(s->usart);
}

static serial_port_t *serial_usart1(void)
{
    serial_port_t *s;

    s = &serialPort1;
    s->usart = USART0;
    s->rx_buf = serial1RxBuffer;

    /* Enable USART0 clock */
    rcu_periph_clock_enable(RCU_GPIOB);
    rcu_periph_clock_enable(RCU_USART0);

    /* PB6, TX */
    gpio_af_set(GPIOB, GPIO_AF_7, GPIO_PIN_6);
    gpio_mode_set(GPIOB, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_6);

    /* PB7, RX */
    gpio_af_set(GPIOB, GPIO_AF_7, GPIO_PIN_7);
    gpio_mode_set(GPIOB, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_7);

    nvic_irq_enable(USART0_IRQn, 1U, 0U);

    return s;
}

static serial_port_t *serial_usart2(void)
{
    serial_port_t *s;

    s = &serialPort2;
    s->usart = USART1;
    s->rx_buf = serial2RxBuffer;

    /* Enable USART1 clock */
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART1);

    /* PA2, TX */
    gpio_af_set(GPIOA, GPIO_AF_7, GPIO_PIN_2);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_2);

    /* PA3, RX */
    gpio_af_set(GPIOA, GPIO_AF_7, GPIO_PIN_3);
    gpio_mode_set(GPIOA, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_3);

    nvic_irq_enable(USART1_IRQn, 1U, 0U);

    return s;
}

static serial_port_t *serial_usart3(void)
{
    serial_port_t *s;

    s = &serialPort3;
    s->usart = USART2;
    s->rx_buf = serial3RxBuffer;

    /* Enable USART2 clock */
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART2);

    /* PB10, TX */
    gpio_af_set(GPIOB, GPIO_AF_7, GPIO_PIN_10);
    gpio_mode_set(GPIOB, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_10);

    /* PB11, RX */
    gpio_af_set(GPIOB, GPIO_AF_7, GPIO_PIN_11);
    gpio_mode_set(GPIOB, GPIO_MODE_AF, GPIO_PUPD_PULLUP, GPIO_PIN_11);

    nvic_irq_enable(USART2_IRQn, 1U, 0U);

    return s;
}

serial_port_t *serial_open(ser_port_e port, uint32_t baud)
{
    serial_port_t *s = NULL;

    /* Enable USART clocks/ports */

    if (port == SERIAL_COM1)
        s = serial_usart1();
    if (port == SERIAL_COM2)
        s = serial_usart2();
    if (port == SERIAL_COM3)
        s = serial_usart3();

    s->rx_head = s->rx_tail = 0;
    s->baud_rate = baud;

    serial_configure(s);
    /* Enable RX IRQ */
    usart_interrupt_enable(s->usart, USART_INT_RBNE);
    /* Don't enable TX IRQ */
    /* usart_interrupt_enable(s->usart, USART_INT_TBE); */

    return s;
}

/// <summary>
/// Ashida 20221019
/// </summary>
serial_port_t *serial_close(ser_port_e port)
{
	serial_port_t *s = NULL;

	/* Enable USART clocks/ports */

	if (port == SERIAL_COM1)
		s = serial_usart1();
	if (port == SERIAL_COM2)
		s = serial_usart2();
	if (port == SERIAL_COM3)
		s = serial_usart3();
	/* Disable RX IRQ */
	usart_interrupt_disable(s->usart, USART_INT_RBNE);
	return s;
}


bool serial_write(serial_port_t *s, uint8_t ch)
{
    int timer;

#if	true
    while (usart_flag_get(s->usart, USART_FLAG_TBE) == RESET);
    usart_data_transmit(s->usart, ch);
    while (usart_flag_get(s->usart, USART_FLAG_TC) == RESET);
#else
    timer = 0;
    while(1) {
        delay_ms(1);
        if (usart_flag_get(s->usart, USART_FLAG_TBE) != RESET) 
            break;
        if (++timer > 10) 
            return false;
    }
    usart_data_transmit(s->usart, ch);
    timer = 0;
    while (1) {
        delay_ms(1);
        if (usart_flag_get(s->usart, USART_FLAG_TC) != RESET)
            break;
        if (++timer > 10)
            return false;
    }
#endif
    return true;
}

int serial_available(serial_port_t *s)
{
    return (s->rx_tail != s->rx_head);
}

bool serial_read(serial_port_t *s, uint8_t *ch)
{
    int timeout = SERIAL_BLOCKING_READ_TIMEOUT;

    // Wait for receive of something, or else bail out after TIMEOUT cycles
    while (s->rx_tail == s->rx_head) {
        if (timeout-- == 0)
            return false;
    }

    *ch = s->rx_buf[s->rx_tail];
    __disable_irq();
    s->rx_tail = (s->rx_tail + 1) % SERIAL_DEFAULT_BUFSIZE;
    __enable_irq();

    return true;
}


uint8_t serial_read_dly(serial_port_t *s, bool *flag, int delay)
{
	uint8_t ch;

	while (s->rx_tail == s->rx_head) {
		delay_ms(1);
		if (delay-- == 0) {
			*flag = false;
			return 0;
		}
	}
	ch = s->rx_buf[s->rx_tail];
	__disable_irq();
	s->rx_tail = (s->rx_tail + 1) % SERIAL_DEFAULT_BUFSIZE;
	__enable_irq();
	*flag = true;
	return ch;
}


void serial_flash(serial_port_t *s)
{
	uint8_t c;
	//データがなくなるまでループする
	while (serial_read(s, &c) == true);
}


static void usart_irq_handler(serial_port_t *s)
{
    /* TODO check overrun needed? */
    if (usart_interrupt_flag_get(s->usart, USART_INT_FLAG_RBNE) == SET) {
        s->rx_buf[s->rx_head++] = usart_data_receive(s->usart);
        if (s->rx_head >= SERIAL_DEFAULT_BUFSIZE)
            s->rx_head = 0;
    }
}

// USART1 global IRQ handler (might not be used)
void USART0_IRQHandler(void)
{
    usart_irq_handler(&serialPort1);
}

// USART2 global IRQ handler (might not be used)
void USART1_IRQHandler(void)
{
    usart_irq_handler(&serialPort2);
}

// USART3 global IRQ handler (might not be used)
void USART2_IRQHandler(void)
{
    usart_irq_handler(&serialPort3);
}
