#ifndef DISCORDDIRECT_DNS_QUERY_H
#define DISCORDDIRECT_DNS_QUERY_H

#include <stddef.h>

/*
 * Extract the first question name (QNAME) from a DNS query packet.
 * Returns the length of the name, or 0 if the packet is not a valid query
 * or the name cannot be parsed safely.
 */
int dns_extract_qname(const unsigned char *data, unsigned int len,
                      char *out, size_t out_size);

/*
 * Return 1 if the DNS query's QNAME matches the loaded Discord hostlist.
 */
int dns_query_matches_hostlist(const char *packet_data, unsigned int packet_len);

#endif
