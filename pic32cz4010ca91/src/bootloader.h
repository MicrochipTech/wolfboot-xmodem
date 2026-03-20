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

#ifndef __BOOTLOADER_H__
#define __BOOTLOADER_H__

#define WORDS(x)    ((uint32_t)((x) / sizeof(uint32_t)))

/* Each Flash panel consists of 4KB pages.  Each page has 4 1KB rows
 * The erase size is 1 page (4KB)
*/
#define PAGE_SIZE           4096UL
#define ROW_SIZE            1024UL

#define IMAGE_ADDRESS       0x0c000000UL
#define IMAGE_MAX_LEN       0x200000UL

#define PFM1_VER            (const char *)IMAGE_ADDRESS + 0x500U
#define PFM2_VER            (const char *)IMAGE_ADDRESS + IMAGE_MAX_LEN + 0x500U

extern volatile uint32_t ms_ticks;

#endif
