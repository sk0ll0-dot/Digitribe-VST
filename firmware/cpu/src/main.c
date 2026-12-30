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
 * @file    main.c
 *
 * @brief   Main function for Freetribe CPU firmware.
 */

/*----- Includes -----------------------------------------------------*/

#include <stdbool.h>

#include "knl_main.h"
#include "usr_main.h"

#include "svc_dsp.h"

/*----- Macros -------------------------------------------------------*/

/*----- Typedefs -----------------------------------------------------*/

/*----- Static variable definitions ----------------------------------*/

/*----- Extern variable definitions ----------------------------------*/

/*----- Static function prototypes -----------------------------------*/

/*----- Extern function implementations ------------------------------*/

/**
 * @brief  Run kernel and app.
 *
 */
#include "svc_systick.h"
extern volatile unsigned dt_slow,dt_spi_fault;
extern void dt_usb_poll(void);
extern unsigned dt_due(unsigned,unsigned);
extern void dt_checkpoint(unsigned);
extern unsigned dt_ext_bad;   // DSP not started on purpose or image bad: run the app anyway
int main(void) {

    unsigned loops=0,start=0;
    while (!svc_dsp_ready() && !dt_ext_bad && !(loops && systick_get()-start>=5000)) {
        knl_main_task();
        dt_usb_poll();
        if(!loops)start=systick_get();
        if(!dt_slow && (dt_spi_fault || dt_due(systick_get()-start,++loops)) && !svc_dsp_ready()){
            dt_slow=1; dt_checkpoint(3);
        }
    }

    dt_checkpoint(3);
    /// TODO: Implement scheduler.
    //
    while (true) {

        knl_main_task();
        dt_usb_poll();
        usr_main_task();
    }

    return 0;
}

/*----- Static function implementations ------------------------------*/

/*----- End of file --------------------------------------------------*/
