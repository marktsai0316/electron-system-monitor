#include "os_info.h"

#include <stdbool.h>
#include <string.h>
#include <sys/utsname.h>

static bool decode_value(char *out, size_t capacity, const char *value)
{
    const char quote = *value == '"' || *value == '\'' ? *value++ : '\0';
    size_t length = 0;
    bool closed = quote == '\0';

    while (*value != '\0') {
        if (quote && *value == quote) {
            closed = true;
            ++value;
            break;
        }
        if (*value == '\\' && quote != '\'' && value[1] != '\0' &&
            (quote == '\0' || strchr("\\\"$`", value[1]) != NULL)) {
            ++value;
        }
        if (length + 1 >= capacity) return false;
        if ((unsigned char)*value < 0x20U) return false;
        out[length++] = *value++;
    }

    if (quote && value[strspn(value, " \t")] != '\0') return false;
    if (!closed || length == 0) return false;
    out[length] = '\0';
    return true;
}

void os_release_display_name(FILE *release, char *out, size_t capacity)
{
    char pretty[192] = "";
    char name[192] = "";
    char line[768];

    while (release && fgets(line, sizeof line, release)) {
        if (strchr(line, '\n') == NULL && !feof(release)) {
            int c;
            while ((c = fgetc(release)) != EOF && c != '\n') {}
            continue;
        }
        line[strcspn(line, "\r\n")] = '\0';
        char decoded[192];
        const char pretty_key[] = "PRETTY_NAME=";
        const char name_key[] = "NAME=";
        if (strncmp(line, pretty_key, sizeof pretty_key - 1) == 0 &&
            decode_value(decoded, sizeof decoded, line + sizeof pretty_key - 1)) {
            snprintf(pretty, sizeof pretty, "%s", decoded);
        } else if (strncmp(line, name_key, sizeof name_key - 1) == 0 &&
                   decode_value(decoded, sizeof decoded, line + sizeof name_key - 1)) {
            snprintf(name, sizeof name, "%s", decoded);
        }
    }
    if (capacity) snprintf(out, capacity, "%s", pretty[0] ? pretty : name[0] ? name : "Linux");
}

void os_info_read(os_info_t *info)
{
    FILE *release = fopen("/etc/os-release", "r");
    if (!release) release = fopen("/usr/lib/os-release", "r");
    os_release_display_name(release, info->distribution, sizeof info->distribution);
    if (release) fclose(release);

    struct utsname kernel;
    if (uname(&kernel) == 0) {
        snprintf(info->kernel, sizeof info->kernel, "%s", kernel.release);
        snprintf(info->architecture, sizeof info->architecture, "%s", kernel.machine);
    } else {
        snprintf(info->kernel, sizeof info->kernel, "%s", "Unavailable");
        snprintf(info->architecture, sizeof info->architecture, "%s", "Unavailable");
    }
}
