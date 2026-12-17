/*
 * Minimal TLS ClientHello SNI extractor for DiscordDirect.
 *
 * Bounds-checked parser for the first TLS record in a TCP packet.
 * It intentionally does not attempt to decrypt ECH: only the visible SNI
 * (ClientHelloOuter public name, if any) can be read. If the SNI is hidden
 * or absent, extraction fails and the connection is left untouched.
 */
#include <string.h>
#include "tls_sni.h"

static int read_u16(const unsigned char *d, size_t len, size_t *pos,
                    unsigned int *out) {
    if (*pos + 2 > len) return 0;
    *out = ((unsigned int)d[*pos] << 8) | (unsigned int)d[*pos + 1];
    *pos += 2;
    return 1;
}

static int read_u24(const unsigned char *d, size_t len, size_t *pos,
                    unsigned int *out) {
    if (*pos + 3 > len) return 0;
    *out = ((unsigned int)d[*pos] << 16) |
           ((unsigned int)d[*pos + 1] << 8) |
           (unsigned int)d[*pos + 2];
    *pos += 3;
    return 1;
}

int tls_extract_sni(const char *pktdata, unsigned int pktlen,
                    char **hostnameaddr, unsigned int *hostnamelen) {
    const unsigned char *d = (const unsigned char *)pktdata;
    size_t len = pktlen;
    size_t pos = 0;
    unsigned int rec_len, hs_len, ext_total;
    size_t ext_end;
    char *found = NULL;
    unsigned int found_len = 0;

    if (hostnameaddr) *hostnameaddr = NULL;
    if (hostnamelen) *hostnamelen = 0;
    if (!pktdata || !hostnameaddr || !hostnamelen || len < 9) return 0;

    /* TLS handshake record: type 0x16, legacy version 0x03xx. */
    if (d[0] != 0x16 || d[1] != 0x03) return 0;
    rec_len = ((unsigned int)d[3] << 8) | (unsigned int)d[4];
    if (rec_len < 4) return 0;

    /* Cap the record to the bytes actually present in this packet. */
    if ((size_t)rec_len + 5 < len)
        len = (size_t)rec_len + 5;

    pos = 5;
    /* Handshake message: ClientHello (0x01). */
    if (pos >= len || d[pos] != 0x01) return 0;
    pos++;
    if (!read_u24(d, len, &pos, &hs_len)) return 0;
    (void)hs_len;

    /* legacy_version (2) + random (32) */
    if (pos + 2 + 32 > len) return 0;
    pos += 2 + 32;

    /* session_id */
    if (pos + 1 > len) return 0;
    {
        unsigned int sid_len = d[pos++];
        if (sid_len > 32 || pos + sid_len > len) return 0;
        pos += sid_len;
    }

    /* cipher_suites */
    {
        unsigned int cs_len;
        if (!read_u16(d, len, &pos, &cs_len)) return 0;
        if (cs_len < 2 || (cs_len & 1u) || pos + cs_len > len) return 0;
        pos += cs_len;
    }

    /* compression_methods */
    if (pos + 1 > len) return 0;
    {
        unsigned int cm_len = d[pos++];
        if (cm_len < 1 || pos + cm_len > len) return 0;
        pos += cm_len;
    }

    /* Extensions block (optional in SSLv3/TLS 1.0). */
    if (pos == len) return 0;
    if (!read_u16(d, len, &pos, &ext_total)) return 0;
    if (ext_total < 4) return 0;

    ext_end = pos + ext_total;
    if (ext_end > len) ext_end = len; /* tolerate truncated later extensions */

    while (pos + 4 <= ext_end) {
        unsigned int ext_type, ext_len;
        size_t ext_data_end;

        ext_type = ((unsigned int)d[pos] << 8) | (unsigned int)d[pos + 1];
        ext_len = ((unsigned int)d[pos + 2] << 8) | (unsigned int)d[pos + 3];
        pos += 4;

        if (pos + ext_len > ext_end) break; /* truncated extension */
        ext_data_end = pos + ext_len;

        if (ext_type == 0x0000 && !found) {
            /* server_name extension */
            size_t p = pos;
            unsigned int list_len;
            if (read_u16(d, ext_data_end, &p, &list_len) &&
                list_len >= 3 && list_len <= ext_data_end - p) {
                size_t list_end = p + list_len;
                while (p + 3 <= list_end) {
                    unsigned int name_type = d[p];
                    unsigned int name_len = ((unsigned int)d[p + 1] << 8) |
                                            (unsigned int)d[p + 2];
                    p += 3;
                    if (p + name_len > list_end) break;
                    if (name_type == 0 && name_len >= 1) {
                        found = (char *)(d + p);
                        found_len = name_len;
                        break;
                    }
                    p += name_len;
                }
            }
        }

        pos = ext_data_end;
    }

    if (!found) return 0;

    /* Reject control characters; DNS names are printable ASCII. */
    for (unsigned int i = 0; i < found_len; i++) {
        unsigned char c = (unsigned char)found[i];
        if (c < 0x21 || c > 0x7E) return 0;
    }

    *hostnameaddr = found;
    *hostnamelen = found_len;
    return 1;
}
