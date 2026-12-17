/*
 * Safe DNS question-name parser for DiscordDirect.
 *
 * Used by the Russia profile to redirect only DNS queries whose QNAME matches
 * the Discord hostlist. Malformed or truncated packets return 0 so that the
 * caller passes them through unchanged.
 */
#include <ctype.h>
#include "goodbyedpi.h"
#include "dns_query.h"
#include "blackwhitelist.h"

int dns_extract_qname(const unsigned char *data, unsigned int len,
                      char *out, size_t out_size) {
    unsigned int pos, qdcount, name_len = 0, i;
    int terminated = 0;

    if (!data || !out || out_size < 2 || len < 12) return 0;

    /* QR bit must be 0: only queries are redirected. */
    if ((data[2] & 0x80) != 0) return 0;

    qdcount = ((unsigned int)data[4] << 8) | (unsigned int)data[5];
    if (qdcount == 0) return 0;

    pos = 12;
    while (pos < len) {
        unsigned int label_len = data[pos++];
        if (label_len == 0) {
            terminated = 1;
            break;
        }
        /* Compression pointers are not valid in a question name. */
        if ((label_len & 0xC0) != 0) return 0;
        if (label_len > 63 || pos + label_len > len) return 0;

        if (name_len > 0) {
            if (name_len + 1 >= out_size || name_len + 1 > HOST_MAXLEN) return 0;
            out[name_len++] = '.';
        }
        if (name_len + label_len >= out_size || name_len + label_len > HOST_MAXLEN)
            return 0;

        for (i = 0; i < label_len; i++) {
            unsigned char c = data[pos + i];
            if (!(isalnum(c) || c == '-' || c == '_')) return 0;
            out[name_len++] = (char)c;
        }
        pos += label_len;
    }

    if (!terminated || name_len == 0) return 0;
    out[name_len] = '\0';
    return (int)name_len;
}

int dns_query_matches_hostlist(const char *packet_data, unsigned int packet_len) {
    char name[HOST_MAXLEN + 1];
    int n;

    n = dns_extract_qname((const unsigned char *)packet_data, packet_len,
                          name, sizeof(name));
    if (n <= 0) return 0;
    return blackwhitelist_check_hostname(name, (size_t)n) ? 1 : 0;
}
