#define _GNU_SOURCE
#include "app_manager.h"
#include "hf_ascii.h"

#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define HF_APP_REGISTRY "/userdisk/secondary/miniapp/data/mini_app/pkg/packages.json"
#define HF_APP_REGISTRY_MAX (1024U * 1024U)
#define HF_APP_MANIFEST_MAX (128U * 1024U)
#define HF_APP_PACKAGE_ROOT "/userdisk/secondary/miniapp/data/mini_app/pkg"

typedef struct {
    const char *text;
    size_t length;
    size_t position;
} json_cursor;

typedef struct {
    size_t start;
    size_t end;
} json_span;

static void skip_space(json_cursor *cursor)
{
    while (cursor->position < cursor->length &&
           hf_is_space((unsigned char)cursor->text[cursor->position]))
        cursor->position++;
}

static int parse_string_end(json_cursor *cursor, size_t *end)
{
    size_t i;
    if (cursor->position >= cursor->length || cursor->text[cursor->position] != '"')
        return -1;
    i = cursor->position + 1;
    while (i < cursor->length) {
        unsigned char c = (unsigned char)cursor->text[i++];
        if (c == '"') {
            *end = i;
            cursor->position = i;
            return 0;
        }
        if (c < 0x20)
            return -1;
        if (c == '\\') {
            if (i >= cursor->length)
                return -1;
            c = (unsigned char)cursor->text[i++];
            if (c == 'u') {
                for (int j = 0; j < 4; j++) {
                    if (i >= cursor->length || !hf_is_xdigit((unsigned char)cursor->text[i++]))
                        return -1;
                }
            } else if (c != '"' && c != '\\' && c != '/' && c != 'b' &&
                       c != 'f' && c != 'n' && c != 'r' && c != 't') {
                return -1;
            }
        }
    }
    return -1;
}

static int skip_value(json_cursor *cursor, unsigned depth, json_span *span)
{
    size_t string_end, number_start;
    char opening;
    if (depth > 64)
        return -1;
    skip_space(cursor);
    if (cursor->position >= cursor->length)
        return -1;
    span->start = cursor->position;
    opening = cursor->text[cursor->position];
    if (opening == '"') {
        if (parse_string_end(cursor, &string_end) != 0)
            return -1;
        span->end = string_end;
        return 0;
    }
    if (opening == '{' || opening == '[') {
        char closing = opening == '{' ? '}' : ']';
        cursor->position++;
        skip_space(cursor);
        if (cursor->position < cursor->length && cursor->text[cursor->position] == closing) {
            cursor->position++;
            span->end = cursor->position;
            return 0;
        }
        for (;;) {
            json_span child;
            if (opening == '{') {
                if (parse_string_end(cursor, &string_end) != 0)
                    return -1;
                skip_space(cursor);
                if (cursor->position >= cursor->length || cursor->text[cursor->position++] != ':')
                    return -1;
            }
            if (skip_value(cursor, depth + 1, &child) != 0)
                return -1;
            skip_space(cursor);
            if (cursor->position >= cursor->length)
                return -1;
            if (cursor->text[cursor->position] == closing) {
                cursor->position++;
                span->end = cursor->position;
                return 0;
            }
            if (cursor->text[cursor->position++] != ',')
                return -1;
            skip_space(cursor);
        }
    }
    number_start = cursor->position;
    while (cursor->position < cursor->length &&
           cursor->text[cursor->position] != ',' &&
           cursor->text[cursor->position] != '}' &&
           cursor->text[cursor->position] != ']' &&
           !hf_is_space((unsigned char)cursor->text[cursor->position]))
        cursor->position++;
    if (cursor->position == span->start)
        return -1;
    {
        size_t length = cursor->position - number_start;
        const char *token = cursor->text + number_start;
        if (!((length == 4 && memcmp(token, "true", 4) == 0) ||
              (length == 5 && memcmp(token, "false", 5) == 0) ||
              (length == 4 && memcmp(token, "null", 4) == 0))) {
            size_t i = 0;
            if (i < length && token[i] == '-') i++;
            if (i >= length) return -1;
            if (token[i] == '0') {
                i++;
                if (i < length && hf_is_digit((unsigned char)token[i])) return -1;
            } else {
                if (token[i] < '1' || token[i] > '9') return -1;
                while (i < length && hf_is_digit((unsigned char)token[i])) i++;
            }
            if (i < length && token[i] == '.') {
                i++;
                if (i >= length || !hf_is_digit((unsigned char)token[i])) return -1;
                while (i < length && hf_is_digit((unsigned char)token[i])) i++;
            }
            if (i < length && (token[i] == 'e' || token[i] == 'E')) {
                i++;
                if (i < length && (token[i] == '+' || token[i] == '-')) i++;
                if (i >= length || !hf_is_digit((unsigned char)token[i])) return -1;
                while (i < length && hf_is_digit((unsigned char)token[i])) i++;
            }
            if (i != length) return -1;
        }
    }
    span->end = cursor->position;
    return 0;
}

static int decode_ascii_string(const char *text, json_span span, char *out, size_t capacity)
{
    size_t used = 0;
    if (span.end - span.start < 2 || text[span.start] != '"' ||
        text[span.end - 1] != '"')
        return -1;
    for (size_t i = span.start + 1; i + 1 < span.end; i++) {
        unsigned char c = (unsigned char)text[i];
        if (c == '\\') {
            c = (unsigned char)text[++i];
            if (c == 'u') {
                unsigned value = 0;
                for (int j = 0; j < 4; j++) {
                    unsigned char h = (unsigned char)text[++i];
                    value = value * 16U + (unsigned)(hf_is_digit(h) ? h - '0' :
                             (hf_to_lower(h) - 'a' + 10));
                }
                if (value > 0x7f)
                    return -1;
                c = (unsigned char)value;
            } else {
                switch (c) {
                case '"': case '\\': case '/': break;
                case 'b': c = '\b'; break;
                case 'f': c = '\f'; break;
                case 'n': c = '\n'; break;
                case 'r': c = '\r'; break;
                case 't': c = '\t'; break;
                default: return -1;
                }
            }
        }
        if (c < 0x20 || c > 0x7e || used + 1 >= capacity)
            return -1;
        out[used++] = (char)c;
    }
    out[used] = '\0';
    return 0;
}

static int object_member(const char *text, size_t length, json_span object,
                         const char *wanted, json_span *value)
{
    json_cursor cursor = { text, length, object.start + 1 };
    json_span selected;
    int found = 0;
    if (object.end <= object.start + 1 || text[object.start] != '{')
        return 0;
    while (cursor.position < object.end - 1) {
        size_t key_end;
        json_span key_span, value_span;
        char key[128];
        int matches;
        skip_space(&cursor);
        key_span.start = cursor.position;
        if (parse_string_end(&cursor, &key_end) != 0)
            return -1;
        key_span.end = key_end;
        matches = decode_ascii_string(text, key_span, key, sizeof(key)) == 0 &&
                  strcmp(key, wanted) == 0;
        skip_space(&cursor);
        if (cursor.position >= object.end || text[cursor.position++] != ':')
            return -1;
        if (skip_value(&cursor, 1, &value_span) != 0 || value_span.end > object.end)
            return -1;
        if (matches) {
            if (found)
                return -1;
            selected = value_span;
            found = 1;
        }
        skip_space(&cursor);
        if (cursor.position < object.end && text[cursor.position] == ',')
            cursor.position++;
        else
            break;
    }
    if (found)
        *value = selected;
    return found;
}

static int append_text(char *out, size_t capacity, size_t *used, const char *text, size_t length)
{
    if (length >= capacity - *used) {
        errno = ENOSPC;
        return -1;
    }
    memcpy(out + *used, text, length);
    *used += length;
    out[*used] = '\0';
    return 0;
}

static int append_json_string(char *out, size_t capacity, size_t *used, const char *text)
{
    if (append_text(out, capacity, used, "\"", 1) != 0)
        return -1;
    for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
        char escaped[7];
        size_t length = 1;
        if (*p == '"' || *p == '\\') {
            escaped[0] = '\\';
            escaped[1] = (char)*p;
            length = 2;
        } else if (*p < 0x20) {
            snprintf(escaped, sizeof(escaped), "\\u%04x", *p);
            length = 6;
        } else {
            escaped[0] = (char)*p;
        }
        if (append_text(out, capacity, used, escaped, length) != 0)
            return -1;
    }
    return append_text(out, capacity, used, "\"", 1);
}

int hf_app_id_valid(const char *appid)
{
    size_t length;
    if (!appid || !(length = strlen(appid)) || length > 64 ||
        strcmp(appid, ".") == 0 || strcmp(appid, "..") == 0)
        return 0;
    for (size_t i = 0; i < length; i++) {
        unsigned char c = (unsigned char)appid[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9')) &&
            c != '_' && c != '-' && c != '.')
            return 0;
    }
    return 1;
}

int hf_app_manifest_supports_uninstall(const char *manifest, size_t length)
{
    json_cursor cursor = { manifest, length, 0 };
    json_span root, props, allowed;
    if (!manifest || skip_value(&cursor, 0, &root) != 0)
        return 0;
    skip_space(&cursor);
    if (cursor.position != cursor.length || manifest[root.start] != '{')
        return 0;
    if (object_member(manifest, length, root, "props", &props) != 1 ||
        manifest[props.start] != '{' ||
        object_member(manifest, length, props, "supportUnInstall", &allowed) != 1)
        return 0;
    return allowed.end - allowed.start == 4 &&
           memcmp(manifest + allowed.start, "true", 4) == 0;
}

static int raw_string_member(const char *text, size_t length, json_span object,
                             const char *key, json_span *value)
{
    int found = object_member(text, length, object, key, value);
    if (found <= 0)
        return found;
    return text[value->start] == '"' ? 1 : -1;
}

static int app_manifest_allowed(const char *appid, const char *install_path)
{
    char expected_a[PATH_MAX], expected_b[PATH_MAX];
    const char *slot = NULL;
    int package_fd = -1, app_fd = -1, slot_fd = -1, manifest_fd = -1;
    char *contents = NULL;
    struct stat st;
    ssize_t amount;
    int allowed = 0;
    if (!hf_app_id_valid(appid))
        return 0;
    if (snprintf(expected_a, sizeof(expected_a), "%s/%s/a/", HF_APP_PACKAGE_ROOT, appid) >=
            (int)sizeof(expected_a) ||
        snprintf(expected_b, sizeof(expected_b), "%s/%s/b/", HF_APP_PACKAGE_ROOT, appid) >=
            (int)sizeof(expected_b))
        return 0;
    if (strcmp(install_path, expected_a) == 0) slot = "a";
    else if (strcmp(install_path, expected_b) == 0) slot = "b";
    else return 0;

    package_fd = open(HF_APP_PACKAGE_ROOT, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (package_fd < 0) goto done;
    app_fd = openat(package_fd, appid, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (app_fd < 0) goto done;
    slot_fd = openat(app_fd, slot, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (slot_fd < 0) goto done;
    manifest_fd = openat(slot_fd, "manifest.json", O_RDONLY | O_NOFOLLOW);
    if (manifest_fd < 0 || fstat(manifest_fd, &st) != 0 || !S_ISREG(st.st_mode) ||
        st.st_size < 0 || (size_t)st.st_size > HF_APP_MANIFEST_MAX)
        goto done;
    contents = malloc((size_t)st.st_size + 1);
    if (!contents) goto done;
    {
        size_t used = 0;
        while (used < (size_t)st.st_size) {
            amount = read(manifest_fd, contents + used, (size_t)st.st_size - used);
            if (amount < 0 && errno == EINTR)
                continue;
            if (amount <= 0)
                break;
            used += (size_t)amount;
        }
        if (used == (size_t)st.st_size) {
            contents[used] = '\0';
            allowed = hf_app_manifest_supports_uninstall(contents, used);
        }
    }
done:
    free(contents);
    if (manifest_fd >= 0) close(manifest_fd);
    if (slot_fd >= 0) close(slot_fd);
    if (app_fd >= 0) close(app_fd);
    if (package_fd >= 0) close(package_fd);
    return allowed;
}

static int parse_registry(const char *registry, size_t length, char *json, size_t capacity,
                          const char *only_appid, int *allowed_out)
{
    json_cursor cursor = { registry, length, 0 };
    json_span root, packages;
    size_t used = 0;
    int first = 1;
    if (!registry || (!only_appid && (!json || !capacity)) ||
        skip_value(&cursor, 0, &root) != 0)
        return -1;
    skip_space(&cursor);
    if (cursor.position != cursor.length || registry[root.start] != '{' ||
        object_member(registry, length, root, "packages", &packages) != 1 ||
        registry[packages.start] != '[') {
        errno = EINVAL;
        return -1;
    }
    if (!only_appid)
        json[0] = '\0';
    if (only_appid) {
        json_cursor array = { registry, length, packages.start + 1 };
        while (array.position < packages.end - 1) {
            json_span record, id_span, install_span;
            char appid[65], install_path[PATH_MAX];
            int id_found, path_found;
            skip_space(&array);
            if (array.position < packages.end && registry[array.position] == ']')
                break;
            if (skip_value(&array, 1, &record) != 0 || registry[record.start] != '{')
                return -1;
            id_found = raw_string_member(registry, length, record, "appid", &id_span);
            path_found = raw_string_member(registry, length, record, "installPath", &install_span);
            if (id_found == 1 && decode_ascii_string(registry, id_span, appid, sizeof(appid)) == 0 &&
                strcmp(appid, only_appid) == 0) {
                if (path_found == 1 &&
                    decode_ascii_string(registry, install_span, install_path, sizeof(install_path)) == 0)
                    *allowed_out = app_manifest_allowed(appid, install_path);
                else
                    *allowed_out = 0;
                return 1;
            }
            skip_space(&array);
            if (array.position < packages.end && registry[array.position] == ',')
                array.position++;
        }
        return 0;
    }
    if (append_text(json, capacity, &used, "{\"ok\":true,\"apps\":[", 19) != 0)
        return -1;
    json_cursor array = { registry, length, packages.start + 1 };
    while (array.position < packages.end - 1) {
        json_span record, id_span, name_span, version_span, path_span;
        char appid[65], install_path[PATH_MAX];
        int id_found, name_found, version_found, path_found, uninstall = 0;
        skip_space(&array);
        if (array.position < packages.end && registry[array.position] == ']')
            break;
        if (skip_value(&array, 1, &record) != 0 || registry[record.start] != '{')
            return -1;
        id_found = raw_string_member(registry, length, record, "appid", &id_span);
        name_found = raw_string_member(registry, length, record, "name", &name_span);
        version_found = raw_string_member(registry, length, record, "version", &version_span);
        path_found = raw_string_member(registry, length, record, "installPath", &path_span);
        if (id_found == 1 && decode_ascii_string(registry, id_span, appid, sizeof(appid)) == 0 &&
            hf_app_id_valid(appid)) {
            if (path_found == 1 &&
                decode_ascii_string(registry, path_span, install_path, sizeof(install_path)) == 0)
                uninstall = app_manifest_allowed(appid, install_path);
            if (!first && append_text(json, capacity, &used, ",", 1) != 0)
                return -1;
            if (append_text(json, capacity, &used, "{\"appid\":", 9) != 0 ||
                append_text(json, capacity, &used, registry + id_span.start,
                            id_span.end - id_span.start) != 0 ||
                append_text(json, capacity, &used, ",\"name\":", 8) != 0)
                return -1;
            if (name_found == 1) {
                if (append_text(json, capacity, &used, registry + name_span.start,
                                name_span.end - name_span.start) != 0)
                    return -1;
            } else if (append_json_string(json, capacity, &used, appid) != 0) {
                return -1;
            }
            if (append_text(json, capacity, &used, ",\"version\":", 11) != 0)
                return -1;
            if (version_found == 1) {
                if (append_text(json, capacity, &used, registry + version_span.start,
                                version_span.end - version_span.start) != 0)
                    return -1;
            } else if (append_text(json, capacity, &used, "\"\"", 2) != 0) {
                return -1;
            }
            {
                const char *permission = uninstall
                    ? ",\"uninstallAllowed\":true}"
                    : ",\"uninstallAllowed\":false}";
                if (append_text(json, capacity, &used, permission, strlen(permission)) != 0)
                    return -1;
            }
            first = 0;
        }
        skip_space(&array);
        if (array.position < packages.end && registry[array.position] == ',')
            array.position++;
    }
    return append_text(json, capacity, &used, "]}", 2);
}

int hf_app_registry_parse(const char *registry, size_t length, char *json, size_t capacity)
{
    return parse_registry(registry, length, json, capacity, NULL, NULL);
}

static int read_regular_file(const char *path, size_t max_size, char **contents, size_t *length)
{
    int fd = open(path, O_RDONLY | O_NOFOLLOW);
    struct stat st;
    char *buffer;
    size_t used = 0;
    if (fd < 0)
        return -1;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0 ||
        (size_t)st.st_size > max_size) {
        close(fd);
        errno = EFBIG;
        return -1;
    }
    buffer = malloc((size_t)st.st_size + 1);
    if (!buffer) {
        close(fd);
        return -1;
    }
    while (used < (size_t)st.st_size) {
        ssize_t n = read(fd, buffer + used, (size_t)st.st_size - used);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            free(buffer);
            close(fd);
            errno = EIO;
            return -1;
        }
        used += (size_t)n;
    }
    close(fd);
    buffer[used] = '\0';
    *contents = buffer;
    *length = used;
    return 0;
}

/*
 * Some E7Pro firmware builds do not keep packages.json at the expected
 * location. In that case enumerate the installed package directories
 * themselves. Package layout: <root>/<appid>/{a,b}/manifest.json.
 */
static int scan_package_directories(char *json, size_t capacity)
{
    DIR *root = opendir(HF_APP_PACKAGE_ROOT);
    struct dirent *entry;
    size_t used = 0;
    int first = 1;
    if (!root)
        return -1;
    json[0] = '\0';
    if (append_text(json, capacity, &used, "{\"ok\":true,\"apps\":[", 19) != 0) {
        closedir(root);
        return -1;
    }
    while ((entry = readdir(root)) != NULL) {
        char app_dir[PATH_MAX], manifest_path[PATH_MAX], appid[65];
        char *manifest = NULL;
        size_t manifest_length = 0;
        json_cursor cursor;
        json_span object, name_span, version_span;
        int name_found, version_found, found = 0;
        struct stat st;
        if (!hf_app_id_valid(entry->d_name))
            continue;
        if (snprintf(app_dir, sizeof(app_dir), "%s/%s", HF_APP_PACKAGE_ROOT,
                     entry->d_name) >= (int)sizeof(app_dir) ||
            lstat(app_dir, &st) != 0 || !S_ISDIR(st.st_mode))
            continue;
        for (int slot = 0; slot < 2; slot++) {
            const char *slot_name = slot == 0 ? "a" : "b";
            if (snprintf(manifest_path, sizeof(manifest_path), "%s/%s/manifest.json",
                         app_dir, slot_name) >= (int)sizeof(manifest_path))
                continue;
            if (read_regular_file(manifest_path, HF_APP_MANIFEST_MAX,
                                  &manifest, &manifest_length) == 0) {
                found = 1;
                break;
            }
        }
        if (!found)
            continue;
        cursor.text = manifest;
        cursor.length = manifest_length;
        cursor.position = 0;
        if (skip_value(&cursor, 0, &object) != 0 ||
            manifest[object.start] != '{') {
            free(manifest);
            continue;
        }
        skip_space(&cursor);
        if (cursor.position != cursor.length) {
            free(manifest);
            continue;
        }
        name_found = object_member(manifest, manifest_length, object, "name", &name_span);
        version_found = object_member(manifest, manifest_length, object, "version", &version_span);
        if (name_found < 0 || (name_found == 1 && manifest[name_span.start] != '"') ||
            version_found < 0 || (version_found == 1 && manifest[version_span.start] != '"')) {
            free(manifest);
            continue;
        }
        if (!first && append_text(json, capacity, &used, ",", 1) != 0) {
            free(manifest);
            closedir(root);
            return -1;
        }
        if (append_text(json, capacity, &used, "{\"appid\":", 9) != 0 ||
            append_json_string(json, capacity, &used, entry->d_name) != 0 ||
            append_text(json, capacity, &used, ",\"name\":", 8) != 0) {
            free(manifest);
            closedir(root);
            return -1;
        }
        if (name_found == 1) {
            if (append_text(json, capacity, &used, manifest + name_span.start,
                            name_span.end - name_span.start) != 0) {
                free(manifest);
                closedir(root);
                return -1;
            }
        } else if (append_json_string(json, capacity, &used, entry->d_name) != 0) {
            free(manifest);
            closedir(root);
            return -1;
        }
        if (append_text(json, capacity, &used, ",\"version\":", 11) != 0) {
            free(manifest);
            closedir(root);
            return -1;
        }
        if (version_found == 1) {
            if (append_text(json, capacity, &used, manifest + version_span.start,
                            version_span.end - version_span.start) != 0) {
                free(manifest);
                closedir(root);
                return -1;
            }
        } else if (append_text(json, capacity, &used, "\"\"", 2) != 0) {
            free(manifest);
            closedir(root);
            return -1;
        }
        if (append_text(json, capacity, &used, ",\"uninstallAllowed\":false}", sizeof(",\"uninstallAllowed\":false}") - 1) != 0) {
            free(manifest);
            closedir(root);
            return -1;
        }
        first = 0;
        free(manifest);
    }
    closedir(root);
    return append_text(json, capacity, &used, "]}", 2);
}

int hf_apps_list_json(char *json, size_t capacity)
{
    char *registry;
    size_t length;
    int result;
    if (read_regular_file(HF_APP_REGISTRY, HF_APP_REGISTRY_MAX, &registry, &length) != 0)
        return scan_package_directories(json, capacity);
    result = hf_app_registry_parse(registry, length, json, capacity);
    free(registry);
    if (result != 0)
        return scan_package_directories(json, capacity);
    return 0;
}

int hf_app_installed(const char *appid)
{
    char *registry;
    size_t length;
    int allowed = 0;
    int result;
    if (!hf_app_id_valid(appid) ||
        read_regular_file(HF_APP_REGISTRY, HF_APP_REGISTRY_MAX, &registry, &length) != 0)
        return 0;
    result = parse_registry(registry, length, NULL, 0, appid, &allowed);
    free(registry);
    return result == 1;
}

int hf_app_uninstall_allowed(const char *appid)
{
    char *registry;
    size_t length;
    int allowed = 0;
    int result;
    if (!hf_app_id_valid(appid) ||
        read_regular_file(HF_APP_REGISTRY, HF_APP_REGISTRY_MAX, &registry, &length) != 0)
        return 0;
    result = parse_registry(registry, length, NULL, 0, appid, &allowed);
    free(registry);
    return result == 1 && allowed;
}

int hf_app_exec(int action, const char *appid)
{
    char *const start_argv[] = { (char *)"miniapp_cli", (char *)"start",
                                 (char *)appid, NULL };
    char *const uninstall_argv[] = { (char *)"miniapp_cli", (char *)"uninstall",
                                     (char *)appid, NULL };
    if (!hf_app_id_valid(appid) ||
        (action != HF_APP_START && action != HF_APP_UNINSTALL)) {
        errno = EINVAL;
        return -1;
    }
    if (action == HF_APP_START && !hf_app_installed(appid)) {
        errno = ENOENT;
        return -1;
    }
    if (action == HF_APP_UNINSTALL && !hf_app_uninstall_allowed(appid)) {
        errno = EPERM;
        return -1;
    }
    execvp("miniapp_cli", action == HF_APP_START ? start_argv : uninstall_argv);
    return -1;
}

int hf_app_spawn(int action, const char *appid)
{
    int pipefd[2];
    pid_t first, waited;
    int child_errno = 0, status = 0;
    ssize_t amount;
    if (!hf_app_id_valid(appid) ||
        (action != HF_APP_START && action != HF_APP_UNINSTALL)) {
        errno = EINVAL;
        return -1;
    }
    if (action == HF_APP_START && !hf_app_installed(appid)) {
        errno = ENOENT;
        return -1;
    }
    if (action == HF_APP_UNINSTALL && !hf_app_uninstall_allowed(appid)) {
        errno = EPERM;
        return -1;
    }
    if (pipe(pipefd) != 0)
        return -1;
    if (fcntl(pipefd[1], F_SETFD, FD_CLOEXEC) != 0) {
        int saved = errno;
        close(pipefd[0]);
        close(pipefd[1]);
        errno = saved;
        return -1;
    }
    first = fork();
    if (first < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }
    if (first == 0) {
        pid_t second;
        close(pipefd[0]);
        if (setsid() < 0) {
            child_errno = errno;
            (void)write(pipefd[1], &child_errno, sizeof(child_errno));
            _exit(126);
        }
        second = fork();
        if (second < 0) {
            child_errno = errno;
            (void)write(pipefd[1], &child_errno, sizeof(child_errno));
            _exit(126);
        }
        if (second > 0)
            _exit(0);
        (void)freopen("/userdisk/HyperFile/install.log", "a", stdout);
        (void)dup2(STDOUT_FILENO, STDERR_FILENO);
        (void)hf_app_exec(action, appid);
        child_errno = errno;
        (void)write(pipefd[1], &child_errno, sizeof(child_errno));
        _exit(127);
    }
    close(pipefd[1]);
    do {
        waited = waitpid(first, &status, 0);
    } while (waited < 0 && errno == EINTR);
    do {
        amount = read(pipefd[0], &child_errno, sizeof(child_errno));
    } while (amount < 0 && errno == EINTR);
    close(pipefd[0]);
    if (waited < 0)
        return -1;
    if (amount < 0)
        return -1;
    if (amount > 0) {
        errno = child_errno;
        return -1;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        errno = EIO;
        return -1;
    }
    return 0;
}
