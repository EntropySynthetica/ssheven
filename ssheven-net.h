/* 
 * ssheven
 * 
 * Copyright (c) 2021 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#pragma once

void ssh_write(char* buf, size_t len);
void* read_thread(void* arg);

// set by the main thread when the window is resized; the read thread sends the
// new size to the server, since only it may use the ssh session
extern volatile int pty_resize_pending;
