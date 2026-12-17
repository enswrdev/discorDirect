/*
 * Windows smoke test: verifies that the DiscordDirect WinDivert filter
 * expression compiles with the real WinDivert user-mode helper.
 * No administrator rights or driver load are needed for filter compilation.
 */
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "windivert.h"
#include "discord_filter.h"

int main(void) {
    char object[4096];
    const char *error = NULL;
    UINT error_pos = 0;
    BOOL ok = WinDivertHelperCompileFilter(
        FILTER_DISCORD_DIRECT,
        WINDIVERT_LAYER_NETWORK,
        object,
        (UINT)sizeof(object),
        &error,
        &error_pos
    );

    if (!ok) {
        const char *filter = FILTER_DISCORD_DIRECT;
        size_t len = strlen(filter);
        size_t start = (error_pos > 40) ? (size_t)error_pos - 40 : 0;
        printf("FAIL: WinDivert filter compilation failed at %u of %u: %s\n",
               (unsigned int)error_pos, (unsigned int)len,
               error ? error : "(no message)");
        printf("Context: ...%.*s...\n", (int)(len - start > 90 ? 90 : len - start), filter + start);
        return 1;
    }
    if (object[0] == '\0') {
        printf("FAIL: WinDivert returned an empty compiled filter\n");
        return 1;
    }
    printf("OK: WinDivert filter compiled (%u chars)\n",
           (unsigned int)strlen(object));
    return 0;
}
