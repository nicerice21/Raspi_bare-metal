/*
 * uart.h - PL011 UART0 console output
 */
#ifndef UART_H
#define UART_H

void uart_init(void);
void uart_putc(char c);
void uart_write(const char *data, unsigned int len);
void uart_puts(const char *s);
void uart_puthex32(uint32_t value);
int  uart_getc(void);            /* -1 if no data available */

#endif /* UART_H */
