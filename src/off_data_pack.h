#ifndef OFF_DATA_PACK_H
#define OFF_DATA_PACK_H
#include <stddef.h>
int off_data_pack_prepare(char *game_directory, size_t capacity);
const char *off_data_pack_error(void);
#endif
