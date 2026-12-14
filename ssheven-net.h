/* 
 * ssheven
 * 
 * Copyright (c) 2021 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#pragma once

// queue bytes for the network thread to send (typing, the terminal's replies)
void ssh_write(char* buf, size_t len);

// queue a paste, waiting for room as needed; main thread only
void ssh_write_all(char* buf, size_t len);
void* read_thread(void* arg);

// release what every connection shares; call when quitting, after the last
// connection has closed
void network_shutdown(void);

// set by the main thread when the window is resized; the read thread sends the
// new size to the server, since only it may use the ssh session
extern volatile int pty_resize_pending;
