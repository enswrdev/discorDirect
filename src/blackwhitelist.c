/*
 * Domain hostlist for DiscordDirect (based on GoodbyeDPI blacklist code).
 *
 * This is a simple domain hash table.
 * Domain records are added from a text file, one domain per line.
 * Empty lines and lines starting with '#' are ignored.
 *
 * Matching is case-insensitive and works on domain label boundaries:
 *   - "discord.com" matches "discord.com" and "cdn.discord.com"
 *   - "discord.com" does NOT match "notdiscord.com" or "discord.com.evil.com"
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/types.h>
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#endif

#include "goodbyedpi.h"
#include "utils/uthash.h"
#include "utils/getline.h"
#include "blackwhitelist.h"

typedef struct blackwhitelist_record {
    const char *host;
    UT_hash_handle hh;   /* makes this structure hashable */
} blackwhitelist_record_t;

static blackwhitelist_record_t *blackwhitelist = NULL;

static int check_get_hostname(const char *host) {
    blackwhitelist_record_t *tmp_record = NULL;
    if (!blackwhitelist) return FALSE;

    HASH_FIND_STR(blackwhitelist, host, tmp_record);
    if (tmp_record) {
        debug("check_get_hostname found host\n");
        return TRUE;
    }
    debug("check_get_hostname host not found\n");
    return FALSE;
}

/*
 * Normalize a hostname into a lowercase, port-less, trailing-dot-less form.
 * Returns TRUE on success.
 */
static int normalize_hostname(const char *in, size_t in_len,
                              char *out, size_t out_size) {
    size_t start = 0;
    size_t end = in_len;
    size_t i, n = 0;
    const char *colon;

    if (!in || !out || out_size < 2) return FALSE;

    /* Trim leading and trailing whitespace. */
    while (start < end && (in[start] == ' ' || in[start] == '\t' ||
                           in[start] == '\r' || in[start] == '\n'))
        start++;
    while (end > start && (in[end - 1] == ' ' || in[end - 1] == '\t' ||
                           in[end - 1] == '\r' || in[end - 1] == '\n'))
        end--;

    if (start >= end) return FALSE;

    /* Strip a trailing HTTP/HTTPS port (e.g. "discord.com:443"). */
    colon = memchr(in + start, ':', end - start);
    if (colon)
        end = (size_t)(colon - in);
    if (end <= start) return FALSE;

    /* Strip trailing dots (fully qualified form "discord.com."). */
    while (end > start && in[end - 1] == '.')
        end--;
    if (end <= start) return FALSE;

    /* Strip a leading "*." wildcard used by some hostlist formats. */
    if (end - start > 2 && in[start] == '*' && in[start + 1] == '.')
        start += 2;

    for (i = start; i < end; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '.') {
            /* Reject empty labels ("a..b", ".a"). */
            if (n == 0 || out[n - 1] == '.') return FALSE;
            if (n + 1 >= out_size) return FALSE;
            out[n++] = '.';
        }
        else if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                 (c >= 'A' && c <= 'Z') || c == '-' || c == '_') {
            if (n + 1 >= out_size) return FALSE;
            out[n++] = (char)tolower(c);
        }
        else {
            return FALSE;
        }
    }

    if (n == 0 || n > HOST_MAXLEN || out[n - 1] == '.') return FALSE;
    out[n] = '\0';
    return TRUE;
}

static int add_hostname(const char *host) {
    blackwhitelist_record_t *tmp_record;
    char *host_c;

    if (!host)
        return FALSE;

    if (check_get_hostname(host))
        return FALSE;

    host_c = strdup(host);
    if (!host_c)
        return FALSE;

    tmp_record = malloc(sizeof(blackwhitelist_record_t));
    if (!tmp_record) {
        free(host_c);
        return FALSE;
    }

    tmp_record->host = host_c;
    HASH_ADD_KEYPTR(hh, blackwhitelist, tmp_record->host,
                    strlen(tmp_record->host), tmp_record);
    debug("Added host %s\n", host_c);
    return TRUE;
}

int blackwhitelist_load_list(const char *filename) {
    char *line = NULL;
    size_t linelen = 0;
    int cnt = 0;
    int first_line = 1;
    ssize_t read;
    FILE *fp;

    if (!filename)
        return FALSE;

    fp = fopen(filename, "r");
    if (!fp) return FALSE;

    while ((read = getline(&line, &linelen, fp)) != -1) {
        char *p = line;
        char *hash;
        char normalized[HOST_MAXLEN + 1];
        size_t len;

        (void)read;

        /* Skip UTF-8 BOM on the first line. */
        if (first_line) {
            first_line = 0;
            if ((unsigned char)p[0] == 0xEF &&
                (unsigned char)p[1] == 0xBB &&
                (unsigned char)p[2] == 0xBF) {
                p += 3;
            }
        }

        /* Strip comments. */
        hash = strchr(p, '#');
        if (hash) *hash = '\0';

        len = strlen(p);
        while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == '\n' ||
                           p[len - 1] == ' ' || p[len - 1] == '\t'))
            p[--len] = '\0';

        while (*p == ' ' || *p == '\t')
            p++;

        if (len == 0)
            continue;

        if (!normalize_hostname(p, strlen(p), normalized, sizeof(normalized))) {
            printf("WARNING: invalid host entry skipped: %s\n", p);
            continue;
        }
        if (!strchr(normalized, '.')) {
            printf("WARNING: host %s has no dot and has been skipped\n", normalized);
            continue;
        }
        if (add_hostname(normalized))
            cnt++;
    }
    free(line);
    fclose(fp);

    if (!blackwhitelist) return FALSE;
    printf("Loaded %d new hosts from file %s (%u total)\n",
           cnt, filename, blackwhitelist_count());
    return TRUE;
}

/*
 * Check whether host_addr (a TLS SNI name or HTTP Host header value) equals
 * an entry in the hostlist or is a subdomain of one.
 */
int blackwhitelist_check_hostname(const char *host_addr, size_t host_len) {
    char current_host[HOST_MAXLEN + 1];
    char *tokenized_host;

    if (!host_addr || host_len == 0) return FALSE;
    if (!normalize_hostname(host_addr, host_len, current_host, sizeof(current_host)))
        return FALSE;

    if (check_get_hostname(current_host))
        return TRUE;

    tokenized_host = strchr(current_host, '.');
    while (tokenized_host != NULL && tokenized_host[1] != '\0') {
        if (check_get_hostname(tokenized_host + 1))
            return TRUE;
        tokenized_host = strchr(tokenized_host + 1, '.');
    }

    debug("____blackwhitelist_check_hostname FALSE: host %s\n", current_host);
    return FALSE;
}

unsigned int blackwhitelist_count(void) {
    return (unsigned int)HASH_COUNT(blackwhitelist);
}

void blackwhitelist_free(void) {
    blackwhitelist_record_t *record, *tmp;
    HASH_ITER(hh, blackwhitelist, record, tmp) {
        HASH_DEL(blackwhitelist, record);
        free((char *)record->host);
        free(record);
    }
    blackwhitelist = NULL;
}
