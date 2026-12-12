/*
 * uart.c - PL011 UART0 (GPIO14 = TXD, GPIO15 = RXD) at 115200 8N1
 */
#include "bcm2835.h"
#include "mailbox.h"
#include "uart.h"

static void gpio_set_function(unsigned int pin, unsigned int function)
{
    unsigned int reg = pin / 10;
    unsigned int shift = (pin % 10) * 3;
    uint32_t addr = GPFSEL0 + reg * 4;
    uint32_t value = mmio_read(addr);
    value &= ~(7u << shift);
    value |= (function & 7u) << shift;
    mmio_write(addr, value);
}

static void gpio_set_pull(unsigned int pin, unsigned int pud)
{
    int i;

    /* 150 wait cycles for the pull-down state machine (datasheet). */
    mmio_write(GPPUD, pud);
    for (i = 0; i < 150; i++) {
        asm volatile ("nop");
    }
    mmio_write(GPPUDCLK0, 1u << pin);
    for (i = 0; i < 150; i++) {
        asm volatile ("nop");
    }
    mmio_write(GPPUD, 0);
    mmio_write(GPPUDCLK0, 0);
}

void uart_init(void)
{
    /* Disable UART while configuring. */
    mmio_write(UART0_CR, 0);

    /* Pull up TX/RX to a defined idle level. */
    gpio_set_pull(14, 2);   /* PUD_UP */
    gpio_set_pull(15, 2);

    /* GPIO14/15 -> ALT0 (UART0). */
    gpio_set_function(14, GPIO_FUNCTION_ALT0);
    gpio_set_function(15, GPIO_FUNCTION_ALT0);

    /* Clear any pending interrupts. */
    mmio_write(UART0_ICR, 0x7FF);

    /* Baud rate = UART clock / (16 * 115200). Query the real UART clock
     * from the firmware instead of hard-coding it (it may be 3 MHz or
     * 48 MHz depending on the firmware configuration). */
    {
        uint32_t clock = mailbox_get_clock_rate(2);   /* clock id 2 = UART */
        uint32_t divider;
        if (clock == 0) {
            clock = UART0_CLOCK_HZ;   /* fall back to 3 MHz */
        }
        /* divider in fixed point: upper 6 bits -> IBRD, lower 6 -> FBRD. */
        divider = (uint32_t)(((uint64_t)clock << 6) / (16u * 115200u));
        mmio_write(UART0_IBRD, divider >> 6);
        mmio_write(UART0_FBRD, divider & 0x3Fu);
    }

    /* 8 data bits, no parity, FIFO enabled. */
    mmio_write(UART0_LCRH, (1u << 4) | (1u << 5) | (1u << 6));

    /* Enable FIFOs. */
    mmio_write(UART0_IFLS, 0);

    /* Enable UART, transmit and receive. */
    mmio_write(UART0_CR, (1u << 0) | (1u << 8) | (1u << 9));
}

void uart_putc(char c)
{
    if (c == '\n') {
        uart_putc('\r');
    }
    while (mmio_read(UART0_FR) & UART0_FR_TXFF) {
        /* wait for space in the TX FIFO */
    }
    mmio_write(UART0_DR, (unsigned int)(unsigned char)c);
}

void uart_write(const char *data, unsigned int len)
{
    unsigned int i;
    for (i = 0; i < len; i++) {
        uart_putc(data[i]);
    }
}

void uart_puts(const char *s)
{
    while (*s) {
        uart_putc(*s++);
    }
}

void uart_puthex32(uint32_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    int shift;
    for (shift = 28; shift >= 0; shift -= 4) {
        uart_putc(digits[(value >> shift) & 0xF]);
    }
}

int uart_getc(void)
{
    if (mmio_read(UART0_FR) & UART0_FR_RXFE) {
        return -1;
    }
    return (int)(mmio_read(UART0_DR) & 0xFF);
}
