/*
 * HyperFile LAN device discovery.
 * UDP broadcast only; discovery packets contain no credentials or paths.
 * SPDX-License-Identifier: AGPL-3.0
 */
#ifndef HF_DEVICE_DISCOVERY_H
#define HF_DEVICE_DISCOVERY_H

#include <stddef.h>

int hf_discovery_start(int http_port);
void hf_discovery_stop(void);
/* Returns a JSON array of currently online peers. */
int hf_discovery_peers_json(char *out, size_t capacity);

#endif
