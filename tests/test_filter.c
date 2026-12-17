/*
 * Windows smoke test: verifies that the DiscordDirect WinDivert filter
 * expressions compile with the real WinDivert user-mode helper.
 * No administrator rights or driver load are needed for filter compilation.
 */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "windivert.h"
#include "discord_filter.h"

static int check_filter(const char *label, const char *filter) {
    char object[8192];
    const char *error = NULL;
    UINT error_pos = 0;
    BOOL ok = WinDivertHelperCompileFilter(
        filter,
        WINDIVERT_LAYER_NETWORK,
        object,
        (UINT)sizeof(object),
        &error,
        &error_pos
    );

    if (!ok) {
        size_t len = strlen(filter);
        size_t start = (error_pos > 40) ? (size_t)error_pos - 40 : 0;
        printf("FAIL: %s WinDivert filter compilation failed at %u of %u: %s\n",
               label, (unsigned int)error_pos, (unsigned int)len,
               error ? error : "(no message)");
        printf("Context: ...%.*s...\n",
               (int)(len - start > 90 ? 90 : len - start), filter + start);
        return 0;
    }
    if (object[0] == '\0') {
        printf("FAIL: %s WinDivert returned an empty compiled filter\n", label);
        return 0;
    }
    printf("OK: %s WinDivert filter compiled (%u chars)\n",
           label, (unsigned int)strlen(object));
    return 1;
}

int main(void) {
    if (!check_filter("direct", FILTER_DISCORD_DIRECT)) return 1;
    if (!check_filter("russia", FILTER_DISCORD_RUSSIA)) return 1;
    return 0;
}
