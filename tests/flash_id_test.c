/* SPDX-License-Identifier: GPL-3.0-only */
/* FL_JEDEC_OK (firmware/src/flash_id.h): both parts FM-1s carry are accepted, anything else is not. */
#include <stdio.h>
#include "flash_id.h"
int main(void)
{
    int bad = 0;
    bad |= !FL_JEDEC_OK(0x856014u);              /* Puya P25Q80 */
    bad |= !FL_JEDEC_OK(0xB36014u);              /* UC25HQ80 */
    bad |= FL_JEDEC_OK(0u) || FL_JEDEC_OK(0xFFFFFFu) || FL_JEDEC_OK(0xEF4014u) || FL_JEDEC_OK(0x856015u);
    printf("flash id test %s\n", bad ? "FAILED" : "passed");
    return bad;
}
