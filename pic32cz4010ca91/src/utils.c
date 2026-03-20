/*
 * © 2026 Microchip Technology Inc. and its subsidiaries.
 * All rights reserved.  Subject to your compliance with these terms, you may use
 * this Microchip software and any derivatives exclusively with Microchip
 * products.  You are responsible for complying with third party license terms
 * applicable to your use of third party software (including open source software)
 * that may accompany this Microchip software. SOFTWARE IS “AS IS.” NO WARRANTIES,
 * WHETHER EXPRESS, IMPLIED OR STATUTORY, APPLY TO THIS SOFTWARE, INCLUDING ANY
 * IMPLIED WARRANTIES OF NON-INFRINGEMENT, MERCHANTABILITY, OR FITNESS FOR A
 * PARTICULAR PURPOSE. IN NO EVENT WILL MICROCHIP BE LIABLE FOR ANY INDIRECT,
 * SPECIAL, PUNITIVE, INCIDENTAL OR CONSEQUENTIAL LOSS, DAMAGE, COST OR EXPENSE OF
 * ANY KIND WHATSOEVER RELATED TO THE SOFTWARE, HOWEVER CAUSED, EVEN IF MICROCHIP
 * HAS BEEN ADVISED OF THE POSSIBILITY OR THE DAMAGES ARE FORESEEABLE. TO THE
 * FULLEST EXTENT ALLOWED BY LAW, MICROCHIP’S TOTAL LIABILITY ON ALL CLAIMS
 * RELATED TO THE SOFTWARE WILL NOT EXCEED AMOUNT OF FEES, IF ANY, YOU PAID
 * DIRECTLY TO MICROCHIP FOR THIS SOFTWARE.
 */

#include "definitions.h"
#include "bootloader.h"
#include "utils.h"

int32_t get_ms(void)
{
    return ms_ticks;
}

static void uartWriteByte(char c)
{
    SERCOM1_USART_Write(&c, 1);
}

void uartFlush(void)
{
    while (SERCOM1_USART_TransmitterIsReady() == false);
}

static void printHex(uint32_t n, int width)
{
    char *digits = "0123456789ABCDEF";

    if (width > 8) width = 8;

    for (int i = (width - 1); i >= 0; i--) {
        uint8_t nibble = (n >> (i * 4)) & 0xF;
        uartWriteByte(digits[nibble]);
    }
}

static void printNum(unsigned int n, int base)
{
    char *digits = "0123456789ABCDEF";
    if (n >= base) {
        printNum(n / base, base);
    }
    uartWriteByte(digits[n % base]);
}

void uart_printf(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    uart_vfprint(format, args);
    va_end(args);
    uartFlush();
}

void uart_vfprint(const char *format, va_list args)
{
    for (const char *p = format; *p != '\0'; p++) {
        if (*p != '%') {
            uartWriteByte(*p);
            continue;
        }

        p++;
        int width = 0;
        bool zero_pad = false;

        switch (*p) {
            case 'd': {
                int i = va_arg(args, int);
                unsigned int u = (unsigned int)i;
                if (i < 0) {
                    uartWriteByte('-');
                    u = (unsigned int)-i;
                }
                printNum(u, 10);
                break;
            }
            case 'x': {
                uint32_t x = va_arg(args, uint32_t);
                if (width == 0) width = 8;
                printHex(x, width);
                break;
            }
            case 's': {
                char *s = va_arg(args, char *);
                if (s == NULL) s = "(null)";
                while (*s) uartWriteByte(*s++);
                break;
            }
            case 'c':
                uartWriteByte((char)va_arg(args, int));
                break;
            default:
                uartWriteByte(*p);
        }
    }
}

void dump_memory(const void *addr, size_t length, size_t columns)
{
    if (columns == 0) columns = 4;
    const uint32_t *ptr = (const uint32_t *)addr;
    size_t num_words = length / sizeof(uint32_t);
    size_t lines = (num_words + columns - 1) / columns;

    for (size_t i = 0; i < lines; ++i) {
        uintptr_t line_addr = (uintptr_t)(ptr + (i * columns));
        uart_printf("%x: ", (uint32_t)line_addr);

        for (size_t j = 0; j < columns; ++j) {
            size_t idx = i * columns + j;

            if (idx < num_words) {
                uart_printf("%x ", ptr[idx]);
            } else {
                uart_printf("         ");
            }
        }

        uart_printf("\r\n");
    }
}
