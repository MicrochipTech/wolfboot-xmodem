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

#include <stddef.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "bsp/bsp.h"
#include "definitions.h"
#include "utils.h"
#include "image.h"
#include "bootloader.h"
#include "xmodem.h"

static PROGRAM_FLASH_BANK bank = PROGRAM_FLASH_BANK_1;
static struct wolfBoot_image img;
static uintptr_t pImg = (uintptr_t)IMAGE_ADDRESS;
static bool startUpdate = false;
volatile uint32_t ms_ticks;

SYSTICK_CALLBACK systickCb(uintptr_t context)
{
    ms_ticks++;
}

int bootImage(uint32_t address)
{
    uint32_t msp            = *(volatile uint32_t *)(address);
    uint32_t reset_vector   = *(volatile uint32_t *)(address + 4U);

    if (reset_vector == 0xffffffff) {
        pr_warn("Flash is blank, not jumping\r\n");
        return 0;
    }

    NVIC_INT_Disable();

    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;

    SCB_DisableICache();
    SCB_DisableDCache();

    SERCOM1_USART_Disable();

    GCLK_REGS->GCLK_GENCTRL[0] = GCLK_GENCTRL_DIV(1) | GCLK_GENCTRL_SRC(GCLK_GENCTRL_SRC_DFLL_Val) | GCLK_GENCTRL_GENEN_Msk;
    while((GCLK_REGS->GCLK_SYNCBUSY & GCLK_SYNCBUSY_GENCTRL0_Msk) == GCLK_SYNCBUSY_GENCTRL0_Msk);
    OSCCTRL_REGS->OSCCTRL_PLL0CTRL &= ~OSCCTRL_PLL0CTRL_ENABLE_Msk;

    __set_MSP(msp);

    __DSB();
    __ISB();

    asm("bx %0"::"r" (reset_vector));

    return 0;
}

int wolfBootVerifyImage(void)
{
    int ret = 0;
    memset(&img, 0, sizeof(img));

    img.hdr = (uint8_t*)pImg;

    if ((ret = wolfBoot_open_image_address(&img, (uint8_t*)pImg)) < 0) {
        pr_error("Error opening image\r\n");
        ret = -1;
    }

    if ((ret = wolfBoot_verify_integrity(&img)) < 0) {
        pr_error("Error verifying image integrity\r\n");
        ret = -1;
    }

    if ((ret = wolfBoot_verify_authenticity(&img)) < 0) {
        pr_error("Error verifying image authenticity\r\n");
        ret = -1;
    }

    return ret;
}

int compareImageVersions(const char *v1, const char *v2)
{
    int major1 = 0, minor1 = 0, patch1 = 0;
    int major2 = 0, minor2 = 0, patch2 = 0;

    sscanf(v1, "%d.%d.%d", &major1, &minor1, &patch1);
    sscanf(v2, "%d.%d.%d", &major2, &minor2, &patch2);

    if (major1 > major2) return 1;
    if (major1 < major2) return -1;

    if (minor1 > minor2) return 1;
    if (minor1 < minor2) return -1;

    if (patch1 > patch2) return 1;
    if (patch1 < patch2) return -1;

    return 0;
}

void selectBank(PROGRAM_FLASH_BANK bank)
{
    FCW_ProgramFlashBankSelect(bank);
    DCACHE_CLEAN_INVALIDATE();
    ICACHE_INVALIDATE();
    __DSB();
    __ISB();
}

uint8_t swapBank(void)
{
    PROGRAM_FLASH_BANK bank = FCW_ProgramFlashBankGet();

    if (bank == PROGRAM_FLASH_BANK_1) {
        bank = PROGRAM_FLASH_BANK_2;
    } else {
        bank = PROGRAM_FLASH_BANK_1;
    }

    selectBank(bank);

    return (uint8_t)bank;
}

static void forceUpdate(void)
{
    pr_info("Forced update mode, current bank pointer is %d\r\n", bank);
    pr_info("Press SW0 to toggle bank\r\n");
    pr_info("Press SW1 to start update\r\n");

    do {
        if (SWITCH0_Get() == SWITCH0_STATE_PRESSED) {
            while (SWITCH0_Get() == SWITCH0_STATE_PRESSED);
            bank = swapBank();
            pr_info("Selected bank %d\r\n", bank);
        }

        if (SWITCH1_Get() == SWITCH1_STATE_PRESSED) {
            while (SWITCH1_Get() == SWITCH1_STATE_PRESSED);
            startUpdate = true;
        }

    } while (startUpdate == false);
}

int main(void)
{
    bool forcedUpdate = false;
    bool transferComplete = false;
    int ret;

    SYS_Initialize ( NULL );
    SYSTICK_TimerCallbackSet(systickCb, NULL);

    LED0_On();
    LED1_On();

    uart_printf("WolfBoot XMODEM Bootloader\r\n");

    if (SWITCH1_Get() == SWITCH1_STATE_RELEASED) {
        if (compareImageVersions(PFM1_VER, PFM2_VER) >= 0) {
            bank = PROGRAM_FLASH_BANK_1;
        } else {
            bank = PROGRAM_FLASH_BANK_2;
        }

        pr_info("Booting latest image from bank %d\r\n", bank);

        selectBank(bank);

        if (wolfBootVerifyImage() == 0) {
            bootImage((uint32_t)img.fw_base);
        } else {
            // try booting other image
            bank = swapBank();
            pr_warn("Booting previous version from bank %d\r\n", bank);
            if (wolfBootVerifyImage() == 0) {
                bootImage((uint32_t)img.fw_base);
            } else {
                pr_warn("Flash blank or invalid image, preparing to update...\r\n");
                selectBank(PROGRAM_FLASH_BANK_1);
            }
        }
    } else {
        while (SWITCH1_Get() == SWITCH1_STATE_PRESSED);
        forcedUpdate = true;
        forceUpdate();
    }

    SYSTICK_TimerStart();
    xmodemInit(pImg);
    hexdump((void*)(pImg + 0x1000), ROW_SIZE, 8);

    while (true) {
        SYS_Tasks();

        transferComplete = xmodemTask();

        if (transferComplete == true) {
            transferComplete = false;
            startUpdate = false;
            if (forcedUpdate == true) {
                pr_info("Press SW1 to start another upate or SW0 to reset\r\n");
                while ((SWITCH1_Get() == SWITCH1_STATE_RELEASED) && (SWITCH0_Get() == SWITCH0_STATE_RELEASED));
                if (SWITCH1_Get() == SWITCH1_STATE_PRESSED) {
                    while (SWITCH1_Get() == SWITCH1_STATE_PRESSED);
                    forceUpdate();
                    xmodemInit(pImg);
                } else if (SWITCH0_Get() == SWITCH0_STATE_PRESSED) {
                    while (SWITCH0_Get() == SWITCH0_STATE_PRESSED);
                    NVIC_SystemReset();
                }
            } else {
                NVIC_SystemReset();
            }
        }
    }

    return ( EXIT_FAILURE );
}
