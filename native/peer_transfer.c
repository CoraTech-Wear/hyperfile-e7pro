/*
 * HyperFile peer-to-peer transfers. See peer_transfer.h for the protocol.
 *
 * Security posture:
 *   - Peer addresses must be dotted-quad IPv4; hostnames are rejected so a
 *     spoofed beacon cannot redirect transfers to another network.
 *   - The access code is never echoed into any returned payload.
 *   - Remote paths are percent-encoded on the wire; inbound listings must be
 *     balanced JSON before they reach the UI.
 *   - Downloads land in the shared root under a collision-free name, so a peer
 *     can never overwrite a file the user already has.
 *   - Uploads may only read files already inside the shared root.
 *
 * SPDX-License-Identifier: AGPL-3.0
 */
#define _GNU_SOURCE
#include "peer_transfer.h"
#include "file_manager.h"
#include "hf_ascii.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define HF_PEER_JOB_LIMIT 12
#define HF_PEER_MESSAGE 160
#define HF_PEER_SESSION 65
#define HF_PEER_SESSION_TTL 25200 /* peer cookie lives 8h; refresh earlier */
#define HF_PEER_SESSION_SLOTS 8
#define HF_PEER_CONNECT_MS 4000
#define HF_PEER_IO_TIMEOUT_SEC 8
#define HF_PEER_HEAD_CAPACITY 16384
#define HF_PEER_REQUEST_CAPACITY 4096
#define HF_PEER_LISTING_MAX (192 * 1024)
#define HF_PEER_CHUNK 32768

enum peer_job_kind { JOB_BROWSE, JOB_DOWNLOAD, JOB_UPLOAD };
enum peer_job_status { ST_QUEUED, ST_RUNNING, ST_DONE, ST_FAILED, ST_CANCELED };

typedef struct {
    int used;
    char id[HF_PEER_ID];
    enum peer_job_kind kind;
    volatile enum peer_job_status status;
    volatile int cancel;
    char ip[HF_PEER_IP];
    int port;
    char code[40];
    char path[HF_PEER_PATH];
    char message[HF_PEER_MESSAGE];
    long long total;
    long long done;
    time_t created;
} peer_job_t;

typedef struct {
    int used;
    char key[HF_PEER_IP + 8];
    char session[HF_PEER_SESSION];
    time_t expiry;
} peer_session_t;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t g_worker;
static int g_worker_started;
static volatile int g_stop;
static peer_job_t g_jobs[HF_PEER_JOB_LIMIT];
static unsigned g_job_counter = 1;
static peer_session_t g_sessions[HF_PEER_SESSION_SLOTS];
static char g_root[PATH_MAX];

/* Latest browse result, rendered by hf_peer_listing_json(). */
static enum peer_job_status g_browse_state = ST_QUEUED;
static char g_browse_message[HF_PEER_MESSAGE];
static char *g_browse_listing;

/* ---------------- address and text helpers ---------------- */

static int valid_ipv4(const char *ip)
{
    struct in_addr addr;
    return ip && inet_pton(AF_INET, ip, &addr) == 1;
}

static void encode_component(const char *in, int keep_slash, char *out, size_t capacity)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t used = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p; ++p) {
        int keep = (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
                   (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' ||
                   *p == '.' || *p == '~' || (keep_slash && *p == '/');
        if (keep) {
            if (used + 1 >= capacity) break;
            out[used++] = (char)*p;
        } else {
            if (used + 3 >= capacity) break;
            out[used++] = '%';
            out[used++] = hex[*p >> 4];
            out[used++] = hex[*p & 15];
        }
    }
    out[used] = '\0';
}

static int json_escape(const char *in, char *out, size_t capacity)
{
    size_t used = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p; ++p) {
        char encoded[8];
        const char *piece;
        size_t piece_length;
        if (*p == '"' || *p == '\\') {
            encoded[0] = '\\'; encoded[1] = (char)*p; encoded[2] = '\0';
            piece = encoded; piece_length = 2;
        } else if (*p < 0x20 || *p == 0x7f) {
            unsigned high = (*p >> 4) & 0xF, low = *p & 0xF;
            encoded[0] = '\\'; encoded[1] = 'u'; encoded[2] = '0'; encoded[3] = '0';
            encoded[4] = (char)(high < 10 ? '0' + high : 'a' + high - 10);
            encoded[5] = (char)(low < 10 ? '0' + low : 'a' + low - 10);
            encoded[6] = '\0';
            piece = encoded; piece_length = 6;
        } else {
            encoded[0] = (char)*p; encoded[1] = '\0';
            piece = encoded; piece_length = 1;
        }
        if (used + piece_length + 1 >= capacity) return -1;
        memcpy(out + used, piece, piece_length);
        used += piece_length;
    }
    out[used] = '\0';
    return 0;
}

/* Accept only a single balanced JSON object/array, nothing after it. */
static int json_shape_ok(const char *text)
{
    int depth = 0, in_string = 0, escaped = 0;
    char first = text[0];
    if (first != '{' && first != '[') return 0;
    for (const char *p = text; *p; ++p) {
        char c = *p;
        if (in_string) {
            if (escaped) escaped = 0;
            else if (c == '\\') escaped = 1;
            else if (c == '"') in_string = 0;
            else if ((unsigned char)c < 0x20) return 0;
            continue;
        }
        if (c == '"') { in_string = 1; continue; }
        if (c == '{' || c == '[') { depth++; continue; }
        if (c == '}' || c == ']') {
            depth--;
            if (depth < 0) return 0;
            if (depth == 0) {
                for (const char *q = p + 1; *q; ++q)
                    if (!hf_is_space((unsigned char)*q)) return 0;
                return !in_string;
            }
            continue;
        }
        if (c == ',' || c == ':' || hf_is_space((unsigned char)c) ||
            hf_is_digit((unsigned char)c) || hf_is_xdigit((unsigned char)c) ||
            c == '-' || c == '+' || c == '.' ||
            (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'))
            continue;
        return 0;
    }
    return 0;
}

/* ---------------- HTTP client primitives ---------------- */

static int peer_connect_to(const char *ip, int port)
{
    struct sockaddr_in addr;
    struct timeval timeout = { HF_PEER_IO_TIMEOUT_SEC, 0 };
    struct pollfd pfd;
    int fd, flags, saved, polled, one = 1;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)port);
    if (inet_pton(AF_INET, ip, &addr.sin_addr) != 1) { errno = EINVAL; return -1; }

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) != 0) {
        saved = errno; close(fd); errno = saved; return -1;
    }
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        if (errno != EINPROGRESS && errno != EAGAIN) {
            saved = errno; close(fd); errno = saved; return -1;
        }
        pfd.fd = fd; pfd.events = POLLOUT; pfd.revents = 0;
        do { polled = poll(&pfd, 1, HF_PEER_CONNECT_MS); } while (polled < 0 && errno == EINTR);
        if (polled <= 0) { saved = polled == 0 ? ETIMEDOUT : errno; close(fd); errno = saved; return -1; }
        {
            int so_error = 0;
            socklen_t length = sizeof(so_error);
            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_error, &length) != 0) {
                saved = errno; close(fd); errno = saved; return -1;
            }
            if (so_error) { close(fd); errno = so_error; return -1; }
        }
    }
    if (fcntl(fd, F_SETFL, flags) != 0) {
        saved = errno; close(fd); errno = saved; return -1;
    }
    /* A stalled peer must not delay cancellation by more than one chunk. */
    (void)setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    (void)setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    return fd;
}

static int send_all(int fd, const char *data, size_t length)
{
    size_t sent = 0;
    while (sent < length) {
        ssize_t n = send(fd, data + sent, length - sent, 0
#ifdef MSG_NOSIGNAL
                         | MSG_NOSIGNAL
#endif
                         );
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        sent += (size_t)n;
    }
    return 0;
}

static int write_all_fd(int fd, const char *data, size_t length)
{
    size_t written = 0;
    while (written < length) {
        ssize_t n = write(fd, data + written, length - written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        written += (size_t)n;
    }
    return 0;
}

/* Read until the end of the header block. Returns header length including the
 * blank line, or -1. *total receives how many bytes were read in total. */
static int read_head(int fd, char *buf, size_t capacity, size_t *total)
{
    size_t used = 0;
    *total = 0;
    while (used + 1 < capacity) {
        ssize_t n = recv(fd, buf + used, capacity - 1 - used, 0);
        if (n <= 0) return -1;
        used += (size_t)n;
        buf[used] = '\0';
        {
            char *end = strstr(buf, "\r\n\r\n");
            if (end) {
                *total = used;
                return (int)(end - buf) + 4;
            }
        }
    }
    return -1;
}

static int status_code(const char *head)
{
    if (strncmp(head, "HTTP/1.1 ", 9) != 0 && strncmp(head, "HTTP/1.0 ", 9) != 0)
        return -1;
    if (!hf_is_digit((unsigned char)head[9]) || !hf_is_digit((unsigned char)head[10]) ||
        !hf_is_digit((unsigned char)head[11]))
        return -1;
    return (head[9] - '0') * 100 + (head[10] - '0') * 10 + (head[11] - '0');
}

/* Case-insensitive header lookup without ctype tables. */
static int header_value(const char *head, const char *name, char *out, size_t capacity)
{
    size_t name_length = strlen(name);
    const char *p = head;
    out[0] = '\0';
    while (*p) {
        const char *line_end = strstr(p, "\r\n");
        size_t line_length = line_end ? (size_t)(line_end - p) : strlen(p);
        size_t i;
        int matches = line_length > name_length && p[name_length] == ':';
        for (i = 0; matches && i < name_length; ++i) {
            if (hf_to_lower((unsigned char)p[i]) != hf_to_lower((unsigned char)name[i]))
                matches = 0;
        }
        if (matches) {
            const char *value = p + name_length + 1;
            size_t value_length = line_length - name_length - 1;
            size_t skip = 0;
            while (skip < value_length && hf_is_space((unsigned char)value[skip])) skip++;
            while (value_length > skip && hf_is_space((unsigned char)value[value_length - 1]))
                value_length--;
            value_length -= skip;
            if (value_length >= capacity) value_length = capacity - 1;
            memcpy(out, value + skip, value_length);
            out[value_length] = '\0';
            return 1;
        }
        if (!line_end) break;
        p = line_end + 2;
    }
    return 0;
}

/* ---------------- session cache ---------------- */

static int session_key(const char *ip, int port, char *out, size_t capacity)
{
    int n = snprintf(out, capacity, "%s:%d", ip, port);
    return n > 0 && (size_t)n < capacity ? 0 : -1;
}

static int session_get(const char *ip, int port, char *out, size_t capacity)
{
    char key[HF_PEER_IP + 8];
    size_t i;
    time_t now = time(NULL);
    if (session_key(ip, port, key, sizeof(key)) != 0) return 0;
    pthread_mutex_lock(&g_lock);
    for (i = 0; i < HF_PEER_SESSION_SLOTS; ++i) {
        peer_session_t *slot = &g_sessions[i];
        if (slot->used && strcmp(slot->key, key) == 0 && slot->expiry > now) {
            snprintf(out, capacity, "%s", slot->session);
            pthread_mutex_unlock(&g_lock);
            return 1;
        }
    }
    pthread_mutex_unlock(&g_lock);
    return 0;
}

static void session_put(const char *ip, int port, const char *session)
{
    char key[HF_PEER_IP + 8];
    size_t i, slot = 0;
    time_t now = time(NULL);
    if (session_key(ip, port, key, sizeof(key)) != 0) return;
    pthread_mutex_lock(&g_lock);
    for (i = 0; i < HF_PEER_SESSION_SLOTS; ++i) {
        peer_session_t *candidate = &g_sessions[i];
        if (candidate->used && strcmp(candidate->key, key) == 0) { slot = i; break; }
        if (!candidate->used) slot = i;
        else if (candidate->expiry < g_sessions[slot].expiry) slot = i;
    }
    snprintf(g_sessions[slot].key, sizeof(g_sessions[slot].key), "%s", key);
    snprintf(g_sessions[slot].session, sizeof(g_sessions[slot].session), "%.64s", session);
    g_sessions[slot].expiry = now + HF_PEER_SESSION_TTL;
    g_sessions[slot].used = 1;
    pthread_mutex_unlock(&g_lock);
}

static void session_forget(const char *ip, int port)
{
    char key[HF_PEER_IP + 8];
    size_t i;
    if (session_key(ip, port, key, sizeof(key)) != 0) return;
    pthread_mutex_lock(&g_lock);
    for (i = 0; i < HF_PEER_SESSION_SLOTS; ++i)
        if (g_sessions[i].used && strcmp(g_sessions[i].key, key) == 0)
            memset(&g_sessions[i], 0, sizeof(g_sessions[i]));
    pthread_mutex_unlock(&g_lock);
}

/* Exchange the peer access code for a session cookie. 0 on success. */
static int peer_login(const char *ip, int port, const char *code,
                      char *session, size_t capacity)
{
    char request[HF_PEER_REQUEST_CAPACITY];
    char head[HF_PEER_HEAD_CAPACITY];
    char cookie[512];
    char value[HF_PEER_SESSION];
    size_t total, length, i;
    int fd, header_length, status;
    const char *start;

    if (!code || !code[0] || strlen(code) > 32) { errno = EINVAL; return -1; }
    length = (size_t)snprintf(request, sizeof(request),
        "POST /api/auth/login HTTP/1.1\r\n"
        "Host: %s:%d\r\n"
        "X-HyperFile-Code: %s\r\n"
        "Content-Length: 0\r\n"
        "Connection: close\r\n\r\n", ip, port, code);
    if (length >= sizeof(request)) { errno = ENAMETOOLONG; return -1; }

    fd = peer_connect_to(ip, port);
    if (fd < 0) return -1;
    if (send_all(fd, request, length) != 0) { close(fd); return -1; }
    header_length = read_head(fd, head, sizeof(head), &total);
    close(fd);
    if (header_length <= 0) { errno = EPROTO; return -1; }

    status = status_code(head);
    if (status == 401 || status == 429) { errno = EACCES; return -1; }
    if (status != 200) { errno = EPROTO; return -1; }
    if (!header_value(head, "Set-Cookie", cookie, sizeof(cookie))) { errno = EPROTO; return -1; }

    start = strstr(cookie, "HFSESSION=");
    if (!start) { errno = EPROTO; return -1; }
    start += 10;
    for (i = 0; i < HF_PEER_SESSION - 1 && start[i] && start[i] != ';' && start[i] != ' '; ++i)
        value[i] = start[i];
    value[i] = '\0';
    if (i != 64) { errno = EPROTO; return -1; }
    for (i = 0; i < 64; ++i)
        if (!hf_is_xdigit((unsigned char)value[i])) { errno = EPROTO; return -1; }

    snprintf(session, capacity, "%s", value);
    session_put(ip, port, value);
    return 0;
}

static int ensure_session(const char *ip, int port, const char *code,
                          char *session, size_t capacity)
{
    if (session_get(ip, port, session, capacity)) return 0;
    return peer_login(ip, port, code, session, capacity);
}

/* Open a request connection; body_length >= 0 marks a request with a body. */
static int peer_open(const char *ip, int port, const char *method,
                     const char *target, const char *session,
                     long long content_length)
{
    char request[HF_PEER_REQUEST_CAPACITY];
    int length, fd;
    if (content_length >= 0)
        length = snprintf(request, sizeof(request),
            "%s %s HTTP/1.1\r\nHost: %s:%d\r\nCookie: HFSESSION=%s\r\n"
            "Content-Type: application/octet-stream\r\nContent-Length: %lld\r\n"
            "Connection: close\r\n\r\n",
            method, target, ip, port, session, content_length);
    else
        length = snprintf(request, sizeof(request),
            "%s %s HTTP/1.1\r\nHost: %s:%d\r\nCookie: HFSESSION=%s\r\n"
            "Connection: close\r\n\r\n",
            method, target, ip, port, session);
    if (length < 0 || (size_t)length >= sizeof(request)) { errno = ENAMETOOLONG; return -1; }
    fd = peer_connect_to(ip, port);
    if (fd < 0) return -1;
    if (send_all(fd, request, (size_t)length) != 0) { close(fd); return -1; }
    return fd;
}

/* ---------------- job table ---------------- */

static void set_message(peer_job_t *job, const char *text)
{
    snprintf(job->message, sizeof(job->message), "%s", text);
}

static int job_canceled(const peer_job_t *job)
{
    return g_stop || job->cancel;
}

static int queue_job(enum peer_job_kind kind, const char *ip, int port,
                     const char *code, const char *path,
                     char *id, size_t id_capacity, peer_job_t **out_job)
{
    peer_job_t *slot = NULL;
    size_t i;
    if (!valid_ipv4(ip) || port < 1 || port > 65535 || !id || id_capacity < HF_PEER_ID ||
        !out_job) {
        errno = EINVAL;
        return -1;
    }
    if (!code || !code[0] || strlen(code) > 32) { errno = EINVAL; return -1; }
    if (!path || strlen(path) >= HF_PEER_PATH) { errno = EINVAL; return -1; }
    if (kind != JOB_BROWSE && !path[0]) { errno = EINVAL; return -1; }

    pthread_mutex_lock(&g_lock);
    if (g_stop || !g_root[0]) { pthread_mutex_unlock(&g_lock); errno = EINVAL; return -1; }
    for (i = 0; i < HF_PEER_JOB_LIMIT; ++i) {
        peer_job_t *candidate = &g_jobs[i];
        if (!candidate->used) { slot = candidate; break; }
        if (candidate->status == ST_DONE || candidate->status == ST_FAILED ||
            candidate->status == ST_CANCELED) {
            if (!slot || candidate->created < slot->created) slot = candidate;
        }
    }
    if (!slot) { pthread_mutex_unlock(&g_lock); errno = EBUSY; return -1; }

    memset(slot, 0, sizeof(*slot));
    slot->used = 1;
    slot->kind = kind;
    slot->status = ST_QUEUED;
    slot->port = port;
    slot->created = time(NULL);
    snprintf(slot->ip, sizeof(slot->ip), "%s", ip);
    snprintf(slot->code, sizeof(slot->code), "%.32s", code);
    snprintf(slot->path, sizeof(slot->path), "%s", path);
    snprintf(slot->id, sizeof(slot->id), "p%04x", g_job_counter++ & 0xFFFF);
    snprintf(id, id_capacity, "%s", slot->id);
    *out_job = slot;
    pthread_mutex_unlock(&g_lock);
    return 0;
}

/* ---------------- job implementations ---------------- */

static int run_browse(peer_job_t *job)
{
    char target[HF_PEER_PATH * 3 + 64], encoded[HF_PEER_PATH * 3];
    char session[HF_PEER_SESSION], head[HF_PEER_HEAD_CAPACITY], length_text[32];
    char *body;
    size_t total = 0, header_length, used = 0;
    long long content_length;
    int fd, status;

    if (ensure_session(job->ip, job->port, job->code, session, sizeof(session)) != 0)
        return -1;

    if (job->path[0]) {
        encode_component(job->path, 1, encoded, sizeof(encoded));
        if (snprintf(target, sizeof(target), "/api/files?path=%s", encoded) >= (int)sizeof(target)) {
            errno = ENAMETOOLONG;
            return -1;
        }
    } else {
        snprintf(target, sizeof(target), "/api/files");
    }

retry:
    fd = peer_open(job->ip, job->port, "GET", target, session, -1);
    if (fd < 0) return -1;
    header_length = (size_t)read_head(fd, head, sizeof(head), &total);
    if (header_length <= 0) { close(fd); errno = EPROTO; return -1; }
    status = status_code(head);
    if (status == 401) {
        close(fd);
        session_forget(job->ip, job->port);
        if (ensure_session(job->ip, job->port, job->code, session, sizeof(session)) == 0 &&
            !job_canceled(job))
            goto retry;
        errno = EACCES;
        return -1;
    }
    if (status != 200) { close(fd); errno = EPROTO; return -1; }
    if (!header_value(head, "Content-Length", length_text, sizeof(length_text))) {
        close(fd);
        errno = EPROTO;
        return -1;
    }
    content_length = strtoll(length_text, NULL, 10);
    if (content_length < 0 || content_length > HF_PEER_LISTING_MAX) {
        close(fd);
        errno = EFBIG;
        return -1;
    }

    body = malloc((size_t)content_length + 1);
    if (!body) { close(fd); errno = ENOMEM; return -1; }

    used = total > header_length ? total - header_length : 0;
    if (used) {
        if ((long long)used > content_length) used = (size_t)content_length;
        memcpy(body, head + header_length, used);
    }
    while ((long long)used < content_length) {
        ssize_t n;
        size_t want;
        if (job_canceled(job)) { free(body); close(fd); errno = ECANCELED; return -1; }
        want = (size_t)(content_length - (long long)used);
        if (want > HF_PEER_CHUNK) want = HF_PEER_CHUNK;
        n = recv(fd, body + used, want, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { free(body); close(fd); errno = EIO; return -1; }
        used += (size_t)n;
    }
    body[used] = '\0';
    close(fd);

    if (!json_shape_ok(body)) {
        free(body);
        errno = EPROTO;
        return -1;
    }

    pthread_mutex_lock(&g_lock);
    free(g_browse_listing);
    g_browse_listing = body; /* owned here until the next browse */
    g_browse_state = ST_DONE;
    g_browse_message[0] = '\0';
    pthread_mutex_unlock(&g_lock);
    return 0;
}

/* Pick a name inside the local root that does not collide with existing files. */
static void unique_local_name(const char *wanted, char *out, size_t capacity)
{
    char candidate[PATH_MAX];
    char stem[HF_PEER_PATH];
    const char *dot;
    size_t stem_length;
    int counter;

    if (snprintf(out, capacity, "%s", wanted) >= (int)capacity) {
        snprintf(out, capacity, "received-%ld", (long)time(NULL));
        return;
    }
    for (counter = 0; counter < 200; ++counter) {
        int n;
        if (counter == 0) {
            n = snprintf(candidate, sizeof(candidate), "%s/%s", g_root, out);
        } else {
            dot = strrchr(out, '.');
            stem_length = (dot && dot != out) ? (size_t)(dot - out) : strlen(out);
            if (stem_length >= sizeof(stem)) stem_length = sizeof(stem) - 1;
            memcpy(stem, out, stem_length);
            stem[stem_length] = '\0';
            n = snprintf(candidate, sizeof(candidate), "%s/%s-%d%s", g_root, stem, counter,
                         (dot && dot != out) ? dot : "");
        }
        if (n < 0 || (size_t)n >= sizeof(candidate)) break;
        if (access(candidate, F_OK) != 0) {
            if (counter > 0) {
                dot = strrchr(out, '.');
                stem_length = (dot && dot != out) ? (size_t)(dot - out) : strlen(out);
                snprintf(out, capacity, "%.*s(%d)%s", (int)stem_length, out, counter + 1,
                         (dot && dot != out) ? dot : "");
            }
            return;
        }
    }
    snprintf(out, capacity, "received-%ld", (long)time(NULL));
}

static int run_download(peer_job_t *job)
{
    char target[HF_PEER_PATH * 3 + 64], encoded[HF_PEER_PATH * 3];
    char session[HF_PEER_SESSION], head[HF_PEER_HEAD_CAPACITY], length_text[32];
    char name[HF_PEER_PATH], safe_name[HF_PEER_PATH], final_path[PATH_MAX], root_dir[PATH_MAX];
    char buffer[HF_PEER_CHUNK];
    const char *slash;
    size_t total = 0, header_length, used = 0, i, o;
    long long content_length, written = 0;
    int fd, out_fd, status, result = 0;

    slash = strrchr(job->path, '/');
    snprintf(name, sizeof(name), "%s", slash ? slash + 1 : job->path);

    /* Strip separators and control characters from the peer-supplied name. */
    for (i = 0, o = 0; name[i] && o + 1 < sizeof(safe_name); ++i) {
        unsigned char c = (unsigned char)name[i];
        if (c < 0x20 || c == 0x7f || c == '/') continue;
        safe_name[o++] = (char)c;
    }
    safe_name[o] = '\0';
    if (!o || (o == 1 && safe_name[0] == '.') ||
        (o == 2 && safe_name[0] == '.' && safe_name[1] == '.')) {
        errno = EINVAL;
        return -1;
    }

    if (ensure_session(job->ip, job->port, job->code, session, sizeof(session)) != 0)
        return -1;

    encode_component(job->path, 1, encoded, sizeof(encoded));
    if (snprintf(target, sizeof(target), "/api/download?path=%s", encoded) >= (int)sizeof(target)) {
        errno = ENAMETOOLONG;
        return -1;
    }

retry:
    fd = peer_open(job->ip, job->port, "GET", target, session, -1);
    if (fd < 0) return -1;
    header_length = (size_t)read_head(fd, head, sizeof(head), &total);
    if (header_length <= 0) { close(fd); errno = EPROTO; return -1; }
    status = status_code(head);
    if (status == 401) {
        close(fd);
        session_forget(job->ip, job->port);
        if (ensure_session(job->ip, job->port, job->code, session, sizeof(session)) == 0 &&
            !job_canceled(job))
            goto retry;
        errno = EACCES;
        return -1;
    }
    if (status == 413) { close(fd); errno = EFBIG; return -1; }
    if (status != 200) { close(fd); errno = EPROTO; return -1; }
    if (!header_value(head, "Content-Length", length_text, sizeof(length_text))) {
        close(fd);
        errno = EPROTO;
        return -1;
    }
    content_length = strtoll(length_text, NULL, 10);
    if (content_length < 0) { close(fd); errno = EPROTO; return -1; }

    if (hf_fm_resolve_dir(g_root, "", root_dir, sizeof(root_dir)) != 0) {
        close(fd);
        return -1;
    }
    {
        char wanted[HF_PEER_PATH];
        char directory[PATH_MAX];
        snprintf(directory, sizeof(directory), "%s", root_dir);
        unique_local_name(safe_name, wanted, sizeof(wanted));
        if (snprintf(final_path, sizeof(final_path), "%s/%s", directory, wanted) >= (int)sizeof(final_path)) {
            close(fd);
            errno = ENAMETOOLONG;
            return -1;
        }
        snprintf(name, sizeof(name), "%s", wanted);
    }

    out_fd = open(final_path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
    if (out_fd < 0) { close(fd); return -1; }

    pthread_mutex_lock(&g_lock);
    job->total = content_length;
    job->done = 0;
    pthread_mutex_unlock(&g_lock);

    used = total > header_length ? total - header_length : 0;
    if (used) {
        size_t keep = (long long)used > content_length ? (size_t)content_length : used;
        if (write_all_fd(out_fd, head + header_length, keep) != 0) result = -1;
        written += (long long)keep;
    }
    while (result == 0 && written < content_length) {
        ssize_t n;
        size_t want;
        if (job_canceled(job)) { errno = ECANCELED; result = -1; break; }
        want = (size_t)(content_length - written);
        if (want > sizeof(buffer)) want = sizeof(buffer);
        n = recv(fd, buffer, want, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { errno = EIO; result = -1; break; }
        if (write_all_fd(out_fd, buffer, (size_t)n) != 0) { result = -1; break; }
        written += n;
        pthread_mutex_lock(&g_lock);
        job->done = written;
        pthread_mutex_unlock(&g_lock);
    }

    close(fd);
    if (close(out_fd) != 0 && result == 0) result = -1;
    if (result != 0 || written != content_length) {
        unlink(final_path);
        if (result == 0) errno = EIO;
        return -1;
    }
    pthread_mutex_lock(&g_lock);
    set_message(job, name);
    pthread_mutex_unlock(&g_lock);
    return 0;
}

static int run_upload(peer_job_t *job)
{
    char session[HF_PEER_SESSION], head[HF_PEER_HEAD_CAPACITY], local_path[PATH_MAX];
    char encoded_name[HF_PEER_PATH * 3], target[HF_PEER_PATH * 3 + 96], name[HF_PEER_PATH];
    char buffer[HF_PEER_CHUNK];
    const char *slash;
    size_t total = 0, header_length;
    long long content_length, sent_bytes = 0;
    int fd, file_fd, status, result = 0;
    struct stat info;

    if (hf_fm_resolve_file(g_root, job->path, local_path, sizeof(local_path)) != 0)
        return -1;
    if (stat(local_path, &info) != 0 || !S_ISREG(info.st_mode)) {
        errno = EINVAL;
        return -1;
    }
    content_length = (long long)info.st_size;

    slash = strrchr(job->path, '/');
    snprintf(name, sizeof(name), "%s", slash ? slash + 1 : job->path);

    if (ensure_session(job->ip, job->port, job->code, session, sizeof(session)) != 0)
        return -1;

    encode_component(name, 0, encoded_name, sizeof(encoded_name));
    if (snprintf(target, sizeof(target), "/upload?name=%s", encoded_name) >= (int)sizeof(target)) {
        errno = ENAMETOOLONG;
        return -1;
    }

    file_fd = open(local_path, O_RDONLY | O_CLOEXEC);
    if (file_fd < 0) return -1;

retry:
    fd = peer_open(job->ip, job->port, "PUT", target, session, content_length);
    if (fd < 0) { close(file_fd); return -1; }

    pthread_mutex_lock(&g_lock);
    job->total = content_length;
    job->done = 0;
    pthread_mutex_unlock(&g_lock);

    while (result == 0 && sent_bytes < content_length) {
        ssize_t n;
        size_t want;
        if (job_canceled(job)) { errno = ECANCELED; result = -1; break; }
        want = (size_t)(content_length - sent_bytes);
        if (want > sizeof(buffer)) want = sizeof(buffer);
        n = read(file_fd, buffer, want);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { errno = EIO; result = -1; break; }
        if (send_all(fd, buffer, (size_t)n) != 0) { result = -1; break; }
        sent_bytes += n;
        pthread_mutex_lock(&g_lock);
        job->done = sent_bytes;
        pthread_mutex_unlock(&g_lock);
    }

    if (result == 0) {
        header_length = (size_t)read_head(fd, head, sizeof(head), &total);
        if (header_length <= 0) { close(fd); close(file_fd); errno = EPROTO; return -1; }
        status = status_code(head);
        if (status == 401) {
            close(fd);
            session_forget(job->ip, job->port);
            /* Only a body-less retry can be repeated safely. */
            if (content_length == 0 &&
                ensure_session(job->ip, job->port, job->code, session, sizeof(session)) == 0 &&
                !job_canceled(job))
                goto retry;
            close(file_fd);
            errno = EACCES;
            return -1;
        }
        if (status != 200) { close(fd); close(file_fd); errno = EPROTO; return -1; }
    }
    close(fd);
    close(file_fd);
    if (result != 0) return -1;
    pthread_mutex_lock(&g_lock);
    set_message(job, name);
    pthread_mutex_unlock(&g_lock);
    return 0;
}

/* ---------------- worker thread ---------------- */

static void *worker_main(void *unused)
{
    (void)unused;
    for (;;) {
        peer_job_t *job = NULL;
        size_t i;

        pthread_mutex_lock(&g_lock);
        if (g_stop) { pthread_mutex_unlock(&g_lock); break; }
        for (i = 0; i < HF_PEER_JOB_LIMIT; ++i) {
            if (g_jobs[i].used && g_jobs[i].status == ST_QUEUED) {
                job = &g_jobs[i];
                job->status = ST_RUNNING;
                break;
            }
        }
        pthread_mutex_unlock(&g_lock);

        if (!job) {
            usleep(150 * 1000);
            continue;
        }
        {
            int result;
            errno = 0;
            switch (job->kind) {
                case JOB_BROWSE:   result = run_browse(job); break;
                case JOB_DOWNLOAD: result = run_download(job); break;
                default:           result = run_upload(job); break;
            }
            pthread_mutex_lock(&g_lock);
            if (job->cancel || g_stop) {
                job->status = ST_CANCELED;
                if (!job->message[0]) set_message(job, "canceled");
            } else if (result == 0) {
                job->status = ST_DONE;
            } else {
                char text[HF_PEER_MESSAGE];
                job->status = ST_FAILED;
                snprintf(text, sizeof(text), "failed errno=%d %s", errno,
                         errno ? strerror(errno) : "error");
                set_message(job, text);
            }
            if (job->kind == JOB_BROWSE && job->status != ST_DONE) {
                g_browse_state = job->status;
                snprintf(g_browse_message, sizeof(g_browse_message), "%s", job->message);
            }
            pthread_mutex_unlock(&g_lock);
        }
    }
    return NULL;
}

static int ensure_worker(void)
{
    int result = 0;
    pthread_mutex_lock(&g_lock);
    if (!g_worker_started) {
        if (pthread_create(&g_worker, NULL, worker_main, NULL) != 0) result = -1;
        else g_worker_started = 1;
    }
    pthread_mutex_unlock(&g_lock);
    return result;
}

static int start_job(enum peer_job_kind kind, const char *ip, int port,
                     const char *code, const char *path,
                     char *id, size_t id_capacity)
{
    peer_job_t *job = NULL;
    if (queue_job(kind, ip, port, code, path, id, id_capacity, &job) != 0) return -1;
    if (ensure_worker() != 0) {
        pthread_mutex_lock(&g_lock);
        job->status = ST_FAILED;
        set_message(job, "cannot start transfer thread");
        pthread_mutex_unlock(&g_lock);
        return -1;
    }
    return 0;
}

/* ---------------- public API ---------------- */

int hf_peer_configure(const char *root)
{
    struct stat info;
    if (!root || !root[0] || stat(root, &info) != 0 || !S_ISDIR(info.st_mode)) {
        errno = EINVAL;
        return -1;
    }
    pthread_mutex_lock(&g_lock);
    snprintf(g_root, sizeof(g_root), "%s", root);
    pthread_mutex_unlock(&g_lock);
    return 0;
}

int hf_peer_browse_start(const char *ip, int port, const char *code,
                         const char *dir, char *id, size_t id_capacity)
{
    if (start_job(JOB_BROWSE, ip, port, code, dir ? dir : "", id, id_capacity) != 0)
        return -1;
    pthread_mutex_lock(&g_lock);
    free(g_browse_listing);
    g_browse_listing = NULL;
    g_browse_state = ST_QUEUED;
    g_browse_message[0] = '\0';
    pthread_mutex_unlock(&g_lock);
    return 0;
}

int hf_peer_download_start(const char *ip, int port, const char *code,
                           const char *remote_path, char *id, size_t id_capacity)
{
    return start_job(JOB_DOWNLOAD, ip, port, code, remote_path, id, id_capacity);
}

int hf_peer_upload_start(const char *ip, int port, const char *code,
                         const char *local_path, char *id, size_t size_capacity)
{
    return start_job(JOB_UPLOAD, ip, port, code, local_path, id, size_capacity);
}

int hf_peer_job_cancel(const char *id)
{
    size_t i;
    int found = -1;
    if (!id || !id[0]) { errno = EINVAL; return -1; }
    pthread_mutex_lock(&g_lock);
    for (i = 0; i < HF_PEER_JOB_LIMIT; ++i) {
        peer_job_t *job = &g_jobs[i];
        if (!job->used || strcmp(job->id, id) != 0) continue;
        found = 0;
        if (job->status == ST_QUEUED) job->status = ST_CANCELED;
        else if (job->status == ST_RUNNING) job->cancel = 1;
        break;
    }
    pthread_mutex_unlock(&g_lock);
    if (found != 0) errno = ENOENT;
    return found;
}

int hf_peer_listing_json(char *out, size_t capacity)
{
    enum peer_job_status state;
    char message[HF_PEER_MESSAGE], safe[HF_PEER_MESSAGE * 2];
    char *listing;
    int n;

    if (!out || capacity < 256) { errno = EINVAL; return -1; }
    pthread_mutex_lock(&g_lock);
    state = g_browse_state;
    snprintf(message, sizeof(message), "%s", g_browse_message);
    listing = g_browse_listing;
    pthread_mutex_unlock(&g_lock);

    if (state == ST_DONE && listing) {
        n = snprintf(out, capacity, "{\"ok\":true,\"listing\":%s}", listing);
        return n > 0 && (size_t)n < capacity ? 0 : -1;
    }
    if (state == ST_QUEUED || state == ST_RUNNING) {
        n = snprintf(out, capacity, "{\"ok\":false,\"pending\":true}");
        return n > 0 && (size_t)n < capacity ? 0 : -1;
    }
    if (json_escape(message, safe, sizeof(safe)) != 0) safe[0] = '\0';
    n = snprintf(out, capacity, "{\"ok\":false,\"error\":\"%s\"}",
                 safe[0] ? safe : "no listing");
    return n > 0 && (size_t)n < capacity ? 0 : -1;
}

int hf_peer_jobs_json(char *out, size_t capacity)
{
    size_t i, used = 0;
    int n, first = 1;
    if (!out || capacity < 64) { errno = EINVAL; return -1; }

    pthread_mutex_lock(&g_lock);
    n = snprintf(out, capacity, "{\"ok\":true,\"jobs\":[");
    if (n < 0 || (size_t)n >= capacity) { pthread_mutex_unlock(&g_lock); return -1; }
    used = (size_t)n;
    for (i = 0; i < HF_PEER_JOB_LIMIT; ++i) {
        peer_job_t *job = &g_jobs[i];
        const char *status, *kind;
        char message[HF_PEER_MESSAGE * 2], path[HF_PEER_PATH * 2];
        char item[HF_PEER_PATH * 2 + 512];
        if (!job->used) continue;
        switch (job->status) {
            case ST_RUNNING:  status = "running"; break;
            case ST_DONE:     status = "done"; break;
            case ST_FAILED:   status = "failed"; break;
            case ST_CANCELED: status = "canceled"; break;
            default:          status = "queued"; break;
        }
        kind = job->kind == JOB_BROWSE ? "browse"
             : job->kind == JOB_DOWNLOAD ? "download" : "upload";
        if (json_escape(job->message, message, sizeof(message)) != 0) message[0] = '\0';
        if (json_escape(job->path, path, sizeof(path)) != 0) path[0] = '\0';
        n = snprintf(item, sizeof(item),
                     "%s{\"id\":\"%s\",\"kind\":\"%s\",\"status\":\"%s\","
                     "\"peer\":\"%s:%d\",\"path\":\"%s\",\"done\":%lld,\"total\":%lld,"
                     "\"message\":\"%s\"}",
                     first ? "" : ",", job->id, kind, status, job->ip, job->port,
                     path, job->done, job->total, message);
        if (n < 0 || (size_t)n >= capacity - used) {
            pthread_mutex_unlock(&g_lock);
            errno = ENOSPC;
            return -1;
        }
        memcpy(out + used, item, (size_t)n);
        used += (size_t)n;
        first = 0;
    }
    if (used + 3 > capacity) {
        pthread_mutex_unlock(&g_lock);
        errno = ENOSPC;
        return -1;
    }
    out[used++] = ']';
    out[used++] = '}';
    out[used] = '\0';
    pthread_mutex_unlock(&g_lock);
    return 0;
}

void hf_peer_transfer_stop(void)
{
    pthread_t thread;
    int started;
    size_t i;

    pthread_mutex_lock(&g_lock);
    started = g_worker_started;
    thread = g_worker;
    g_stop = 1;
    g_worker_started = 0;
    for (i = 0; i < HF_PEER_JOB_LIMIT; ++i) {
        if (!g_jobs[i].used) continue;
        if (g_jobs[i].status == ST_QUEUED) g_jobs[i].status = ST_CANCELED;
        else g_jobs[i].cancel = 1;
    }
    pthread_mutex_unlock(&g_lock);

    if (started) pthread_join(thread, NULL);

    pthread_mutex_lock(&g_lock);
    g_stop = 0;
    memset(g_jobs, 0, sizeof(g_jobs));
    memset(g_sessions, 0, sizeof(g_sessions));
    free(g_browse_listing);
    g_browse_listing = NULL;
    g_browse_state = ST_QUEUED;
    g_browse_message[0] = '\0';
    pthread_mutex_unlock(&g_lock);
}
