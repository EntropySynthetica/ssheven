/*
 * ssheven
 *
 * Copyright (c) 2021 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#pragma once

#include <stddef.h>

// the Hosts menu: saved host/port/username/login type combinations to connect
// to with one menu choice, kept in "ssheven Hosts" in the Preferences folder

// load the saved hosts and fill in the Hosts menu; call after SetMenuBar
void hosts_setup(void);

// update the Hosts menu for the current settings and connection state
void hosts_menu_update(int connected);

// handle a choice from the Hosts menu or its Remove submenu; returns 1 if
// prefs now hold a saved host to connect to
int hosts_menu_select(short menu, short item);

// handle Command-1 to Command-9; returns 1 if prefs now hold a saved host to
// connect to
int hosts_shortcut(char key);

// writes "user@host" (with ":port" if it isn't 22) for the given host, port
// and username C strings
void format_host_label(char* out, size_t out_size, const char* host, const char* port, const char* username);

// the same, for the host, port and username in prefs
void format_current_host_label(char* out, size_t out_size);
