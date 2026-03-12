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

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "definitions.h"
#include "utils.h"
#include "bootloader.h"
#include "xmodem.h"

#define SOH  0x01
#define EOT  0x04
#define ACK  0x06
#define NAK  0x15
#define CAN  0x18

typedef enum {
    IDLE,
    START,
    READ,
    PROCESS,
    WAIT,
} xmodemState_t;

typedef struct {
    xmodemState_t state;
    uint8_t packetBuf[133];
    uint32_t fcwRowBuf[ROW_SIZE];
    uint32_t packetByteCnt;
    uint32_t payloadByteCnt;
    uint32_t time;
    uint8_t  packetNum;
    uint8_t  *pDst;
    uint32_t flashAddr;
    int retries;
    bool useCrc;
    bool transferComplete;
} xmodemCtx_t;

static xmodemCtx_t ctx;

static int uartReadByte(void)
{
    uint8_t data;
    if (SERCOM4_USART_ReceiverIsReady()) {
        data = SERCOM4_USART_ReadByte();
        return (int)data;
    }
    return -1;
}

static void uartWriteByte(char c)
{
    while (!SERCOM4_USART_TransmitterIsReady());
    SERCOM4_USART_WriteByte(c);
}

static uint16_t calcCrc(const uint8_t *ptr, int count)
{
    uint16_t crc = 0;
    while (--count >= 0) {
        crc = crc ^ (uint16_t) *ptr++ << 8;
        for (int i = 0; i < 8; ++i) {
            if (crc & 0x8000) crc = (crc << 1) ^ 0x1021;
            else crc = crc << 1;
        }
    }
    return crc;
}

void xmodemInit(uint32_t flashAddr)
{
    memset(&ctx, 0, sizeof(ctx));
    memset(&ctx.fcwRowBuf, 0xff, ROW_SIZE);
    ctx.transferComplete = false;
    ctx.state = START;
    ctx.flashAddr = flashAddr;
    ctx.pDst = (uint8_t*)ctx.fcwRowBuf;
    ctx.retries = 0;
    ctx.packetNum = 1;
    ctx.packetByteCnt = 0;
    ctx.useCrc = true;
    ctx.time = get_ms();
    pr_info("Bootloader Ready for XMODEM Transfer...\r\n");
}

bool xmodemTask(void)
{
    uint32_t now = get_ms();
    int rx = uartReadByte();

    switch (ctx.state) {
        case START:
            if (now - ctx.time > 2000) {
                if (ctx.retries++ < 10) {
                    uartWriteByte('C');
                } else {
                    uartWriteByte(NAK);
                    ctx.useCrc = false;
                }

                ctx.time = now;
            }

            if (rx == SOH) {
                ctx.state = READ;
                ctx.packetBuf[0] = SOH;
                ctx.packetByteCnt = 1;
            }
            break;

        case READ:
            if (rx != -1) {
                ctx.packetBuf[ctx.packetByteCnt++] = (uint8_t)rx;
                ctx.time = now;
                uint32_t limit;
                if (ctx.useCrc) {
                    limit = 133;
                 } else{
                    limit = 132;
                 }
                if (ctx.packetByteCnt >= limit) {
                    ctx.state = PROCESS;
                }
            } else if (now - ctx.time > 1000) {
                uartWriteByte(NAK);
                ctx.state = WAIT;
            }
            break;

        case PROCESS:
        {
            bool crcValid;
            if ((ctx.packetBuf[1] == ctx.packetNum) && (ctx.packetBuf[2] == (uint8_t)~ctx.packetBuf[1])) {
                crcValid = true;
            } else {
                crcValid = false;
            }

            if (crcValid) {
                if (ctx.useCrc) {
                    uint16_t crc = (ctx.packetBuf[131] << 8) | ctx.packetBuf[132];
                    if (calcCrc(&ctx.packetBuf[3], 128) == crc) {
                        crcValid = true;
                    } else {
                        crcValid = false;
                    }
                } else {
                    uint8_t sum = 0;
                    for(int i=0; i<128; i++) {
                        sum += ctx.packetBuf[3+i];
                    }

                    crcValid = (sum == ctx.packetBuf[131]);
                }
            }

            if (crcValid) {
                memcpy(ctx.pDst, &ctx.packetBuf[3], 128);
                ctx.pDst += 128;
                ctx.payloadByteCnt += 128;
                if (ctx.payloadByteCnt % ROW_SIZE == 0) {
                    pr_debug("Buffered data:\r\n");
                    hexdump((void*)ctx.fcwRowBuf, ROW_SIZE, 8);
                    while(FCW_IsBusy() == true);

                    if (ctx.flashAddr % PAGE_SIZE == 0) {
                        pr_debug("Erasing flash page at address 0x%x\r\n", ctx.flashAddr);
                        FCW_PageErase(ctx.flashAddr);
                        while(FCW_IsBusy() == true);
                    }

                    pr_debug("Writing 1024 bytes to flash at address 0x%x\r\n", ctx.flashAddr);
                    FCW_RowWrite((uint32_t*)&ctx.fcwRowBuf, ctx.flashAddr);
                    // simulate flash write
                    //memcpy((void*)ctx.flashAddr, &ctx.fcwRowBuf, 1024);
                    while(FCW_IsBusy() == true);
                    pr_debug("Data in flash:\r\n");
                    hexdump((void*)ctx.flashAddr, ROW_SIZE, 8);
                    ctx.flashAddr += ROW_SIZE;
                    ctx.pDst = (uint8_t*)ctx.fcwRowBuf;
                }
                ctx.packetNum++;
                uartWriteByte(ACK);
            } else {
                uartWriteByte(NAK);
            }
            ctx.state = WAIT;
            break;
        }

        case WAIT:
            if (rx == SOH) {
                ctx.state = READ;
                ctx.packetBuf[0] = SOH;
                ctx.packetByteCnt = 1;
            } else if (rx == EOT) {
                // check if there is still data to write to flash
                uint32_t remainder = ctx.payloadByteCnt % ROW_SIZE;
                if (remainder) {
                    memset((void*)&ctx.fcwRowBuf[remainder-1], 0xff, ROW_SIZE - remainder);
                    pr_debug("Buffered data:\r\n");
                    hexdump((void*)ctx.fcwRowBuf, ROW_SIZE, 8);

                    while(FCW_IsBusy() == true);

                    if (ctx.flashAddr % PAGE_SIZE == 0) {
                        pr_debug("Erasing flash page at address 0x%x\r\n", ctx.flashAddr);
                        FCW_PageErase(ctx.flashAddr);
                        while(FCW_IsBusy() == true);
                    }

                    pr_debug("Writing %d bytes + padding to flash at address 0x%x\r\n", remainder, ctx.flashAddr);
                    FCW_RowWrite((uint32_t*)&ctx.fcwRowBuf, ctx.flashAddr);
                    while(FCW_IsBusy() == true);
                    hexdump((void*)ctx.flashAddr, ROW_SIZE, 8);

                    // simulate flash write
                    //memcpy((void*)ctx.flashAddr, &ctx.fcwRowBuf, 1024);
                }
                uartWriteByte(ACK);
                uartFlush();
                ctx.state = IDLE;
                pr_info("Transfer complete, wrote %d bytes, resetting...\r\n", ctx.payloadByteCnt);
                ctx.transferComplete = true;
            } else if (rx == CAN) {
                ctx.state = IDLE;
                uartFlush();
                pr_info("Transfer cancelled.\r\n");
            }
            break;

        default: break;
    }

    return ctx.transferComplete;
}
