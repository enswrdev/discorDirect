#ifndef BLACKWHITELIST_H
#define BLACKWHITELIST_H

#include <stddef.h>

int blackwhitelist_load_list(const char *filename);
int blackwhitelist_check_hostname(const char *host_addr, size_t host_len);
unsigned int blackwhitelist_count(void);
void blackwhitelist_free(void);

#endif
