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

#ifndef __UTILS_H__
#define __UTILS_H__

#include <stdarg.h>
#include <stddef.h>

void uart_printf(const char *format, ...);
void uart_vfprint(const char *format, va_list args);
void uartFlush(void);
void dump_memory(const void *addr, size_t len, size_t columns);
int32_t get_ms(void);

#define __FILENAME__ (__builtin_strrchr(__FILE__, '/') ? __builtin_strrchr(__FILE__, '/') + 1 : __FILE__)

static inline void debug_printf(const char *level, const char *file, int line, const char *func, const char *format, ...)
{
    va_list args;

    uart_printf("[%s] [%s:%d] %s(): ", level, file, line, func);

    va_start(args, format);
    uart_vfprint(format, args);
    va_end(args);
}

#ifdef DEBUG
    #define hexdump(addr, len, columns) dump_memory(addr, len, columns)
    #define pr_debug(fmt, ...) debug_printf("DEBUG", __FILENAME__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#else
    #define hexdump(addr, len, columns) do {} while (0)
    #define pr_debug(fmt, ...) do {} while (0)
#endif

#define pr_error(fmt, ...) debug_printf("ERROR", __FILENAME__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#define pr_warn(fmt, ...)  uart_printf("[WARN] " fmt , ##__VA_ARGS__)
#define pr_info(fmt, ...)  uart_printf("[INFO] " fmt , ##__VA_ARGS__)

#endif
