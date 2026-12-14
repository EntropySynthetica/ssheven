/*
 * ssheven
 *
 * Copyright (c) 2021 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#include "ssheven.h"
#include "ssheven-hosts.h"

#include <Menus.h>
#include <Files.h>
#include <Folders.h>
#include <Script.h>
#include <Sound.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// the Hosts menu holds every saved host as an item, and the old Menu Manager
// can only enable and disable the first 31 items
#define MAX_SAVED_HOSTS 20

// the hosts file: a version line, then one host per line, as
// host<tab>port<tab>username<tab>login type (0 key, 1 password)
#define HOSTS_FILENAME "\pssheven Hosts"
#define HOSTS_FILE_HEADER "ssheven hosts 1"
#define HOSTS_FILE_MAX_SIZE (16 * 1024)

// Hosts menu items
enum { ITEM_SAVE = 1, ITEM_REMOVE = 2, ITEM_FIRST_HOST = 4 };

struct saved_host
{
	char host[256];
	char port[16];
	char username[256];
	int use_password;
};

static struct saved_host hosts[MAX_SAVED_HOSTS];
static int host_count = 0;
static int menu_connected = 0;

// copy a C string into a Str255
static void c_to_pstring(const char* c, Str255 out)
{
	size_t len = strlen(c);
	if (len > 255) len = 255;
	out[0] = (unsigned char)len;
	memcpy(out + 1, c, len);
}

// copy n bytes of text, leaving out control characters (tabs and newlines
// would break the hosts file), always null-terminating
static void copy_clean(char* out, size_t out_size, const char* in, size_t n)
{
	size_t o = 0;
	for (size_t i = 0; i < n && in[i] != '\0' && o + 1 < out_size; i++)
	{
		if ((unsigned char)in[i] >= 32) out[o++] = in[i];
	}
	out[o] = '\0';
}

static int same_text_ignoring_case(const char* a, const char* b)
{
	while (*a && *b)
	{
		char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
		char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
		if (ca != cb) return 0;
		a++;
		b++;
	}
	return *a == *b;
}

// append text to out, cutting it short if there isn't room
static void append_text(char* out, size_t out_size, size_t* used, const char* text)
{
	while (*text != '\0' && *used + 1 < out_size) out[(*used)++] = *text++;
	out[*used] = '\0';
}

void format_host_label(char* out, size_t out_size, const char* host, const char* port, const char* username)
{
	size_t used = 0;
	if (out_size == 0) return;
	out[0] = '\0';

	if (username[0] != '\0')
	{
		append_text(out, out_size, &used, username);
		append_text(out, out_size, &used, "@");
	}

	append_text(out, out_size, &used, host);

	if (port[0] != '\0' && strcmp(port, "22") != 0)
	{
		append_text(out, out_size, &used, ":");
		append_text(out, out_size, &used, port);
	}
}

// the host, port and username in prefs, as a saved_host
static void current_host(struct saved_host* h)
{
	copy_clean(h->host, sizeof(h->host), prefs.hostname + 1, PSTRLEN(prefs.hostname));
	copy_clean(h->port, sizeof(h->port), prefs.port + 1, PSTRLEN(prefs.port));
	copy_clean(h->username, sizeof(h->username), prefs.username + 1, PSTRLEN(prefs.username));
	if (h->port[0] == '\0') strcpy(h->port, "22");
	h->use_password = (prefs.auth_type == USE_PASSWORD);
}

void format_current_host_label(char* out, size_t out_size)
{
	struct saved_host h;
	current_host(&h);
	format_host_label(out, out_size, h.host, h.port, h.username);
}

// copy a saved host into prefs, in the same layout the Connect dialog leaves
static void apply_host(const struct saved_host* h)
{
	size_t host_len = strlen(h->host);
	size_t port_len = strlen(h->port);
	size_t user_len = strlen(h->username);

	// prefs.hostname is "host:port" with the host's length first
	memset(prefs.hostname, 0, sizeof(prefs.hostname));
	prefs.hostname[0] = (char)host_len;
	memcpy(prefs.hostname + 1, h->host, host_len);
	prefs.hostname[host_len + 1] = ':';
	memcpy(prefs.hostname + host_len + 2, h->port, port_len);

	memset(prefs.port, 0, sizeof(prefs.port));
	prefs.port[0] = (char)port_len;
	memcpy(prefs.port + 1, h->port, port_len);

	memset(prefs.username, 0, sizeof(prefs.username));
	prefs.username[0] = (char)user_len;
	memcpy(prefs.username + 1, h->username, user_len);

	prefs.auth_type = h->use_password ? USE_PASSWORD : USE_KEY;
}

static int find_host(const struct saved_host* h)
{
	for (int i = 0; i < host_count; i++)
	{
		if (same_text_ignoring_case(hosts[i].host, h->host)
			&& strcmp(hosts[i].port, h->port) == 0
			&& strcmp(hosts[i].username, h->username) == 0)
		{
			return i;
		}
	}
	return -1;
}

static OSErr hosts_file_spec(FSSpec* spec, int create_folder)
{
	short vref = 0;
	long dir_id = 0;

	OSErr e = FindFolder(kOnSystemDisk, kPreferencesFolderType,
		create_folder ? kCreateFolder : kDontCreateFolder, &vref, &dir_id);
	if (e != noErr) return e;

	return FSMakeFSSpec(vref, dir_id, (ConstStr255Param)HOSTS_FILENAME, spec);
}

static void load_hosts(void)
{
	FSSpec spec;
	short ref = 0;
	long size = 0;

	host_count = 0;

	if (hosts_file_spec(&spec, 0) != noErr) return;
	if (FSpOpenDF(&spec, fsRdPerm, &ref) != noErr) return;

	if (GetEOF(ref, &size) != noErr || size <= 0)
	{
		FSClose(ref);
		return;
	}
	if (size > HOSTS_FILE_MAX_SIZE) size = HOSTS_FILE_MAX_SIZE;

	char* buffer = malloc((size_t)size + 1);
	if (buffer == NULL)
	{
		FSClose(ref);
		return;
	}

	OSErr e = FSRead(ref, &size, buffer);
	FSClose(ref);
	if ((e != noErr && e != eofErr) || size < 0) size = 0;
	buffer[size] = '\0';

	// parse line by line, skipping the version line and anything malformed
	char* line = buffer;
	int line_number = 0;

	while (*line != '\0' && host_count < MAX_SAVED_HOSTS)
	{
		char* end = line;
		while (*end != '\0' && *end != '\n' && *end != '\r') end++;
		char saved_end = *end;
		*end = '\0';

		if (line_number == 0)
		{
			// a file from a newer, different format: leave it alone
			if (strcmp(line, HOSTS_FILE_HEADER) != 0) break;
		}
		else
		{
			char* fields[4] = { NULL, NULL, NULL, NULL };
			int n = 0;
			char* p = line;

			fields[n++] = p;
			while (*p != '\0' && n < 4)
			{
				if (*p == '\t')
				{
					*p = '\0';
					fields[n++] = p + 1;
				}
				p++;
			}

			if (n == 4 && fields[0][0] != '\0')
			{
				struct saved_host* h = &hosts[host_count];
				copy_clean(h->host, sizeof(h->host), fields[0], strlen(fields[0]));
				copy_clean(h->port, sizeof(h->port), fields[1], strlen(fields[1]));
				copy_clean(h->username, sizeof(h->username), fields[2], strlen(fields[2]));
				if (h->port[0] == '\0') strcpy(h->port, "22");
				h->use_password = (atoi(fields[3]) != 0);
				host_count++;
			}
		}

		line_number++;
		if (saved_end == '\0') break;
		line = end + 1;
	}

	free(buffer);
}

static int save_hosts(void)
{
	FSSpec spec;
	short ref = 0;

	OSErr e = hosts_file_spec(&spec, 1);
	if (e == fnfErr) e = FSpCreate(&spec, 'SSH7', 'pref', smSystemScript);
	if (e != noErr) return 0;

	size_t buffer_size = 64 + (size_t)host_count * (sizeof(struct saved_host) + 8);
	char* buffer = malloc(buffer_size);
	if (buffer == NULL) return 0;

	long used = snprintf(buffer, buffer_size, "%s\n", HOSTS_FILE_HEADER);
	for (int i = 0; i < host_count; i++)
	{
		used += snprintf(buffer + used, buffer_size - (size_t)used, "%s\t%s\t%s\t%d\n",
			hosts[i].host, hosts[i].port, hosts[i].username, hosts[i].use_password);
	}

	int ok = 0;
	if (FSpOpenDF(&spec, fsRdWrPerm, &ref) == noErr)
	{
		long bytes = used;
		ok = SetEOF(ref, 0) == noErr
			&& FSWrite(ref, &bytes, buffer) == noErr
			&& bytes == used;
		FSClose(ref);
	}

	free(buffer);
	return ok;
}

// add an item with exactly this text (AppendMenu would treat characters like
// ';' '(' and '/' as instructions)
static void append_literal_item(MenuHandle menu, const char* text)
{
	Str255 ptext;
	AppendMenu(menu, (ConstStr255Param)"\p ");
	c_to_pstring(text, ptext);
	SetMenuItemText(menu, CountMItems(menu), ptext);
}

static void rebuild_menus(void)
{
	MenuHandle menu = GetMenuHandle(MENU_HOSTS);
	MenuHandle remove_menu = GetMenuHandle(MENU_HOSTS_REMOVE);
	if (menu == NULL || remove_menu == NULL) return;

	while (CountMItems(menu) >= ITEM_FIRST_HOST) DeleteMenuItem(menu, ITEM_FIRST_HOST);
	while (CountMItems(remove_menu) > 0) DeleteMenuItem(remove_menu, 1);

	if (host_count == 0)
	{
		append_literal_item(menu, "No Saved Hosts");
		DisableItem(menu, ITEM_FIRST_HOST);
	}

	for (int i = 0; i < host_count; i++)
	{
		char label[300];
		format_host_label(label, sizeof(label), hosts[i].host, hosts[i].port, hosts[i].username);

		append_literal_item(menu, label);
		if (i < 9) SetItemCmd(menu, (short)(ITEM_FIRST_HOST + i), (CharParameter)('1' + i));

		append_literal_item(remove_menu, label);
	}
}

void hosts_setup(void)
{
	load_hosts();

	MenuHandle menu = GetMenuHandle(MENU_HOSTS);
	MenuHandle remove_menu = GetMenu(MENU_HOSTS_REMOVE);
	if (menu == NULL || remove_menu == NULL) return;

	// make "Remove Host" open the submenu
	InsertMenu(remove_menu, hierMenu);
	SetItemCmd(menu, ITEM_REMOVE, hMenuCmd);
	SetItemMark(menu, ITEM_REMOVE, (CharParameter)MENU_HOSTS_REMOVE);

	rebuild_menus();
	hosts_menu_update(0);
}

void hosts_menu_update(int connected)
{
	MenuHandle menu = GetMenuHandle(MENU_HOSTS);
	if (menu == NULL) return;

	menu_connected = connected;

	// "Save user@host" for whatever the Connect dialog was last given
	struct saved_host current;
	current_host(&current);

	if (current.host[0] == '\0')
	{
		SetMenuItemText(menu, ITEM_SAVE, (ConstStr255Param)"\pSave Current Host");
		DisableItem(menu, ITEM_SAVE);
	}
	else
	{
		char text[300] = "Save ";
		Str255 ptext;

		format_host_label(text + 5, sizeof(text) - 5, current.host, current.port, current.username);
		c_to_pstring(text, ptext);
		SetMenuItemText(menu, ITEM_SAVE, ptext);

		if (find_host(&current) < 0 && host_count < MAX_SAVED_HOSTS) EnableItem(menu, ITEM_SAVE);
		else DisableItem(menu, ITEM_SAVE);
	}

	if (host_count > 0) EnableItem(menu, ITEM_REMOVE);
	else DisableItem(menu, ITEM_REMOVE);

	// one connection at a time
	for (int i = 0; i < host_count; i++)
	{
		if (connected) DisableItem(menu, (short)(ITEM_FIRST_HOST + i));
		else EnableItem(menu, (short)(ITEM_FIRST_HOST + i));
	}
}

static int choose_host(int index)
{
	if (menu_connected || index < 0 || index >= host_count) return 0;

	apply_host(&hosts[index]);
	return 1;
}

int hosts_menu_select(short menu, short item)
{
	if (menu == MENU_HOSTS)
	{
		if (item == ITEM_SAVE)
		{
			struct saved_host current;
			current_host(&current);

			if (current.host[0] != '\0' && find_host(&current) < 0 && host_count < MAX_SAVED_HOSTS)
			{
				hosts[host_count++] = current;
				if (!save_hosts()) SysBeep(10);
				rebuild_menus();
				hosts_menu_update(menu_connected);
			}
			return 0;
		}

		if (item >= ITEM_FIRST_HOST) return choose_host(item - ITEM_FIRST_HOST);
	}
	else if (menu == MENU_HOSTS_REMOVE)
	{
		int index = item - 1;
		if (index < 0 || index >= host_count) return 0;

		for (int i = index; i < host_count - 1; i++) hosts[i] = hosts[i + 1];
		host_count--;

		if (!save_hosts()) SysBeep(10);
		rebuild_menus();
		hosts_menu_update(menu_connected);
	}

	return 0;
}

int hosts_shortcut(char key)
{
	if (key < '1' || key > '9') return 0;
	return choose_host(key - '1');
}
