/*
 * HyperFile LAN device discovery.
 *
 * Fixed-size, versioned UDP beacons on port 37845. A beacon advertises only
 * protocol version, ephemeral instance id, HTTP port and a sanitized hostname.
 * Peers expire after 10 seconds. No token, path, account or file metadata is
 * ever broadcast.
 *
 * SPDX-License-Identifier: AGPL-3.0
 */
#include "device_discovery.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

#define HF_DISCOVERY_PORT 37845
#define HF_DISCOVERY_INTERVAL 3
#define HF_PEER_TTL 10
#define HF_PEER_LIMIT 24
#define HF_PACKET_SIZE 64

typedef struct {
    char magic[4];
    uint8_t version;
    uint8_t reserved;
    uint16_t http_port;
    uint32_t instance_id;
    char name[52];
} hf_beacon_t;

typedef struct {
    int used;
    uint32_t instance_id;
    char name[53];
    char ip[INET_ADDRSTRLEN];
    int http_port;
    time_t seen;
} hf_peer_t;

static pthread_t g_thread;
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_started;
static volatile int g_stop;
static int g_socket = -1;
static int g_http_port;
static uint32_t g_instance_id;
static char g_name[53];
static hf_peer_t g_peers[HF_PEER_LIMIT];

static uint32_t random_id(void)
{
    uint32_t value = 0;
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd >= 0) {
        ssize_t n = read(fd, &value, sizeof(value));
        close(fd);
        if (n == (ssize_t)sizeof(value) && value) return value;
    }
    value = (uint32_t)time(NULL) ^ (uint32_t)getpid() ^ 0x48464453U;
    return value ? value : 1U;
}

static void local_name(char *out, size_t capacity)
{
    char raw[128] = "HyperFile";
    size_t j = 0;
    if (gethostname(raw, sizeof(raw) - 1) != 0 || !raw[0])
        snprintf(raw, sizeof(raw), "HyperFile");
    raw[sizeof(raw) - 1] = '\0';
    for (size_t i = 0; raw[i] && j + 1 < capacity; ++i) {
        unsigned char c = (unsigned char)raw[i];
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
            (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ' ')
            out[j++] = (char)c;
    }
    if (!j) snprintf(out, capacity, "HyperFile");
    else out[j] = '\0';
}

static void remember_peer(const hf_beacon_t *packet,
                          const struct sockaddr_in *from)
{
    uint32_t id = ntohl(packet->instance_id);
    int port = ntohs(packet->http_port);
    char ip[INET_ADDRSTRLEN] = "";
    hf_peer_t *slot = NULL;
    time_t now = time(NULL);

    if (!id || id == g_instance_id || port < 1 || port > 65535 ||
        packet->version != 1 || memcmp(packet->magic, "HFDS", 4) != 0)
        return;
    if (!inet_ntop(AF_INET, &from->sin_addr, ip, sizeof(ip))) return;

    pthread_mutex_lock(&g_lock);
    for (size_t i = 0; i < HF_PEER_LIMIT; ++i) {
        if (g_peers[i].used && g_peers[i].instance_id == id) {
            slot = &g_peers[i];
            break;
        }
        if (!g_peers[i].used && !slot) slot = &g_peers[i];
    }
    if (!slot) {
        size_t oldest = 0;
        for (size_t i = 1; i < HF_PEER_LIMIT; ++i)
            if (g_peers[i].seen < g_peers[oldest].seen) oldest = i;
        slot = &g_peers[oldest];
    }
    memset(slot, 0, sizeof(*slot));
    slot->used = 1;
    slot->instance_id = id;
    slot->http_port = port;
    snprintf(slot->ip, sizeof(slot->ip), "%s", ip);
    {
        size_t j = 0;
        for (size_t k = 0; k < sizeof(packet->name) && packet->name[k] && j + 1 < sizeof(slot->name); ++k) {
            unsigned char ch = (unsigned char)packet->name[k];
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == ' ')
                slot->name[j++] = (char)ch;
        }
        if (!j) snprintf(slot->name, sizeof(slot->name), "HyperFile");
        else slot->name[j] = '\0';
    }
    slot->seen = now;
    pthread_mutex_unlock(&g_lock);
}

static void *discovery_worker(void *unused)
{
    (void)unused;
    struct sockaddr_in broadcast;
    hf_beacon_t beacon;
    time_t last_beacon = 0;

    memset(&broadcast, 0, sizeof(broadcast));
    broadcast.sin_family = AF_INET;
    broadcast.sin_port = htons(HF_DISCOVERY_PORT);
    broadcast.sin_addr.s_addr = htonl(INADDR_BROADCAST);

    memset(&beacon, 0, sizeof(beacon));
    memcpy(beacon.magic, "HFDS", 4);
    beacon.version = 1;
    beacon.http_port = htons((uint16_t)g_http_port);
    beacon.instance_id = htonl(g_instance_id);
    snprintf(beacon.name, sizeof(beacon.name), "%s", g_name);

    while (!g_stop) {
        time_t now = time(NULL);
        if (now - last_beacon >= HF_DISCOVERY_INTERVAL) {
            (void)sendto(g_socket, &beacon, sizeof(beacon), 0,
                         (struct sockaddr *)&broadcast, sizeof(broadcast));
            last_beacon = now;
        }

        fd_set readfds;
        struct timeval timeout;
        FD_ZERO(&readfds);
        FD_SET(g_socket, &readfds);
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;
        int ready = select(g_socket + 1, &readfds, NULL, NULL, &timeout);
        if (ready > 0 && FD_ISSET(g_socket, &readfds)) {
            hf_beacon_t incoming;
            struct sockaddr_in from;
            socklen_t from_len = sizeof(from);
            ssize_t n = recvfrom(g_socket, &incoming, sizeof(incoming), 0,
                                 (struct sockaddr *)&from, &from_len);
            if (n == (ssize_t)sizeof(incoming))
                remember_peer(&incoming, &from);
        }
        now = time(NULL);
        pthread_mutex_lock(&g_lock);
        for (size_t i = 0; i < HF_PEER_LIMIT; ++i)
            if (g_peers[i].used && now - g_peers[i].seen > HF_PEER_TTL)
                memset(&g_peers[i], 0, sizeof(g_peers[i]));
        pthread_mutex_unlock(&g_lock);
    }
    return NULL;
}

int hf_discovery_start(int http_port)
{
    int one = 1;
    struct sockaddr_in addr;
    if (http_port < 1 || http_port > 65535) { errno = EINVAL; return -1; }

    pthread_mutex_lock(&g_lock);
    if (g_started) { pthread_mutex_unlock(&g_lock); return 0; }
    g_http_port = http_port;
    g_instance_id = random_id();
    local_name(g_name, sizeof(g_name));
    memset(g_peers, 0, sizeof(g_peers));
    g_stop = 0;

    g_socket = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_socket < 0) {
        int saved = errno;
        pthread_mutex_unlock(&g_lock);
        errno = saved;
        return -1;
    }
    (void)setsockopt(g_socket, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (setsockopt(g_socket, SOL_SOCKET, SO_BROADCAST, &one, sizeof(one)) != 0) {
        int saved = errno;
        close(g_socket); g_socket = -1;
        pthread_mutex_unlock(&g_lock); errno = saved; return -1;
    }
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(HF_DISCOVERY_PORT);
    if (bind(g_socket, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        int saved = errno;
        close(g_socket); g_socket = -1;
        pthread_mutex_unlock(&g_lock); errno = saved; return -1;
    }
    if (pthread_create(&g_thread, NULL, discovery_worker, NULL) != 0) {
        int saved = errno;
        close(g_socket); g_socket = -1;
        pthread_mutex_unlock(&g_lock); errno = saved; return -1;
    }
    g_started = 1;
    pthread_mutex_unlock(&g_lock);
    return 0;
}

void hf_discovery_stop(void)
{
    pthread_mutex_lock(&g_lock);
    if (!g_started) { pthread_mutex_unlock(&g_lock); return; }
    g_stop = 1;
    int fd = g_socket;
    pthread_mutex_unlock(&g_lock);
    if (fd >= 0) shutdown(fd, SHUT_RDWR);
    pthread_join(g_thread, NULL);
    pthread_mutex_lock(&g_lock);
    if (g_socket >= 0) close(g_socket);
    g_socket = -1;
    g_started = 0;
    pthread_mutex_unlock(&g_lock);
}

int hf_discovery_peers_json(char *out, size_t capacity)
{
    size_t used = 0;
    time_t now = time(NULL);
    int n;
    if (!out || capacity < 3) { errno = EINVAL; return -1; }
    out[0] = '\0';
    n = snprintf(out, capacity, "[");
    if (n < 0 || (size_t)n >= capacity) return -1;
    used = (size_t)n;
    pthread_mutex_lock(&g_lock);
    for (size_t i = 0; i < HF_PEER_LIMIT; ++i) {
        hf_peer_t *p = &g_peers[i];
        if (!p->used || now - p->seen > HF_PEER_TTL) continue;
        n = snprintf(out + used, capacity - used,
                     "%s{\"id\":\"%08x\",\"name\":\"%s\","
                     "\"ip\":\"%s\",\"port\":%d,\"lastSeen\":%ld}",
                     used > 1 ? "," : "", p->instance_id, p->name,
                     p->ip, p->http_port, (long)(now - p->seen));
        if (n < 0 || (size_t)n >= capacity - used) {
            pthread_mutex_unlock(&g_lock);
            errno = ENOSPC;
            return -1;
        }
        used += (size_t)n;
    }
    pthread_mutex_unlock(&g_lock);
    if (used + 2 > capacity) { errno = ENOSPC; return -1; }
    out[used++] = ']';
    out[used] = '\0';
    return 0;
}
