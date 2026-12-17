/*
 * Unit tests for DiscordDirect hostlist isolation logic.
 * Build and run on any C99 compiler:
 *   gcc -std=c99 -D_GNU_SOURCE -DHAVE_GETLINE=1 -DHAVE_GETDELIM=1 \
 *       -I src src/blackwhitelist.c src/tls_sni.c tests/test_isolation.c -o test_isolation
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "blackwhitelist.h"
#include "tls_sni.h"
#include "dns_query.h"

static int failures = 0;
static int checks = 0;

#define CHECK(cond, msg) do { \
    checks++; \
    if (!(cond)) { failures++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
} while (0)

static int host_match(const char *host) {
    return blackwhitelist_check_hostname(host, strlen(host));
}

/* Build a minimal TLS 1.2/1.3 ClientHello with the given SNI. */
static unsigned int build_clienthello(unsigned char *buf, unsigned int cap,
                                      const char *sni, int include_ext) {
    unsigned int sn = sni ? (unsigned int)strlen(sni) : 0;
    unsigned int sni_ext = 0;
    unsigned int ext_total = 0;
    unsigned int body_len;
    unsigned int p = 0;

    if (include_ext && sn) {
        sni_ext = 4 + 2 + 1 + 2 + sn; /* ext header + list len + type + name len + name */
        ext_total = sni_ext;
    }

    /* TLS record header (5), handshake header (4) */
    buf[p++] = 0x16;
    buf[p++] = 0x03;
    buf[p++] = 0x01;
    p += 2; /* record length placeholder */

    buf[p++] = 0x01; /* ClientHello */
    p += 3; /* handshake length placeholder */

    /* legacy_version + random */
    buf[p++] = 0x03; buf[p++] = 0x03;
    memset(buf + p, 0x11, 32); p += 32;

    /* session id */
    buf[p++] = 0;
    /* cipher suites: 2 suites */
    buf[p++] = 0; buf[p++] = 4;
    buf[p++] = 0x13; buf[p++] = 0x01;
    buf[p++] = 0x13; buf[p++] = 0x02;
    /* compression methods */
    buf[p++] = 1; buf[p++] = 0;

    if (include_ext) {
        buf[p++] = (unsigned char)((ext_total >> 8) & 0xFF);
        buf[p++] = (unsigned char)(ext_total & 0xFF);
        if (sn) {
            buf[p++] = 0x00; buf[p++] = 0x00; /* server_name type */
            buf[p++] = (unsigned char)(((sni_ext - 4) >> 8) & 0xFF);
            buf[p++] = (unsigned char)((sni_ext - 4) & 0xFF);
            buf[p++] = (unsigned char)(((1 + 2 + sn) >> 8) & 0xFF);
            buf[p++] = (unsigned char)((1 + 2 + sn) & 0xFF);
            buf[p++] = 0x00; /* host_name */
            buf[p++] = (unsigned char)((sn >> 8) & 0xFF);
            buf[p++] = (unsigned char)(sn & 0xFF);
            memcpy(buf + p, sni, sn); p += sn;
        }
    }

    (void)cap;
    body_len = p - 9;
    buf[6] = (unsigned char)((body_len >> 16) & 0xFF);
    buf[7] = (unsigned char)((body_len >> 8) & 0xFF);
    buf[8] = (unsigned char)(body_len & 0xFF);
    {
        unsigned int rec_len = p - 5;
        buf[3] = (unsigned char)((rec_len >> 8) & 0xFF);
        buf[4] = (unsigned char)(rec_len & 0xFF);
    }
    return p;
}

/* Build a minimal DNS query packet for the given dotted hostname. */
static unsigned int build_dns_query(unsigned char *buf, unsigned int cap,
                                    const char *name, int response) {
    unsigned int p = 0;
    const char *label = name;
    const char *dot;

    (void)cap;
    memset(buf, 0, 12);
    buf[0] = 0x12; buf[1] = 0x34;
    buf[2] = response ? 0x81 : 0x01;
    buf[3] = 0x00;
    buf[4] = 0x00; buf[5] = 0x01; /* QDCOUNT = 1 */
    p = 12;
    while ((dot = strchr(label, '.')) != NULL) {
        unsigned int n = (unsigned int)(dot - label);
        buf[p++] = (unsigned char)n;
        memcpy(buf + p, label, n); p += n;
        label = dot + 1;
    }
    {
        unsigned int n = (unsigned int)strlen(label);
        buf[p++] = (unsigned char)n;
        memcpy(buf + p, label, n); p += n;
    }
    buf[p++] = 0x00; /* root label */
    buf[p++] = 0x00; buf[p++] = 0x01; /* QTYPE A */
    buf[p++] = 0x00; buf[p++] = 0x01; /* QCLASS IN */
    return p;
}

/* Decision used by the packet loop: first extract SNI, then check hostlist. */
static int would_manipulate(const unsigned char *pkt, unsigned int len) {
    char *host = NULL;
    unsigned int hlen = 0;
    if (!tls_extract_sni((const char *)pkt, len, &host, &hlen))
        return 0;
    return blackwhitelist_check_hostname(host, hlen);
}

int main(void) {
    unsigned char pkt[2048];
    unsigned int len;
    char *h = NULL;
    unsigned int hl = 0;

    CHECK(blackwhitelist_load_list("discord-hosts.txt"), "load repository hostlist");
    CHECK(blackwhitelist_count() >= 7, "hostlist has entries");

    /* Exact and subdomain matching */
    CHECK(host_match("discord.com"), "discord.com matches");
    CHECK(host_match("api.discord.com"), "api.discord.com matches");
    CHECK(host_match("cdn.discordapp.com"), "cdn.discordapp.com matches");
    CHECK(host_match("gateway.discord.gg"), "gateway.discord.gg matches");
    CHECK(host_match("us-east1-voice.discord.media"), "voice subdomain matches");
    CHECK(host_match("12345.discordsays.com"), "activities subdomain matches");
    CHECK(host_match("discord-attachments-uploads-prd.storage.googleapis.com"),
          "Discord-specific upload host matches");

    /* Host header forms: uppercase, port, trailing dot */
    CHECK(host_match("CDN.Discord.Com"), "case-insensitive Host match");
    CHECK(host_match("discord.com:443"), "Host with port match");
    CHECK(host_match("discord.com."), "trailing dot match");

    /* Must NOT match unrelated or lookalike domains */
    CHECK(!host_match("notdiscord.com"), "notdiscord.com does not match");
    CHECK(!host_match("discord.com.evil.com"), "suffix spoof does not match");
    CHECK(!host_match("youtube.com"), "youtube.com does not match");
    CHECK(!host_match("www.google.com"), "google.com does not match");
    CHECK(!host_match("steamcommunity.com"), "steam does not match");
    CHECK(!host_match("windowsupdate.com"), "windows update does not match");
    CHECK(!host_match("storage.googleapis.com"), "shared googleapis not matched");
    CHECK(!host_match("googleapis.com"), "googleapis not matched");
    CHECK(!host_match("cloudflare.com"), "cloudflare not matched");
    CHECK(!host_match(""), "empty host does not match");

    /* TLS SNI extraction + hostlist decision */
    len = build_clienthello(pkt, sizeof(pkt), "discord.com", 1);
    CHECK(tls_extract_sni((const char *)pkt, len, &h, &hl), "sni extract discord.com");
    CHECK(h && hl == 11 && memcmp(h, "discord.com", 11) == 0, "sni value discord.com");
    CHECK(would_manipulate(pkt, len), "discord.com ClientHello is manipulated");

    len = build_clienthello(pkt, sizeof(pkt), "gateway.discord.gg", 1);
    CHECK(would_manipulate(pkt, len), "gateway.discord.gg ClientHello is manipulated");

    len = build_clienthello(pkt, sizeof(pkt), "www.youtube.com", 1);
    CHECK(tls_extract_sni((const char *)pkt, len, &h, &hl), "sni extract youtube");
    CHECK(!would_manipulate(pkt, len), "youtube ClientHello is NOT manipulated");

    len = build_clienthello(pkt, sizeof(pkt), "notdiscord.com", 1);
    CHECK(!would_manipulate(pkt, len), "notdiscord.com ClientHello is NOT manipulated");

    /* ECH public name is not a Discord host: must not be touched */
    len = build_clienthello(pkt, sizeof(pkt), "cloudflare-ech.com", 1);
    CHECK(!would_manipulate(pkt, len), "ECH outer name is NOT manipulated");

    /* No SNI extension / no visible SNI: must not be touched */
    len = build_clienthello(pkt, sizeof(pkt), NULL, 0);
    CHECK(!tls_extract_sni((const char *)pkt, len, &h, &hl), "no SNI returns false");
    CHECK(!would_manipulate(pkt, len), "no-SNI ClientHello is NOT manipulated");

    /* Truncated ClientHello (SNI not fully present): must not crash or match */
    len = build_clienthello(pkt, sizeof(pkt), "discord.com", 1);
    CHECK(!tls_extract_sni((const char *)pkt, 20, &h, &hl),
          "truncated ClientHello returns false");
    CHECK(!would_manipulate(pkt, 20), "truncated ClientHello is NOT manipulated");

    /* Malformed/garbage data */
    memset(pkt, 0x41, 64);
    CHECK(!tls_extract_sni((const char *)pkt, 64, &h, &hl), "garbage returns false");

    /* Not TLS */
    memcpy(pkt, "GET / HTTP/1.1\r\nHost: discord.com\r\n\r\n", 38);
    CHECK(!tls_extract_sni((const char *)pkt, 38, &h, &hl), "HTTP is not TLS");

    /* DNS QNAME parsing and hostlist-scoped Russia DNS redirect decisions */
    len = build_dns_query(pkt, sizeof(pkt), "discord.com", 0);
    CHECK(dns_query_matches_hostlist((const char *)pkt, len),
          "DNS query discord.com matches hostlist");
    len = build_dns_query(pkt, sizeof(pkt), "gateway.discord.gg", 0);
    CHECK(dns_query_matches_hostlist((const char *)pkt, len),
          "DNS query gateway.discord.gg matches hostlist");
    len = build_dns_query(pkt, sizeof(pkt), "DISCORD.COM", 0);
    CHECK(dns_query_matches_hostlist((const char *)pkt, len),
          "DNS query is case-insensitive");
    len = build_dns_query(pkt, sizeof(pkt), "www.youtube.com", 0);
    CHECK(!dns_query_matches_hostlist((const char *)pkt, len),
          "DNS query www.youtube.com does not match");
    len = build_dns_query(pkt, sizeof(pkt), "notdiscord.com", 0);
    CHECK(!dns_query_matches_hostlist((const char *)pkt, len),
          "DNS query notdiscord.com does not match");
    len = build_dns_query(pkt, sizeof(pkt), "discord.com", 1);
    CHECK(!dns_query_matches_hostlist((const char *)pkt, len),
          "DNS response is not treated as query");
    len = build_dns_query(pkt, sizeof(pkt), "discord.com", 0);
    CHECK(!dns_query_matches_hostlist((const char *)pkt, 15),
          "truncated DNS query does not match");
    memset(pkt, 0, 32);
    pkt[2] = 0x01; pkt[5] = 0x01; pkt[12] = 0xC0; pkt[13] = 0x0C;
    CHECK(!dns_query_matches_hostlist((const char *)pkt, 32),
          "DNS compression pointer in question is rejected");
    memset(pkt, 0x41, 32);
    CHECK(!dns_query_matches_hostlist((const char *)pkt, 32),
          "garbage DNS data does not match");

    blackwhitelist_free();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
