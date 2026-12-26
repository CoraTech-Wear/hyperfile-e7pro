/*
 * HyperFile peer-to-peer transfers between two HyperFile devices.
 *
 * The Falcon host has no fetch/XHR, so every outbound HTTP request has to be
 * issued from native code. This module is the client side of the transfer
 * protocol already served by http_server.c:
 *
 *   POST /api/auth/login   X-HyperFile-Code: <code>  -> HFSESSION cookie
 *   GET  /api/files?path=                            -> peer directory listing
 *   GET  /api/download?path=                         -> peer file body
 *   PUT  /upload?name=                               -> push a local file
 *
 * Transfers run on one worker thread inside the JSAPI process, so a slow peer
 * can never block the UI or the HTTP daemon. Peer names and paths are treated
 * as untrusted input.
 *
 * SPDX-License-Identifier: AGPL-3.0
 */
#ifndef HF_PEER_TRANSFER_H
#define HF_PEER_TRANSFER_H

#include <stddef.h>

/* Buffer sizes the caller must provide for the string arguments below. */
#define HF_PEER_IP   46
#define HF_PEER_PATH 512
#define HF_PEER_ID   20

/* Local shared root that downloads land in and uploads read from.
 * Must be called before any job can be queued. 0 on success. */
int hf_peer_configure(const char *root);

/* Queue a peer directory listing. dir is peer-relative ("" = shared root). */
int hf_peer_browse_start(const char *ip, int port, const char *code,
                         const char *dir, char *id, size_t id_capacity);

/* Queue a pull: fetch remote_path from the peer into the local root. */
int hf_peer_download_start(const char *ip, int port, const char *code,
                           const char *remote_path,
                           char *id, size_t id_capacity);

/* Queue a push: send local_path (root-relative) to the peer shared root. */
int hf_peer_upload_start(const char *ip, int port, const char *code,
                         const char *local_path,
                         char *id, size_t id_capacity);

/* Cancel a queued or running job by id. 0 = found, -1 = unknown. */
int hf_peer_job_cancel(const char *id);

/* JSON object with the latest browse result: {ok:true,listing:{...}} or an error. */
int hf_peer_listing_json(char *out, size_t capacity);

/* JSON object with every transfer job and its progress. */
int hf_peer_jobs_json(char *out, size_t capacity);

/* Cancel everything and join the worker. Idempotent. */
void hf_peer_transfer_stop(void);

#endif
