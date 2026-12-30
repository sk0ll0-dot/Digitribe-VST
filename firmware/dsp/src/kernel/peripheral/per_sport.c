/*----------------------------------------------------------------------

                     This file is part of Freetribe

                https://github.com/bangcorrupt/freetribe

                                License

                   GNU AFFERO GENERAL PUBLIC LICENSE
                      Version 3, 19 November 2007

                           AGPL-3.0-or-later

 Freetribe is free software: you can redistribute it and/or modify it
under the terms of the GNU Affero General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
                  (at your option) any later version.

     Freetribe is distributed in the hope that it will be useful,
      but WITHOUT ANY WARRANTY; without even the implied warranty
        of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
          See the GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
 along with this program. If not, see <https://www.gnu.org/licenses/>.

                       Copyright bangcorrupt 2023

----------------------------------------------------------------------*/

/**
 * @file    per_sport.c
 *
 * @brief   Peripheral driver for for BF523 SPORT.
 */

/*----- Includes -----------------------------------------------------*/

#include <stdbool.h>
#include <stdint.h>

#include <blackfin.h>
#include <builtins.h>

#include "types.h"

#include "per_sport.h"

#include "knl_profile.h"

/*----- Macros -------------------------------------------------------*/

/// TODO: Add this to defBF52x_base.h and rebuild toolchain.
//
#define DTYPE_SIGX 0x0004 /* SPORTx RCR1 Data Format Sign Extend */

/*----- Typedefs -----------------------------------------------------*/

typedef struct {

} t_sport;

/*----- Static variable definitions ----------------------------------*/

// SPORT0 DMA transmit buffer
static volatile fract32 g_codec_tx_buffer[2];
// SPORT0 DMA receive buffer
static volatile fract32 g_codec_rx_buffer[2];

// Single producer (SPORT ISR), single consumer (audio loop).
static volatile unsigned issued, completed, published, late_frames;
static unsigned processing;
static volatile fract32 incoming[2];
static fract32 g_codec_in[2], g_codec_out[2][2];

static uint64_t g_start;
static uint64_t g_stop;
static volatile uint64_t g_elapsed;

/*----- Extern variable definitions ----------------------------------*/

/*----- Static function prototypes -----------------------------------*/

static void _sport0_isr(void) __attribute__((interrupt_handler));

/*----- Extern function implementations ------------------------------*/

void sport0_init(void) {

    /// TODO: Do we need secondary enabled?

    // Configure SPORT0 Rx.
    // Clock Falling Edge, Receive Frame Sync, Data Format Sign Extend.
    *pSPORT0_RCR1 = RCKFE | RFSR | DTYPE_SIGX;
    // Rx Stereo Frame Sync Enable, Rx Word Length 32 bit.
    *pSPORT0_RCR2 = RSFSE | SLEN(0x1f); // RXSE;

    // Configure SPORT0 Tx.
    *pSPORT0_TCR1 = TCKFE | TFSR;
    *pSPORT0_TCR2 = TSFSE | SLEN(0x1f); // TXSE ;
    ssync();

    /// TODO: DMA linked descriptor mode.

    // SPORT0 Rx DMA.
    *pDMA3_PERIPHERAL_MAP = PMAP_SPORT0RX;
    /* *pDMA3_CONFIG = 0x108a; // 0x760a; */
    *pDMA3_CONFIG = FLOW_AUTO | DI_EN | WDSIZE_32 | WNR;
    // Start address of data buffer.
    *pDMA3_START_ADDR = &g_codec_rx_buffer;
    // DMA inner loop count.
    *pDMA3_X_COUNT = 2; // 2 samples.
    // Inner loop address increment.
    *pDMA3_X_MODIFY = 4; // 32 bit.
    ssync();

    // SPORT0 Tx DMA.
    *pDMA4_PERIPHERAL_MAP = PMAP_SPORT0TX;
    /* *pDMA4_CONFIG = 0x1008; // 0x7608; */
    *pDMA4_CONFIG = FLOW_AUTO | WDSIZE_32;
    // Start address of data buffer
    *pDMA4_START_ADDR = &g_codec_tx_buffer;
    // DMA inner loop count
    *pDMA4_X_COUNT = 2; // 2 samples.
    // Inner loop address increment
    *pDMA4_X_MODIFY = 4; // 32 bit.
    ssync();

    // SPORT0 Rx DMA3 interrupt IVG9.
    *pSIC_IAR2 |= P16_IVG(9);
    ssync();

    // Set SPORT0 Rx interrupt vector.
    *pEVT9 = _sport0_isr;
    ssync();

    // Enable SPORT0 Rx interrupt.
    *pSIC_IMASK0 |= IRQ_DMA3;
    ssync();

    int i;
    // unmask in the core event processor
    asm volatile("cli %0; bitset(%0, 9); sti %0; csync;" : "=d"(i));
    ssync();

    // Enable SPORT0 Rx DMA.
    *pDMA3_CONFIG |= DMAEN;
    ssync();

    // Enable SPORT0 Tx DMA.
    *pDMA4_CONFIG |= DMAEN;
    ssync();

    // Enable SPORT0 Rx.
    *pSPORT0_RCR1 |= RSPEN;
    ssync();

    // Enable SPORT0 Tx.
    *pSPORT0_TCR1 |= TSPEN;
    ssync();
}

void sport1_init(void) {

    /// /// TODO: Do we need secondary enabled?
    ///
    /// // Configure SPORT1 Rx.
    /// *pSPORT1_RCR1 = RCKFE | RFSR | DTYPE_SIGX;
    /// *pSPORT1_RCR2 = RSFSE | SLEN(0x1f); // RXSE ;
    ///
    /// // Configure SPORT1 Tx.
    /// *pSPORT1_TCR1 = TCKFE | TFSR;
    /// *pSPORT1_TCR2 = TSFSE | SLEN(0x1f); // TXSE  ;
    /// ssync();
    ///
    /// /// TODO: DMA linked descriptor mode.
    ///
    /// // SPORT1 Rx DMA.
    /// *pDMA5_PERIPHERAL_MAP = PMAP_SPORT1RX;
    /// // Configure DMA.
    /// *pDMA5_CONFIG = FLOW_AUTO | WDSIZE_32 | WNR;
    /// // Start address of data buffer.
    /// *pDMA5_START_ADDR = &g_cpu_rx_buffer;
    /// // DMA inner loop count.
    /// *pDMA5_X_COUNT = 2; // 2 samples.
    /// // Inner loop address increment.
    /// *pDMA5_X_MODIFY = 4; // 32 bit.
    /// ssync();
    ///
    /// // SPORT1 Tx DMA.
    /// *pDMA6_PERIPHERAL_MAP = PMAP_SPORT1TX;
    /// // Configure DMA.
    /// *pDMA6_CONFIG = FLOW_AUTO | WDSIZE_32;
    /// // Start address of data buffer
    /// *pDMA6_START_ADDR = &g_cpu_tx_buffer;
    /// // DMA inner loop count
    /// *pDMA6_X_COUNT = 2; // 2 samples.
    /// // Inner loop address increment
    /// *pDMA6_X_MODIFY = 4; // 32 bit.
    /// ssync();
    ///
    /// // Enable SPORT1 Rx DMA.
    /// *pDMA5_CONFIG |= DMAEN;
    /// ssync();
    ///
    /// // Enable SPORT1 Tx DMA.
    /// *pDMA6_CONFIG |= DMAEN;
    /// ssync();
    ///
    /// // Enable SPORT1 Rx.
    /// *pSPORT1_RCR1 |= RSPEN;
    /// ssync();
    ///
    /// // Enable SPORT1 Tx.
    /// *pSPORT1_TCR1 |= TSPEN;
    /// ssync();
}

fract32 *sport0_get_rx_buffer(void) { return g_codec_in; }
fract32 *sport0_get_tx_buffer(void) { return g_codec_out[published^1u]; }

bool sport0_frame_received(void) {
    processing=issued;
    if(processing==completed)return false;
    g_codec_in[0]=incoming[0];
    g_codec_in[1]=incoming[1];
    // Retry on the next loop if the pair changed during the copy.
    return processing==issued;
}

void sport0_frame_processed(void) {
    __asm__ volatile ("" ::: "memory");
    published^=1u;
    completed=processing;
}

unsigned sport0_late_frames(void) { return late_frames; }

static inline void exchange_frame(void) {
    if(issued!=completed)late_frames++;
    incoming[0]=g_codec_rx_buffer[0];
    incoming[1]=g_codec_rx_buffer[1];
    unsigned slot=published;
    g_codec_tx_buffer[0]=g_codec_out[slot][0];
    g_codec_tx_buffer[1]=g_codec_out[slot][1];
    issued++;
}

uint64_t sport0_period(void) { return g_elapsed; }

/// TODO: Block processing.  For now we process each frame as it arrives.
__attribute__((interrupt_handler)) static void _sport0_isr(void) {

    // Clear interrupt status.
    *pDMA3_IRQ_STATUS = DMA_DONE;
    ssync();

    g_stop = cycles();

    g_elapsed = g_stop - g_start;

    exchange_frame();

    g_start = cycles();
}

/*----- Static function implementations ------------------------------*/

/*----- End of file --------------------------------------------------*/
