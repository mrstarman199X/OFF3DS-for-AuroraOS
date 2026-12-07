/* OFF for AuroraOS: boot from the complete game archive embedded in OFF.bin.
 * AuroraOS ROMFS is read-only; the first launch copies its files into the
 * app's private data folder so EasyRPG can write saves there. */
#include <aurora_app.h>
#include <stddef.h>
#include "off_data_pack.h"

int off_easyrpg_application_main(void);

int main(void) {
    return off_easyrpg_application_main();
}

int off_choose_game_directory(char *out, size_t capacity) {
    return off_data_pack_prepare(out, capacity);
}
