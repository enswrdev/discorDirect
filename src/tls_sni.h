#ifndef TLS_SNI_H
#define TLS_SNI_H

#include <stddef.h>

/*
 * Parse a TLS ClientHello and return a pointer to the visible SNI hostname.
 *
 * Returns TRUE when a visible SNI hostname is found.
 * Returns FALSE for non-TLS data, truncated/partial data without a complete
 * SNI extension, missing SNI, or invalid data. Callers must treat FALSE as
 * "unknown hostname" and must not apply any DPI circumvention in that case.
 */
int tls_extract_sni(const char *pktdata, unsigned int pktlen,
                    char **hostnameaddr, unsigned int *hostnamelen);

#endif
