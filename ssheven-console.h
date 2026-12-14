/* 
 * ssheven
 * 
 * Copyright (c) 2020 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#pragma once

#include "MacTypes.h"

#include <stddef.h>

struct session;
struct ssheven_console;

// once, when starting up
void console_startup(void);

// make a session's terminal window (at left, top) and terminal; returns 0 if
// there isn't enough memory
int console_open(struct session* s, short left, short top);

// free a session's terminal and close its window
void console_close(struct ssheven_console* con);

void reset_console(struct ssheven_console* con);

void draw_screen(struct ssheven_console* con, Rect* r);

// print to a session's terminal
void printf_i(struct session* s, const char* c, ...);

void check_cursor(struct ssheven_console* con);

// the window came to the front (active) or went behind another
void console_activate(struct ssheven_console* con, int active);

void mouse_click(struct ssheven_console* con, Point p, int click);

void update_console_colors(struct ssheven_console* con);

size_t get_selection(struct ssheven_console* con, char** selection);

void clear_selection(struct ssheven_console* con);

void font_size_change(struct ssheven_console* con);
