/*
 * uspios.c - environment glue expected by the USPi library (uspios.h)
 *
 * Provides: malloc/free (separate TU), memory barriers (in the USPi lib),
 * delays, kernel timers, interrupt wiring, power/MAC property tags, logging
 * and debug support.  All logging is routed to the PL011 UART.
 */
#include <uspios.h>
#include "bcm2835.h"
#include "uart.h"
#include "timer.h"
#include "interrupts.h"
#include "mailbox.h"
#include "libc.h"

/* ------------------------------------------------------------------ */
/* Timer                                                               */
/* ------------------------------------------------------------------ */

void MsDelay(unsigned nMilliSeconds)
{
    timer_wait_ms(nMilliSeconds);
}

void usDelay(unsigned nMicroSeconds)
{
    timer_wait_us(nMicroSeconds);
}

unsigned StartKernelTimer(unsigned nHzDelay, TKernelTimerHandler *pHandler,
                          void *pParam, void *pContext)
{
    return kernel_timer_start(nHzDelay, pHandler, pParam, pContext);
}

void CancelKernelTimer(unsigned hTimer)
{
    kernel_timer_cancel(hTimer);
}

/* ------------------------------------------------------------------ */
/* Interrupt handling                                                  */
/* ------------------------------------------------------------------ */

void ConnectInterrupt(unsigned nIRQ, TInterruptHandler *pHandler, void *pParam)
{
    irq_register(nIRQ, pHandler, pParam);
    irq_enable(nIRQ);
}

/* ------------------------------------------------------------------ */
/* Property tags                                                       */
/* ------------------------------------------------------------------ */

int SetPowerStateOn(unsigned nDeviceId)
{
    return mailbox_set_power_state(nDeviceId, 1);
}

int GetMACAddress(unsigned char Buffer[6])
{
    return mailbox_get_mac_address(Buffer);
}

/* ------------------------------------------------------------------ */
/* Logging                                                             */
/* ------------------------------------------------------------------ */

static const char *severity_name(unsigned severity)
{
    switch (severity) {
    case LOG_ERROR:   return "ERR";
    case LOG_WARNING: return "WARN";
    case LOG_NOTICE:  return "NOTICE";
    case LOG_DEBUG:   return "DEBUG";
    default:          return "?";
    }
}

void LogWrite(const char *pSource, unsigned Severity, const char *pMessage, ...)
{
    char msg[192];
    va_list var;

    va_start(var, pMessage);
    vsnprintf(msg, sizeof msg, pMessage, var);
    va_end(var);

    uart_puts("[");
    uart_puts(pSource ? pSource : "-");
    uart_puts("][");
    uart_puts(severity_name(Severity));
    uart_puts("] ");
    uart_puts(msg);
    uart_puts("\r\n");
}

/* ------------------------------------------------------------------ */
/* Debug support                                                       */
/* ------------------------------------------------------------------ */

void uspi_assertion_failed(const char *pExpr, const char *pFile, unsigned nLine)
{
    char line[16];
    snprintf(line, sizeof line, "%u", nLine);

    uart_puts("\r\n*** ASSERTION FAILED ***\r\n");
    uart_puts("-- expr: ");
    uart_puts(pExpr);
    uart_puts("\r\n-- file: ");
    uart_puts(pFile);
    uart_puts(":");
    uart_puts(line);
    uart_puts("\r\n");

    for (;;) {
        /* halt */
    }
}

void DebugHexdump(const void *pBuffer, unsigned nBufLen, const char *pSource)
{
    const unsigned char *p = (const unsigned char *)pBuffer;
    unsigned offset;

    if (pSource) {
        uart_puts(pSource);
        uart_puts(":\r\n");
    }

    for (offset = 0; offset < nBufLen; offset += 16) {
        char hx[16];
        unsigned i;

        snprintf(hx, sizeof hx, "%04x: ", offset);
        uart_puts(hx);

        for (i = 0; i < 16; i++) {
            if (offset + i < nBufLen) {
                snprintf(hx, sizeof hx, "%02x ", p[offset + i]);
            } else {
                snprintf(hx, sizeof hx, "   ");
            }
            uart_puts(hx);
        }

        uart_puts(" ");
        for (i = 0; i < 16 && offset + i < nBufLen; i++) {
            char c = (char)p[offset + i];
            uart_putc((c >= 0x20 && c < 0x7F) ? c : '.');
        }
        uart_puts("\r\n");
    }
}
