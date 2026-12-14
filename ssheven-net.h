/* 
 * ssheven
 * 
 * Copyright (c) 2021 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#pragma once

#include <stddef.h>

struct session;

// queue bytes for a session's network thread to send (typing, the
// terminal's replies); does nothing when not connected
void ssh_write(struct session* s, char* buf, size_t len);

// queue a paste, waiting for room as needed; main thread only
void ssh_write_all(struct session* s, char* buf, size_t len);

// a session's network thread: connects, logs in, then reads and sends until
// the connection ends; the argument is the session
void* read_thread(void* arg);

// release what every connection shares; call when quitting, after the last
// connection has closed
void network_shutdown(void);
