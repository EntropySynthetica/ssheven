/* 
 * ssheven
 * 
 * Copyright (c) 2020 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#include "ssheven.h"
#include "ssheven-console.h"
#include "ssheven-net.h"
#include "ssheven-debug.h"
#include "ssheven-hosts.h"

#include <Threads.h>
#include <MacMemory.h>
#include <Quickdraw.h>
#include <Fonts.h>
#include <Windows.h>
#include <Sound.h>
#include <Gestalt.h>
#include <Devices.h>
#include <Scrap.h>
#include <Controls.h>
#include <ControlDefinitions.h>

#include <stdio.h>

struct preferences prefs;

// every open session (terminal window), newest first
struct session* sessions = NULL;

// whether a session's network thread exists (connecting, connected or closing)
static int read_thread_running(struct session* s)
{
	ThreadState state;

	if (s == NULL || s->thread == kNoThreadID) return 0;

	// the Thread Manager disposes of threads when they return
	if (GetThreadState(s->thread, &state) == noErr) return 1;

	s->thread = kNoThreadID;
	return 0;
}

struct session* session_for_window(WindowPtr w)
{
	if (w == NULL) return NULL;

	for (struct session* s = sessions; s != NULL; s = s->next)
	{
		if (s->con.win == w) return s;
	}

	return NULL;
}

static int start_connection(struct session* s, int ask_host, int* cancelled);

// the session whose window is in front, if any
static struct session* front_session(void)
{
	return session_for_window(FrontWindow());
}

static int count_sessions(void)
{
	int count = 0;
	for (struct session* s = sessions; s != NULL; s = s->next) count++;
	return count;
}

// the session for an item in the Window menu, which lists the oldest first
// (the session list has the newest first)
static struct session* session_for_window_menu_item(short item)
{
	int index = count_sessions() - item;
	if (item < 1 || index < 0) return NULL;

	struct session* s = sessions;
	while (s != NULL && index-- > 0) s = s->next;
	return s;
}

// list the terminal windows in the Window menu, checking the front one
static void update_window_menu(void)
{
	static int menu_was_enabled = 1;

	MenuHandle menu = GetMenuHandle(MENU_WINDOW);
	if (menu == NULL) return;

	for (short i = CountMenuItems(menu); i > 0; i--) DeleteMenuItem(menu, i);

	struct session* front = front_session();
	int count = count_sessions();

	for (short item = 1; item <= count; item++)
	{
		struct session* s = session_for_window_menu_item(item);
		if (s == NULL) break;

		Str255 title;
		GetWTitle(s->con.win, title);

		// add a placeholder and then set the text, so characters in the
		// title aren't taken as menu commands
		AppendMenu(menu, (ConstStr255Param)"\px");
		SetMenuItemText(menu, item, title);
		if (s == front) CheckItem(menu, item, true);
	}

	// dim the menu title when there are no windows
	int enabled = count > 0;
	if (enabled != menu_was_enabled)
	{
		if (enabled) EnableItem(menu, 0);
		else DisableItem(menu, 0);
		menu_was_enabled = enabled;
		DrawMenuBar();
	}
}

// Dialogs make themselves the current port, and disposing one leaves the
// current port pointing at freed memory, so set it to a terminal window (the
// front one if possible), or the Window Manager's port if there are none.
void set_console_port(void)
{
	struct session* s = front_session();
	if (s == NULL) s = sessions;

	if (s != NULL && s->con.win != NULL)
	{
		SetPort(s->con.win);
	}
	else
	{
		GrafPtr wm_port;
		GetWMgrPort(&wm_port);
		SetPort(wm_port);
	}
}

// draw whatever needs drawing in every terminal window
static void draw_all_sessions(void)
{
	for (struct session* s = sessions; s != NULL; s = s->next)
	{
		BeginUpdate(s->con.win);
		draw_screen(&s->con, &(s->con.win->portRect));
		EndUpdate(s->con.win);
	}
}

// whether InitOpenTransport succeeded and still needs a CloseOpenTransport
static int open_transport_initialized = 0;

const uint8_t ascii_to_control_code[256] = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 27, 28, 29, 30, 31, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};

// maps virtual keycodes to (hopefully) ascii characters
// this will probably be weird for non-letter keypresses
uint8_t keycode_to_ascii[256] = {0};

void generate_key_mapping(void)
{
	// TODO this sucks
	// gets the currently loaded keymap resource
	// passes in the virtual keycode but without any previous state or modifiers
	// ignores the second byte if we're currently using a multibyte lang

	void* kchr = (void*)GetScriptManagerVariable(smKCHRCache);

	for (uint16_t i = 0; i < 256; i++)
	{
		keycode_to_ascii[i] = KeyTranslate(kchr, i, 0) & 0xff;
	}
}

void set_window_title(WindowPtr w, const char* c_name, size_t length)
{
	Str255 pascal_name;
	strncpy((char *) &pascal_name[1], c_name, 254);
	pascal_name[0] = length < 254 ? length : 254;

	SetWTitle(w, pascal_name);
}

// copy a pascal string into a C string
static void pstring_to_c(const char* p, char* out, size_t out_size)
{
	size_t len = PSTRLEN(p);
	if (len >= out_size) len = out_size - 1;
	memcpy(out, p + 1, len);
	out[len] = '\0';
}

// "user@host" (with ":port" if it isn't 22) for a session's connection
static void session_host_label(struct session* s, char* out, size_t out_size)
{
	char host[256], port[256], user[256];
	pstring_to_c(s->hostname, host, sizeof(host));
	pstring_to_c(s->port, port, sizeof(port));
	pstring_to_c(s->username, user, sizeof(user));
	format_host_label(out, out_size, host, port, user);
}

void update_window_title(struct session* s)
{
	char title[256];

	// connected, or was (a cancelled or failed connection doesn't count)
	if (s->state == OPEN || (s->state == DONE && s->hostname[0] != 0))
	{
		session_host_label(s, title, sizeof(title));

		// keep the host in the title after the connection ends, so the
		// window can still be told apart from the others
		if (s->state != OPEN)
		{
			size_t len = strlen(title);
			snprintf(title + len, sizeof(title) - len, " (disconnected)");
		}
	}
	else
	{
		snprintf(title, sizeof(title), "ssheven %s", SSHEVEN_VERSION);
	}

	set_window_title(s->con.win, title, strlen(title));
	update_window_menu();
}

void set_terminal_string(void)
{
	/*
	 * terminal type to send over ssh, determines features etc. some good options:
	 * "vanilla" supports basically nothing
	 * "vt100" just the basics
	 * "xterm" everything
	 * "xterm-mono" everything except color
	 * "xterm-16color" classic 16 ANSI colors only
	 */
	switch (prefs.display_mode)
	{
		case FASTEST:
			prefs.terminal_string = "xterm-mono";
			break;
		case COLOR:
			prefs.terminal_string = "xterm-16color";
			break;
		default:
			prefs.terminal_string = SSHEVEN_DEFAULT_TERM_STRING;
			break;
	}
}

// append the characters of a pascal string to a C string buffer at position i,
// returning the new position; the length byte is unsigned, so up to 255 chars
static long int append_pstring(char* buffer, long int i, size_t buffer_size, const char* pstring)
{
	size_t len = (unsigned char)pstring[0];
	if ((size_t)i + len >= buffer_size) len = buffer_size - (size_t)i - 1;

	memcpy(buffer + i, pstring + 1, len);
	buffer[i + (long int)len] = '\0';

	return i + (long int)len;
}

int save_prefs(void)
{
	int ok = 1;
	short foundVRefNum = 0;
	long foundDirID = 0;
	FSSpec pref_file;
	short prefRefNum = 0;

	OSType pref_type = 'pref';
	OSType creator_type = 'SSH7';

	// find the preferences folder on the system disk, create folder if needed
	OSErr e = FindFolder(kOnSystemDisk, kPreferencesFolderType, kCreateFolder, &foundVRefNum, &foundDirID);
	if (e != noErr) ok = 0;

	// make an FSSpec for the new file we want to make
	if (ok)
	{
		e = FSMakeFSSpec(foundVRefNum, foundDirID, (ConstStr255Param)PREFERENCES_FILENAME, &pref_file);

		// if the file exists, delete it
		if (e == noErr) FSpDelete(&pref_file);

		// and then make it
		e = FSpCreate(&pref_file, creator_type, pref_type, smSystemScript);
		if (e != noErr) ok = 0;
	}

	// open the file
	if (ok)
	{
		e = FSpOpenDF(&pref_file, fsRdWrPerm, &prefRefNum);
		if (e != noErr) ok = 0;
	}

	// write prefs to the file
	if (ok)
	{
		// TODO: choose buffer size more effectively
		size_t write_length = 8192;

		char* output_buffer = malloc(write_length);
		if (output_buffer == NULL)
		{
			FSClose(prefRefNum);
			return 0;
		}
		memset(output_buffer, 0, write_length);

		long int i = snprintf(output_buffer, write_length, "%d\n%d\n", SSHEVEN_VERSION_MAJOR, SSHEVEN_VERSION_MINOR);
		i += snprintf(output_buffer+i, write_length-i, "%d\n%d\n%d\n%d\n%d\n",
				(int)prefs.auth_type,
				(int)prefs.display_mode,
				(int)prefs.fg_color, (int)prefs.bg_color, (int)prefs.font_size);

		i = append_pstring(output_buffer, i, write_length, prefs.hostname);
		i += snprintf(output_buffer+i, write_length-i, "\n");

		i = append_pstring(output_buffer, i, write_length, prefs.username);
		i += snprintf(output_buffer+i, write_length-i, "\n");

		i = append_pstring(output_buffer, i, write_length, prefs.port);
		i += snprintf(output_buffer+i, write_length-i, "\n");

		if (prefs.privkey_path && prefs.privkey_path[0] != '\0')
		{
			i += snprintf(output_buffer+i, write_length-i, "%s\n%s\n", prefs.privkey_path, prefs.pubkey_path);
		}
		else
		{
			i += snprintf(output_buffer+i, write_length-i, "\n\n");
		}

		// newer settings go after the original ones, so older files still load
		i += snprintf(output_buffer+i, write_length-i, "%d\n", prefs.audible_bell ? 1 : 0);

		// tell it to write all bytes
		long int bytes = i;
		e = FSWrite(prefRefNum, &bytes, output_buffer);
		// FSWrite sets bytes to the actual number of bytes written

		if (e != noErr || (bytes != i)) ok = 0;

		free(output_buffer);
	}

	// close the file
	if (prefRefNum != 0)
	{
		e = FSClose(prefRefNum);
		if (e != noErr) ok = 0;
	}

	return ok;
}

// check if the main device is black and white
int detect_color_screen(void)
{
	return TestDeviceAttribute(GetMainDevice(), gdDevType);
}

void init_prefs(void)
{
	memset(&prefs, 0, sizeof(prefs));

	// initialize everything to a safe default
	prefs.major_version = SSHEVEN_VERSION_MAJOR;
	prefs.minor_version = SSHEVEN_VERSION_MINOR;

	memset(&(prefs.hostname), 0, 514);
	memset(&(prefs.username), 0, 257);
	memset(&(prefs.password), 0, 257);
	memset(&(prefs.port), 0, 257);

	// default port: 22
	prefs.port[0] = 2;
	prefs.port[1] = '2';
	prefs.port[2] = '2';

	prefs.pubkey_path = "";
	prefs.privkey_path = "";
	prefs.terminal_string = SSHEVEN_DEFAULT_TERM_STRING;
	prefs.auth_type = USE_PASSWORD;
	prefs.display_mode = detect_color_screen() ? COLOR : FASTEST;
	prefs.fg_color = blackColor;
	prefs.bg_color = whiteColor;
	prefs.font_size = 9;
	prefs.audible_bell = 1;

	prefs.loaded_from_file = 0;
}

// copy line n (counting from 0) of a preferences file into out, keeping at most
// out_size - 1 characters and adding a null; returns 0 if there is no line n
short qd_color_to_menu_item(int qd_color);
short font_size_to_menu_item(int font_size);

static int get_prefs_line(const char* buffer, int n, char* out, size_t out_size)
{
	const char* p = buffer;

	for (int line = 0; line < n; line++)
	{
		p = strchr(p, '\n');
		if (p == NULL) return 0;
		p++;
	}

	if (*p == '\0') return 0;

	size_t len = strcspn(p, "\n");
	if (len > out_size - 1) len = out_size - 1;

	memcpy(out, p, len);
	out[len] = '\0';

	return 1;
}

void load_prefs(void)
{
	// now try to load preferences from the file
	short foundVRefNum = 0;
	long foundDirID = 0;
	FSSpec pref_file;
	short prefRefNum = 0;

	// find the preferences folder on the system disk
	OSErr e = FindFolder(kOnSystemDisk, kPreferencesFolderType, kDontCreateFolder, &foundVRefNum, &foundDirID);
	if (e != noErr) return;

	// make an FSSpec for the preferences file location and check if it exists
	// TODO: if I just put PREFERENCES_FILENAME it doesn't work, wtf
	e = FSMakeFSSpec(foundVRefNum, foundDirID, (ConstStr255Param)"\pssheven Preferences", &pref_file);

	if (e == fnfErr) // file not found, nothing to load
	{
		return;
	}
	else if (e != noErr) return;

	e = FSpOpenDF(&pref_file, fsCurPerm, &prefRefNum);
	if (e != noErr) return;

	// actually read and parse the file
	long buffer_size = 8192;
	char* buffer = NULL;
	buffer = malloc((size_t)buffer_size + 1); // room for a null after a full read
	char* privkey_path = malloc(2048);
	char* pubkey_path = malloc(2048);

	// not enough memory: keep the defaults
	if (buffer == NULL || privkey_path == NULL || pubkey_path == NULL)
	{
		free(buffer);
		free(privkey_path);
		free(pubkey_path);
		FSClose(prefRefNum);
		return;
	}

	prefs.privkey_path = privkey_path;
	prefs.pubkey_path = pubkey_path;
	prefs.pubkey_path[0] = '\0';
	prefs.privkey_path[0] = '\0';

	prefs.hostname[0] = 0;
	prefs.hostname[1] = 0;
	prefs.username[0] = 0;
	prefs.username[1] = 0;
	prefs.port[0] = 0;
	prefs.port[1] = 0;

	// eofErr just means the file is shorter than the buffer
	e = FSRead(prefRefNum, &buffer_size, (void*)buffer);
	if (e != noErr && e != eofErr) buffer_size = 0;
	if (buffer_size < 0) buffer_size = 0;
	FSClose(prefRefNum);

	// last byte of a string must be null before sscanf and friends
	buffer[buffer_size] = 0;

	// check the version (first two numbers)
	int items_got = sscanf(buffer, "%d\n%d", &prefs.major_version, &prefs.minor_version);
	if (items_got != 2) {
		if (buffer) free(buffer);
		return;
	}

	// only load a prefs file if the saved version number matches ours
	if ((prefs.major_version == SSHEVEN_VERSION_MAJOR) && (prefs.minor_version == SSHEVEN_VERSION_MINOR))
	{
		prefs.loaded_from_file = 1;
		items_got = sscanf(buffer, "%d\n%d\n%d\n%d\n%d\n%d\n%d",
				&prefs.major_version, &prefs.minor_version,
				(int*)&prefs.auth_type,
				(int*)&prefs.display_mode,
				(int*)&prefs.fg_color, (int*)&prefs.bg_color, (int *)&prefs.font_size);

		// read the text settings line by line: any of them can be empty, which
		// would stop sscanf and lose every setting after it
		get_prefs_line(buffer, 7, prefs.hostname+1, 256);
		get_prefs_line(buffer, 8, prefs.username+1, 256);
		get_prefs_line(buffer, 9, prefs.port+1, 256);
		get_prefs_line(buffer, 10, prefs.privkey_path, 2048);
		get_prefs_line(buffer, 11, prefs.pubkey_path, 2048);

		// added after 0.9.0; older files don't have it, so keep the default
		char bell_line[16];
		if (get_prefs_line(buffer, 12, bell_line, sizeof(bell_line)))
		{
			prefs.audible_bell = (atoi(bell_line) != 0);
		}

		// a damaged file mustn't give settings that break drawing (a zero
		// font size would divide by zero when resizing)
		if (font_size_to_menu_item(prefs.font_size) == 1) prefs.font_size = 9;
		if (prefs.display_mode != FASTEST && prefs.display_mode != COLOR) prefs.display_mode = FASTEST;
		if (prefs.auth_type != USE_KEY && prefs.auth_type != USE_PASSWORD) prefs.auth_type = USE_PASSWORD;
		if (qd_color_to_menu_item(prefs.fg_color) == 1 && prefs.fg_color != blackColor) prefs.fg_color = blackColor;
		if (qd_color_to_menu_item(prefs.bg_color) == 1 && prefs.bg_color != blackColor) prefs.bg_color = whiteColor;

		// add the size for the pascal strings
		prefs.hostname[0] = (unsigned char)strlen(prefs.hostname+1);
		prefs.username[0] = (unsigned char)strlen(prefs.username+1);
		prefs.port[0] = (unsigned char)strlen(prefs.port+1);

		set_terminal_string();
	}
	else
	{
		prefs.major_version = SSHEVEN_VERSION_MAJOR;
		prefs.minor_version = SSHEVEN_VERSION_MINOR;
	}

	if (buffer) free(buffer);
}

// borrowed from Retro68 sample code
// draws the "default" indicator around a button
pascal void ButtonFrameProc(DialogRef dlg, DialogItemIndex itemNo)
{
	DialogItemType type;
	Handle itemH;
	Rect box;

	GetDialogItem(dlg, 1, &type, &itemH, &box);
	InsetRect(&box, -4, -4);
	PenSize(3, 3);
	FrameRoundRect(&box, 16, 16);
}

void display_about_box(void)
{
	DialogRef about = GetNewDialog(DLOG_ABOUT, 0, (WindowPtr)-1);
	if (about == NULL) return;

	UpdateDialog(about, about->visRgn);

	while (!Button()) YieldToAnyThread();
	while (Button()) YieldToAnyThread();

	FlushEvents(everyEvent, 0);
	DisposeWindow(about);
	set_console_port();
}

void ssh_paste(struct session* s)
{
	if (s == NULL) return;

	// GetScrap requires a handle, not a raw buffer
	// it will increase the size of the handle if needed
	Handle buf = NewHandle(256);
	if (buf == NULL) return;

	long r = GetScrap(buf, 'TEXT', 0);

	if (r > 0)
	{
		// sending allocates memory, which could move an unlocked handle
		HLock(buf);
		ssh_write_all(s, *buf, (size_t)r);
		HUnlock(buf);
	}

	DisposeHandle(buf);
}

void ssh_copy(struct session* s)
{
	if (s == NULL) return;

	char* selection = NULL;
	size_t len = get_selection(&s->con, &selection);
	if (selection == NULL || len == 0)
	{
		free(selection);
		return;
	}

	OSStatus e = ZeroScrap();
	if (e != noErr) printf_i(s, "Failed to ZeroScrap!");

	e = PutScrap((unsigned long)len, 'TEXT', selection);
	if (e != noErr) printf_i(s, "Failed to PutScrap!");

	free(selection);
}

short qd_color_to_menu_item(int qd_color)
{
	switch (qd_color)
	{
		case blackColor: return 1;
		case redColor: return 2;
		case greenColor: return 3;
		case yellowColor: return 4;
		case blueColor: return 5;
		case magentaColor: return 6;
		case cyanColor: return 7;
		case whiteColor: return 8;
		default: return 1;
	}
}

int menu_item_to_qd_color(int menu_item)
{
	switch (menu_item)
	{
		case 1: return blackColor;
		case 2: return redColor;
		case 3: return greenColor;
		case 4: return yellowColor;
		case 5: return blueColor;
		case 6: return magentaColor;
		case 7: return cyanColor;
		case 8: return whiteColor;
		default: return 1;
	}
}

short font_size_to_menu_item(int font_size)
{
	switch (font_size)
	{
		case 9:  return 1;
		case 10: return 2;
		case 12: return 3;
		case 14: return 4;
		case 18: return 5;
		case 24: return 6;
		case 36: return 7;
		default: return 1;
	}
}

short menu_item_to_font_size(int menu_item)
{
	switch (menu_item)
	{
		case 1:  return 9;
		case 2:  return 10;
		case 3:  return 12;
		case 4:  return 14;
		case 5:  return 18;
		case 6:  return 24;
		case 7:  return 36;
		default: return 9;
	}
}

void preferences_window(void)
{
	DialogPtr dlg = GetNewDialog(DLOG_PREFERENCES, 0, (WindowPtr)-1);
	if (dlg == NULL) return;
	InitCursor();

	// select all text in dialog item 4 (the hostname one)
	//SelectDialogItemText(dlg, 4, 0, 32767);

	DialogItemType type;
	Handle itemH;
	Rect box;

	// draw default button indicator around the connect button
	GetDialogItem(dlg, 2, &type, &itemH, &box);
	SetDialogItem(dlg, 2, type, (Handle)NewUserItemUPP(&ButtonFrameProc), &box);

	// get the handles for each menu, set to current prefs value
	ControlHandle term_type_menu;
	GetDialogItem(dlg, 6, &type, &itemH, &box);
	term_type_menu = (ControlHandle)itemH;
	SetControlValue(term_type_menu, (short)(prefs.display_mode + 1));

	ControlHandle bg_color_menu;
	GetDialogItem(dlg, 7, &type, &itemH, &box);
	bg_color_menu = (ControlHandle)itemH;
	SetControlValue(bg_color_menu, qd_color_to_menu_item(prefs.bg_color));

	ControlHandle fg_color_menu;
	GetDialogItem(dlg, 8, &type, &itemH, &box);
	fg_color_menu = (ControlHandle)itemH;
	SetControlValue(fg_color_menu, qd_color_to_menu_item(prefs.fg_color));

	ControlHandle font_size_menu;
	GetDialogItem(dlg, 10, &type, &itemH, &box);
	font_size_menu = (ControlHandle)itemH;
	SetControlValue(font_size_menu, font_size_to_menu_item(prefs.font_size));

	ControlHandle bell_checkbox;
	GetDialogItem(dlg, 12, &type, &itemH, &box);
	bell_checkbox = (ControlHandle)itemH;
	SetControlValue(bell_checkbox, prefs.audible_bell ? 1 : 0);

	// let the modalmanager do everything
	// stop on ok or cancel
	short item;
	do {
		ModalDialog(NULL, &item);

		// checkboxes don't toggle themselves
		if (item == 12) SetControlValue(bell_checkbox, !GetControlValue(bell_checkbox));
	} while(item != 1 && item != 11);

	// save if OK'd
	if (item == 1)
	{
		// read menu values into prefs
		prefs.display_mode = GetControlValue(term_type_menu) - 1;
		prefs.audible_bell = GetControlValue(bell_checkbox);

		// TODO: don't save colors, make it take effect immediately
		int save_bg = prefs.bg_color;
		int save_fg = prefs.fg_color;

		prefs.bg_color = menu_item_to_qd_color(GetControlValue(bg_color_menu));
		prefs.fg_color = menu_item_to_qd_color(GetControlValue(fg_color_menu));
		short new_font_size = menu_item_to_font_size(GetControlValue(font_size_menu));

		// resize window if font size changed
		if (new_font_size != prefs.font_size)
		{
			prefs.font_size = new_font_size;
			for (struct session* s = sessions; s != NULL; s = s->next) font_size_change(&s->con);
		}

		save_prefs();

		prefs.bg_color = save_bg;
		prefs.fg_color = save_fg;

		// TODO: make this actually fix all colors in vterm
		for (struct session* s = sessions; s != NULL; s = s->next) update_console_colors(&s->con);
	}

	// clean it up
	DisposeDialog(dlg);
	set_console_port();
	FlushEvents(everyEvent, 0);
}

// not enough memory for another window: say so in the front one, if any
static void no_memory_for_window(void)
{
	SysBeep(10);

	struct session* front = front_session();
	if (front != NULL) printf_i(front, "\r\nNot enough memory for another window.\r\n");
}

// File > New Window
static void new_window(void)
{
	struct session* s = new_session();

	if (s == NULL)
	{
		no_memory_for_window();
		return;
	}

	printf_i(s, "Choose Connect... from the File menu (Command-K) to connect.\r\n");
}

// File > Connect... (ask_host) or a saved host: connect in the front window,
// or in a new one if the front window is connecting or connected already
static void connect_front(int ask_host)
{
	struct session* s = front_session();
	int opened_window = 0;

	if (s == NULL || read_thread_running(s))
	{
		s = new_session();
		if (s == NULL)
		{
			no_memory_for_window();
			return;
		}
		opened_window = 1;
	}

	int cancelled = 0;
	int ok = start_connection(s, ask_host, &cancelled);

	// a window opened just for this goes away again if the dialog was
	// cancelled; one that failed stays open to show why
	if (!ok && cancelled && opened_window) close_session(s);
	else if (!ok) disconnect(s);
}

// for the close alert: Return and Enter choose Close, Escape and Command-period
// choose Cancel, flashing the button like a click
static pascal Boolean close_alert_filter(DialogPtr dlog, EventRecord* event, short* item_hit)
{
	if (event->what != keyDown && event->what != autoKey) return false;

	char c = (char)(event->message & charCodeMask);
	short item = 0;

	if (c == kReturnCharCode || c == kEnterCharCode) item = 1;
	else if (c == kEscapeCharCode || (c == '.' && (event->modifiers & cmdKey))) item = 2;
	else return false;

	DialogItemType type;
	Handle h;
	Rect box;
	unsigned long ticks;

	GetDialogItem(dlog, item, &type, &h, &box);
	HiliteControl((ControlHandle)h, kControlButtonPart);
	Delay(8, &ticks);
	HiliteControl((ControlHandle)h, 0);

	*item_hit = item;
	return true;
}

// File > Close Window, or the close box: asks first if the window is
// connecting or connected, then disconnects and closes it
static void close_window(WindowPtr w)
{
	struct session* s = session_for_window(w);
	if (s == NULL) return;

	if (read_thread_running(s))
	{
		char label[256];
		Str255 plabel;

		session_host_label(s, label, sizeof(label));
		size_t len = strlen(label);
		if (len > 255) len = 255;
		plabel[0] = (unsigned char)len;
		memcpy(plabel + 1, label, len);

		ParamText(plabel, (ConstStr255Param)"\p", (ConstStr255Param)"\p", (ConstStr255Param)"\p");
		static ModalFilterUPP filter = NULL;
		if (filter == NULL) filter = NewModalFilterUPP(close_alert_filter);

		short item = CautionAlert(ALRT_CLOSE, filter);
		set_console_port();

		// 1 is Close, 2 is Cancel
		if (item != 1) return;

		// the connection may have ended while the alert was up; closing is
		// still what was asked for
		s = session_for_window(w);
		if (s == NULL) return;
	}

	close_session(s);
}

// File > Disconnect: also cancels a connection that's still being made
static void disconnect_front(void)
{
	struct session* s = front_session();
	if (s != NULL && read_thread_running(s)) disconnect(s);
}

// returns 1 if quit selected, else 0
int process_menu_select(long result)
{
	int exit = 0;
	int16_t menu = ((result & 0xFFFF0000) >> 16);
	int16_t item = (result & 0x0000FFFF);
	Str255 name;

	switch (menu)
	{
		case MENU_APPLE:
			if (item == 1)
			{
				display_about_box();
			}
			else
			{
				GetMenuItemText(GetMenuHandle(menu), item, name);
				OpenDeskAcc(name);
			}
			break;

		case MENU_FILE:
			if (item == 1) new_window();
			if (item == 2) connect_front(1);
			if (item == 3) disconnect_front();
			if (item == 4) close_window(FrontWindow());
			if (item == 6) preferences_window();
			if (item == 8) exit = 1;
			break;

		case MENU_EDIT:
			if (item == 4) ssh_copy(front_session());
			if (item == 5) ssh_paste(front_session());
			break;

		case MENU_HOSTS:
		case MENU_HOSTS_REMOVE:
			// choosing a saved host puts it in prefs
			if (hosts_menu_select(menu, item)) connect_front(0);
			break;

		case MENU_WINDOW:
		{
			struct session* s = session_for_window_menu_item(item);
			if (s != NULL) SelectWindow(s->con.win);
			break;
		}

		default:
			break;
	}

	HiliteMenu(0);
	return exit;
}

// whether there's enough memory to resize the terminal to cols x rows: libvterm
// allocates new main and alternate screen buffers, copying from the old ones,
// and doesn't check whether its allocations worked
static int enough_memory_for_size(int cols, int rows)
{
	// a screen cell is about 36 bytes, round up for line info and padding
	long buffer_bytes = (long)cols * (long)rows * 40;
	long reserve = 64 * 1024; // for the network buffers, dialogs and so on

	return MaxBlock() > buffer_bytes + reserve && FreeMem() > 2 * buffer_bytes + reserve;
}

void resize_con_window(struct session* s, EventRecord event)
{
	struct ssheven_console* con = &s->con;
	WindowPtr eventWin = con->win;

	clear_selection(con);
	SetPort(eventWin);

	// TODO: put this somewhere else
	// limits on window size
	// top = min vertical
	// bottom = max vertical
	// left = min horizontal
	// right = max horizontal
	Rect window_limits = { .top = con->cell_height*2 + 2,
		.bottom = con->cell_height*100 + 2,
		.left = con->cell_width*10 + 4,
		.right = con->cell_width*200 + 4 };

	long growResult = GrowWindow(eventWin, event.where, &window_limits);

	if (growResult != 0)
	{
		int height = growResult >> 16;
		int width = growResult & 0xFFFF;

		// 'snap' to a size that won't have extra pixels not in a cell
		short next_height = height - ((height - 4) % con->cell_height);
		short next_width = width - ((width - 4) % con->cell_width);

		short next_size_x = (next_width - 4)/con->cell_width;
		short next_size_y = (next_height - 2)/con->cell_height;

		if (!enough_memory_for_size(next_size_x, next_size_y))
		{
			SysBeep(10); // not enough memory, keep the current size
			return;
		}

		SizeWindow(eventWin, next_width, next_height, true);
		EraseRect(&(con->win->portRect));
		InvalRect(&(con->win->portRect));

		con->size_x = next_size_x;
		con->size_y = next_size_y;

		vterm_set_size(con->vterm, con->size_y, con->size_x);

		// the session's network thread tells the server, if connected
		s->pty_resize_pending = 1;
	}
}

int handle_keypress(EventRecord* event)
{
	unsigned char c = event->message & charCodeMask;

	// keys go to the front terminal window
	struct session* s = front_session();

	// if we have a key and command, and it's not autorepeating
	if (c && event->what != autoKey && event->modifiers & cmdKey)
	{
		switch (c)
		{
			case 'n':
				new_window();
				break;
			case 'k':
				connect_front(1);
				break;
			case 'w':
				close_window(FrontWindow());
				break;
			case 'd':
				disconnect_front();
				break;
			case '1': case '2': case '3': case '4': case '5':
			case '6': case '7': case '8': case '9':
				// saved hosts in the Hosts menu
				if (hosts_shortcut((char)c)) connect_front(0);
				break;
			case 'q':
				return 1;
				break;
			case 'v':
				ssh_paste(s);
				break;
			case 'c':
				ssh_copy(s);
				break;
			default:
				break;
		}
	}
	else if (c && s != NULL)
	{
		// get the unmodified version of the keypress
		uint8_t unmodified_key = keycode_to_ascii[(event->message & keyCodeMask)>>8];

		// send keys from a local byte: the network buffers only exist while
		// connected (ssh_write ignores keys when we aren't)
		char key;

		// if we have a control code for this key
		if (event->modifiers & controlKey && ascii_to_control_code[unmodified_key] != 255)
		{
			key = (char)ascii_to_control_code[unmodified_key];
			ssh_write(s, &key, 1);
		}
		else
		{
			// if we have alt and the character would be printable ascii, use it
			if (event->modifiers & optionKey && c >= 32 && c <= 126)
			{
				key = (char)c;
				ssh_write(s, &key, 1);
			}
			else
			{
				// otherwise manually send an escape if we have alt held
				if (event->modifiers & optionKey)
				{
					key = '\e';
					ssh_write(s, &key, 1);
				}

				if (key_to_vterm[c] != VTERM_KEY_NONE)
				{
					// doesn't seem like vterm does modifiers properly, so don't bother
					vterm_keyboard_key(s->con.vterm, key_to_vterm[c], VTERM_MOD_NONE);
				}
				else
				{
					key = (char)(event->modifiers & optionKey ? unmodified_key : c);
					ssh_write(s, &key, 1);
				}
			}
		}
	}

	return 0;
}

void event_loop(void)
{
	int exit_event_loop = 0;
	EventRecord event;
	WindowPtr eventWin;
	Point local_mouse_position;

	// the session a click started in, so the button going up goes there too
	struct session* mouse_session = NULL;

	// maximum length of time to sleep (in ticks)
	// GetCaretTime gets the number of ticks between system caret on/off time
	unsigned long sleep_time = GetCaretTime() / 4;

	do
	{
		// wait to get a GUI event
		while (!WaitNextEvent(everyEvent, &event, sleep_time, NULL))
		{
			YieldToAnyThread();

			// only the front window's cursor blinks
			struct session* front = front_session();
			if (front != NULL) check_cursor(&front->con);

			draw_all_sessions();
		}

		// might need to toggle our cursor even if we got an event
		struct session* front = front_session();
		if (front != NULL) check_cursor(&front->con);

		// handle any GUI events
		switch (event.what)
		{
			case updateEvt:
			{
				eventWin = (WindowPtr)event.message;
				struct session* s = session_for_window(eventWin);
				BeginUpdate(eventWin);
				// only terminal windows are ours to draw; for anything else,
				// just clear the update so it doesn't keep coming back
				if (s != NULL) draw_screen(&s->con, &(eventWin->portRect));
				EndUpdate(eventWin);
				break;
			}

			case activateEvt:
			{
				struct session* s = session_for_window((WindowPtr)event.message);
				if (s != NULL) console_activate(&s->con, (event.modifiers & activeFlag) != 0);

				// the menus follow the front window
				update_menus();
				break;
			}

			case keyDown:
			case autoKey: // autokey means we're repeating a held down key event
				exit_event_loop = handle_keypress(&event);
				break;

			case mouseDown:
			{
				short part = FindWindow(event.where, &eventWin);
				struct session* s = session_for_window(eventWin);

				switch (part)
				{
					case inDrag:
						// allow the window to be dragged anywhere on any monitor
						DragWindow(eventWin, event.where, &(*(GetGrayRgn()))->rgnBBox);
						break;

					case inGrow:
						if (s != NULL) resize_con_window(s, event);
						break;

					case inGoAway:
						if (TrackGoAway(eventWin, event.where)) close_window(eventWin);
						break;

					case inMenuBar:
						exit_event_loop = process_menu_select(MenuSelect(event.where));
						break;

					case inSysWindow:
						// is this system6 relevant only???
						SystemClick(&event, eventWin);
						break;

					case inContent:
						if (eventWin != FrontWindow())
						{
							// the first click just brings a window to the front
							SelectWindow(eventWin);
						}
						else if (s != NULL)
						{
							SetPort(eventWin);
							GetMouse(&local_mouse_position);
							mouse_click(&s->con, local_mouse_position, true);
							mouse_session = s;
						}
						break;
				}
				break;
			}

			case mouseUp:
				// only tell the console to lift the mouse if we clicked through it
				if (mouse_session != NULL && session_for_window(mouse_session->con.win) == mouse_session
					&& mouse_session->con.mouse_state)
				{
					SetPort(mouse_session->con.win);
					GetMouse(&local_mouse_position);
					mouse_click(&mouse_session->con, local_mouse_position, false);
				}
				mouse_session = NULL;
				break;
		}

		YieldToAnyThread();
	} while (!exit_event_loop);
}

// from the ATS password sample code
pascal Boolean TwoItemFilter(DialogPtr dlog, EventRecord *event, short *itemHit)
{
	DialogPtr evtDlog;
	short selStart, selEnd;
	long unsigned ticks;
	Handle itemH;
	DialogItemType type;
	Rect box;

	// TODO: this should be declared somewhere? include it?
	unsigned long kVisualDelay = 8;

	if (event->what == keyDown || event->what == autoKey)
	{
		char c = event->message & charCodeMask;
		switch (c)
		{
			case kEnterCharCode: // select the ok button
			case kReturnCharCode: // we have to manually blink it...
			case kLineFeedCharCode:
				GetDialogItem(dlog, 1, &type, &itemH, &box);
				HiliteControl((ControlHandle)(itemH), kControlButtonPart);
				Delay(kVisualDelay, &ticks);
				HiliteControl((ControlHandle)(itemH), 1);
				*itemHit = 1;
				return true;

			case kTabCharCode: // cancel out tab events
				event->what = nullEvent;
				return false;

			case kEscapeCharCode: // hit cancel on esc or cmd-period
			case '.':
				if ((event->modifiers & cmdKey) || c == kEscapeCharCode)
				{
					GetDialogItem(dlog, 6, &type, &itemH, &box);
					HiliteControl((ControlHandle)(itemH), kControlButtonPart);
					Delay(kVisualDelay, &ticks);
					HiliteControl((ControlHandle)(itemH), 6);
					*itemHit = 6;
					return true;
				}
				__attribute__ ((fallthrough)); // fall through in case of a plain '.'

			default: // TODO: this is dumb and assumes everything else is a valid text character
				selStart = (**((DialogPeek)dlog)->textH).selStart; // Get the selection in the visible item
				selEnd = (**((DialogPeek)dlog)->textH).selEnd;
				SelectDialogItemText(dlog, 5, selStart, selEnd); // Select text in invisible item
				DialogSelect(event, &evtDlog, itemHit); // Input key
				SelectDialogItemText(dlog, 4, selStart, selEnd); // Select same area in visible item
				if ((event->message & charCodeMask) != kBackspaceCharCode) // If it's not a backspace (backspace is the only key that can affect both the text and the selection- thus we need to process it in both fields, but not change it for the hidden field.
					event->message = 0xa5; // Replace with character to use (the bullet)
				DialogSelect(event, &evtDlog, itemHit); // Put in fake character
				return true;

			case kLeftArrowCharCode:
			case kRightArrowCharCode:
			case kUpArrowCharCode:
			case kDownArrowCharCode:
			case kHomeCharCode:
			case kEndCharCode:
				return false; // don't handle them
		}
	}

	return false; // pass on other (non-keypress) events
}

// from the ATS password sample code
// 1 for ok, 0 for cancel
int password_dialog(short dialog_resource)
{
	int ret = 1;

	DialogPtr dlog;
	Handle itemH;
	short item;
	Rect box;
	DialogItemType type;

	dlog = GetNewDialog(dialog_resource, 0, (WindowPtr) - 1);
	if (dlog == NULL) return 0;

	// draw default button indicator around the connect button
	GetDialogItem(dlog, 2, &type, &itemH, &box);
	SetDialogItem(dlog, 2, type, (Handle)NewUserItemUPP(&ButtonFrameProc), &box);

	do {
		ModalDialog(NewModalFilterUPP(TwoItemFilter), &item);
	} while (item != 1 && item != 6); // until OK or cancel

	if (6 == item) ret = 0;

	// read out of the hidden text box
	GetDialogItem(dlog, 5, &type, &itemH, &box);
	GetDialogItemText(itemH, (unsigned char*)prefs.password);
	prefs.password[PSTRLEN(prefs.password) + 1] = '\0'; // set C null at end of pstring
	prefs.auth_type = USE_PASSWORD;

	DisposeDialog(dlog);
	set_console_port();

	return ret;
}

// derived from More Files sample code
OSErr
FSpPathFromLocation(
FSSpec *spec,		/* The location we want a path for. */
int *length,		/* Length of the resulting path. */
Handle *fullPath)		/* Handle to path. */
{
	OSErr err;
	FSSpec tempSpec;
	CInfoPBRec pb;

	*fullPath = NULL;

	/* 
	* Make a copy of the input FSSpec that can be modified.
	*/
	BlockMoveData(spec, &tempSpec, sizeof(FSSpec));

	if (tempSpec.parID == fsRtParID) {
		/*
		* The object is a volume.  Add a colon to make it a full
		* pathname.  Allocate a handle for it and we are done.
		*/
		tempSpec.name[0] += 2;
		tempSpec.name[tempSpec.name[0] - 1] = ':';
		tempSpec.name[tempSpec.name[0]] = '\0';

		err = PtrToHand(&tempSpec.name[1], fullPath, tempSpec.name[0]);
	} else {
		/* 
		* The object isn't a volume.  Is the object a file or a directory? 
		*/
		pb.dirInfo.ioNamePtr = tempSpec.name;
		pb.dirInfo.ioVRefNum = tempSpec.vRefNum;
		pb.dirInfo.ioDrDirID = tempSpec.parID;
		pb.dirInfo.ioFDirIndex = 0;
		err = PBGetCatInfoSync(&pb);

		if ((err == noErr) || (err == fnfErr)) {
			/*
			* If the file doesn't currently exist we start over.  If the
			* directory exists everything will work just fine.  Otherwise we
			* will just fail later.  If the object is a directory, append a
			* colon so full pathname ends with colon.
			*/
			if (err == fnfErr) {
			BlockMoveData(spec, &tempSpec, sizeof(FSSpec));
			} else if ( (pb.hFileInfo.ioFlAttrib & ioDirMask) != 0 ) {
			tempSpec.name[0] += 1;
			tempSpec.name[tempSpec.name[0]] = ':';
			}

			/* 
			* Create a new Handle for the object - make it a C string
			*/
			tempSpec.name[0] += 1;
			tempSpec.name[tempSpec.name[0]] = '\0';
			err = PtrToHand(&tempSpec.name[1], fullPath, tempSpec.name[0]);
			if (err == noErr) {
				/* 
				* Get the ancestor directory names - loop until we have an
				* error or find the root directory.
				*/
				pb.dirInfo.ioNamePtr = tempSpec.name;
				pb.dirInfo.ioVRefNum = tempSpec.vRefNum;
				pb.dirInfo.ioDrParID = tempSpec.parID;
				do {
					pb.dirInfo.ioFDirIndex = -1;
					pb.dirInfo.ioDrDirID = pb.dirInfo.ioDrParID;
					err = PBGetCatInfoSync(&pb);
					if (err == noErr) {
						/* 
						* Append colon to directory name and add
						* directory name to beginning of fullPath
						*/
						++tempSpec.name[0];
						tempSpec.name[tempSpec.name[0]] = ':';
							
						(void) Munger(*fullPath, 0, NULL, 0, &tempSpec.name[1],
						tempSpec.name[0]);
						err = MemError();
					}
				} while ( (err == noErr) && (pb.dirInfo.ioDrDirID != fsRtDirID) );
			}
		}
	}

	/*
	* On error Dispose the handle, set it to NULL & return the err.
	* Otherwise, set the length & return.
	*/
	if (err == noErr) {
	*length = GetHandleSize(*fullPath) - 1;
	} else {
	if ( *fullPath != NULL ) {
	DisposeHandle(*fullPath);
	}
	*fullPath = NULL;
	*length = 0;
	}

	return err;
}

// asks for a file, and returns its full path as a malloc'd C string, or NULL
// if the user cancelled or something failed
static char* choose_file_path(void)
{
	StandardFileReply reply;
	Handle full_path = NULL;
	int path_length = 0;

	StandardGetFile(NULL, 0, NULL, &reply);

	// the reply's file is only valid if the user picked one
	if (!reply.sfGood) return NULL;

	if (FSpPathFromLocation(&reply.sfFile, &path_length, &full_path) != noErr || full_path == NULL)
	{
		return NULL;
	}

	char* path = malloc((size_t)(path_length+1));
	if (path != NULL)
	{
		memcpy(path, *full_path, (size_t)path_length);
		path[path_length] = '\0';
	}

	DisposeHandle(full_path);
	return path;
}

int key_dialog(void)
{
	// if we don't have a saved pubkey path, ask for one
	if (prefs.pubkey_path == NULL || prefs.pubkey_path[0] == '\0')
	{
		NoteAlert(ALRT_PUBKEY, nil);
		char* path = choose_file_path();

		// if the user hit cancel, 0
		if (path == NULL) return 0;
		prefs.pubkey_path = path;
	}

	// if we don't have a saved privkey path, ask for one
	if (prefs.privkey_path == NULL || prefs.privkey_path[0] == '\0')
	{
		NoteAlert(ALRT_PRIVKEY, nil);
		char* path = choose_file_path();

		// if the user hit cancel, 0
		if (path == NULL) return 0;
		prefs.privkey_path = path;
	}

	// get the key decryption password
	if (!password_dialog(DLOG_KEY_PASSWORD)) return 0;

	prefs.auth_type = USE_KEY;
	return 1;
}

int intro_dialog(void)
{
	DialogPtr dlg = GetNewDialog(DLOG_CONNECT, 0, (WindowPtr)-1);
	if (dlg == NULL) return 0;
	InitCursor();

	DialogItemType type;
	Handle itemH;
	Rect box;

	// draw default button indicator around the connect button
	GetDialogItem(dlg, 2, &type, &itemH, &box);
	SetDialogItem(dlg, 2, type, (Handle)NewUserItemUPP(&ButtonFrameProc), &box);

	// get the handles for each of the text boxes, and load preference data in
	ControlHandle address_text_box;
	GetDialogItem(dlg, 4, &type, &itemH, &box);
	address_text_box = (ControlHandle)itemH;
	SetDialogItemText((Handle)address_text_box, (ConstStr255Param)prefs.hostname);

	// select all text in hostname dialog item
	SelectDialogItemText(dlg, 4, 0, 32767);

	ControlHandle port_text_box;
	GetDialogItem(dlg, 5, &type, &itemH, &box);
	port_text_box = (ControlHandle)itemH;
	SetDialogItemText((Handle)port_text_box, (ConstStr255Param)prefs.port);

	ControlHandle username_text_box;
	GetDialogItem(dlg, 7, &type, &itemH, &box);
	username_text_box = (ControlHandle)itemH;
	SetDialogItemText((Handle)username_text_box, (ConstStr255Param)prefs.username);

	ControlHandle password_radio;
	GetDialogItem(dlg, 9, &type, &itemH, &box);
	password_radio = (ControlHandle)itemH;
	SetControlValue(password_radio, 0);

	ControlHandle key_radio;
	GetDialogItem(dlg, 10, &type, &itemH, &box);
	key_radio = (ControlHandle)itemH;
	SetControlValue(key_radio, 0);

	// recall last-used connection type
	if (prefs.auth_type == USE_PASSWORD)
	{
		SetControlValue(password_radio, 1);
	}
	else
	{
		SetControlValue(key_radio, 1);
	}

	// let the modalmanager do everything
	// stop when the connect button is hit
	short item;
	do {
		ModalDialog(NULL, &item);
		if (item == 9)
		{
			SetControlValue(key_radio, 0);
			SetControlValue(password_radio, 1);
		}
		else if (item == 10)
		{
			SetControlValue(key_radio, 1);
			SetControlValue(password_radio, 0);
		}
	} while(item != 1 && item != 8);

	// copy the text out of the boxes
	memset(&(prefs.hostname), 0, 514); // zero it all to make sure we have a C null terminator
	GetDialogItemText((Handle)address_text_box, (unsigned char*)prefs.hostname);

	// (PSTRLEN: a host name over 127 characters would otherwise give a
	// negative length and write before the buffer)
	GetDialogItemText((Handle)port_text_box, (unsigned char*)prefs.hostname+PSTRLEN(prefs.hostname)+1);
	prefs.hostname[PSTRLEN(prefs.hostname)+1] = ':';

	// save the port the user typed (now after the ':' in prefs.hostname) into
	// prefs.port as a pascal string, keeping a C null terminator after it
	char* port_start = prefs.hostname + PSTRLEN(prefs.hostname) + 2;
	size_t port_len = strlen(port_start);
	if (port_len == 0)
	{
		// no port given (e.g. missing from the preferences file), use the default
		strcpy(port_start, "22");
		port_len = 2;
	}
	if (port_len > 255) port_len = 255;
	memset(&(prefs.port), 0, 257);
	memcpy(prefs.port+1, port_start, port_len);
	prefs.port[0] = (char)port_len;

	GetDialogItemText((Handle)username_text_box, (unsigned char*)prefs.username);
	prefs.username[PSTRLEN(prefs.username) + 1] = '\0';

	int use_password = GetControlValue(password_radio);

	// save updated host prefs
	save_prefs();

	// clean it up
	DisposeDialog(dlg);
	set_console_port();
	FlushEvents(everyEvent, 0);

	// if we hit cancel, 0
	if (item == 8) return 0;

	if (use_password)
	{
		return password_dialog(DLOG_PASSWORD);
	}
	else
	{
		return key_dialog();
	}
}

int safety_checks(struct session* s)
{
	OSStatus err = noErr;

	// check for thread manager
	long int thread_manager_gestalt = 0;
	err = Gestalt(gestaltThreadMgrAttr, &thread_manager_gestalt);

	// bit one is prescence of thread manager
	if (err != noErr || (thread_manager_gestalt & (1 << gestaltThreadMgrPresent)) == 0)
	{
		StopAlert(ALRT_TM, nil);
		printf_i(s, "Thread Manager not available!\r\n");
		return 0;
	}

	// check for Open Transport

	// for some reason, the docs say you shouldn't check for OT via the gestalt
	// in an application, and should just try to init, but checking seems more
	// user-friendly, so...

	long int open_transport_any_version = 0;
	long int open_transport_new_version = 0;
	err = Gestalt(gestaltOpenTpt, &open_transport_any_version);

	if (err != noErr)
	{
		printf_i(s, "Failed to check for Open Transport!\r\n");
		return 0;
	}

	err = Gestalt(gestaltOpenTptVersions, &open_transport_new_version);

	if (err != noErr)
	{
		printf_i(s, "Failed to check for Open Transport!\r\n");
		return 0;
	}

	if (open_transport_any_version == 0 && open_transport_new_version == 0)
	{
		printf_i(s, "Open Transport required but not found!\r\n");
		StopAlert(ALRT_OT, nil);
		return 0;
	}

	if (open_transport_any_version != 0 && open_transport_new_version == 0)
	{
		printf_i(s, "Early version of Open Transport detected!");
		printf_i(s, "  Attempting to continue anyway.\r\n");
	}

	/*NumVersion* ot_version = (NumVersion*) &open_transport_new_version;

	printf_i(s, "Detected Open Transport version: %d.%d.%d\r\n",
		(int)ot_version->majorRev,
		(int)((ot_version->minorAndBugRev & 0xF0) >> 4),
		(int)(ot_version->minorAndBugRev & 0x0F));*/

	// check for CPU type and display warning if it's going to be too slow
	long int cpu_type = 0;
	int cpu_slow = 0;
	int cpu_bad = 0;

	err = Gestalt(gestaltNativeCPUtype, &cpu_type);

	if (err != noErr || cpu_type == 0)
	{
		// earlier than 7.5, need to use other gestalt
		err = Gestalt(gestaltProcessorType, &cpu_type);
		if (err != noErr || cpu_type == 0)
		{
			cpu_slow = 1;
			printf_i(s, "Failed to detect CPU type, continuing anyway.\r\n");
		}
		else
		{
			if (cpu_type <= gestalt68010) cpu_bad = 1;
			if (cpu_type <= gestalt68020) cpu_slow = 1;
		}
	}
	else
	{
		if (cpu_type <= gestaltCPU68010) cpu_bad = 1;
		if (cpu_type <= gestaltCPU68020) cpu_slow = 1;
	}

	// if we don't have at least a 68020, stop
	if (cpu_bad)
	{
		StopAlert(ALRT_CPU_BAD, nil);
		return 0;
	}

	// if we don't have at least a 68030, warn
	if (cpu_slow)
	{
		CautionAlert(ALRT_CPU_SLOW, nil);
	}

	return 1;
}


// enable the File and Edit menu items for the front window's session
void update_menus(void)
{
	struct session* s = front_session();
	MenuHandle file_menu = GetMenuHandle(MENU_FILE);
	MenuHandle edit_menu = GetMenuHandle(MENU_EDIT);

	int running = read_thread_running(s);

	// New Window and Connect... are always available: Connect... uses a new
	// window if the front one is busy
	EnableItem(file_menu, 1);
	EnableItem(file_menu, 2);

	if (running) EnableItem(file_menu, 3);
	else DisableItem(file_menu, 3);

	if (s != NULL) EnableItem(file_menu, 4);
	else DisableItem(file_menu, 4);

	// paste only while logged in
	if (s != NULL && s->state == OPEN) EnableItem(edit_menu, 5);
	else DisableItem(edit_menu, 5);

	hosts_menu_update();
	update_window_menu();
}

// copy the host, login and key settings from prefs (where the Connect and
// password dialogs and the Hosts menu put them) into the session
static int copy_connection_settings(struct session* s)
{
	memcpy(s->hostname, prefs.hostname, sizeof(s->hostname));
	memcpy(s->username, prefs.username, sizeof(s->username));
	memcpy(s->password, prefs.password, sizeof(s->password));
	memcpy(s->port, prefs.port, sizeof(s->port));
	s->auth_type = prefs.auth_type;

	// the password only needs to be kept by the session using it
	memset(prefs.password, 0, sizeof(prefs.password));

	free(s->pubkey_path);
	free(s->privkey_path);
	s->pubkey_path = strdup(prefs.pubkey_path != NULL ? prefs.pubkey_path : "");
	s->privkey_path = strdup(prefs.privkey_path != NULL ? prefs.privkey_path : "");

	return s->pubkey_path != NULL && s->privkey_path != NULL;
}

// the password, or key files and passphrase, for the host in prefs
static int ask_for_credentials(void)
{
	if (prefs.auth_type == USE_PASSWORD) return password_dialog(DLOG_PASSWORD);
	return key_dialog();
}

// ask_host: show the Connect dialog; otherwise connect to the host already in
// prefs (a saved host), asking only for the password
// sets *cancelled if a dialog was cancelled
static int start_connection(struct session* s, int ask_host, int* cancelled)
{
	OSStatus err = noErr;
	int ok = 1;

	// already connecting or connected
	if (read_thread_running(s)) return 1;

	if (!safety_checks(s)) return 0;

	// reset the console if we have any crap from earlier
	if (s->state == DONE) reset_console(&s->con);

	BeginUpdate(s->con.win);
	draw_screen(&s->con, &(s->con.win->portRect));
	EndUpdate(s->con.win);

	if (ask_host)
	{
		ok = intro_dialog();
	}
	else
	{
		char label[300];
		format_current_host_label(label, sizeof(label));
		printf_i(s, "Connecting to %s\r\n", label);

		save_prefs(); // so the Connect dialog shows this host next time
		ok = ask_for_credentials();
	}

	if (!ok)
	{
		*cancelled = 1;
		printf_i(s, "Cancelled, not connecting.\r\n");
	}

	if (ok && !copy_connection_settings(s))
	{
		printf_i(s, "Not enough memory to connect.\r\n");
		ok = 0;
	}

	// Open Transport is started on the first connection, and stays open
	// until quitting (every connection shares it)
	if (ok && !open_transport_initialized)
	{
		if (InitOpenTransport() != noErr)
		{
			printf_i(s, "Failed to initialize Open Transport.\r\n");
			ok = 0;
		}
		else
		{
			open_transport_initialized = 1;
		}
	}

	if (ok)
	{
		s->ssh.recv_buffer = OTAllocMem(SSHEVEN_BUFFER_SIZE);

		if (s->ssh.recv_buffer == NULL)
		{
			printf_i(s, "Failed to allocate network data buffers.\r\n");
			ok = 0;
		}
	}

	// create the network read/print thread
	s->command = WAIT;
	s->thread = kNoThreadID;

	if (ok)
	{
		err = NewThread(kCooperativeThread, read_thread, s, 100000, kCreateIfNeeded, NULL, &s->thread);

		if (err != noErr || s->thread == kNoThreadID)
		{
			printf_i(s, "Failed to create network read thread.\r\n");
			s->thread = kNoThreadID;
			ok = 0;
		}
		else
		{
			// the thread doesn't run until we yield
			s->state = CONNECTING;
		}
	}

	// if we got the thread, tell it to begin operation
	if (ok) s->command = READ;

	update_menus();

	return ok;
}

void disconnect(struct session* s)
{
	// the read thread calls this as it finishes, and the main thread calls it
	// to stop the read thread
	ThreadID current = kNoThreadID;
	int on_read_thread = s->thread != kNoThreadID
		&& GetCurrentThread(&current) == noErr
		&& current == s->thread;

	// tell the read thread to finish
	s->command = EXIT;

	if (!on_read_thread && read_thread_running(s))
	{
		// while connecting, the read thread may be waiting in a synchronous
		// Open Transport call (looking up or connecting to the host), which
		// won't notice EXIT: cancel it
		if (s->state == CONNECTING && s->ssh.endpoint != kOTInvalidEndpointRef)
		{
			OTCancelSynchronousCalls(s->ssh.endpoint, kOTCanceledErr);
		}

		// let it run until it has closed the connection and returned (it
		// calls disconnect() itself on the way out); freeing anything before
		// then would pull memory out from under it
		while (read_thread_running(s))
		{
			draw_all_sessions();
			YieldToAnyThread();
		}
	}

	if (s->ssh.recv_buffer != NULL)
	{
		OTFreeMem(s->ssh.recv_buffer);
		s->ssh.recv_buffer = NULL;
	}

	// the read thread closes the endpoint; if one is somehow left over,
	// CloseOpenTransport closes it when quitting
	s->ssh.endpoint = kOTInvalidEndpointRef;

	// the password isn't needed any more
	memset(s->password, 0, sizeof(s->password));

	update_menus();
	update_window_title(s);
}

// a new terminal window, with its own session; NULL if there isn't enough memory
struct session* new_session(void)
{
	// a window's terminal and connection take several hundred KB (screen
	// buffers, network thread stack, encryption); libvterm doesn't check its
	// allocations, so make sure there's room first
	if (MaxBlock() < 512L * 1024 || FreeMem() < 768L * 1024) return NULL;

	struct session* s = calloc(1, sizeof(struct session));
	if (s == NULL) return NULL;

	s->thread = kNoThreadID;
	s->state = UNINITIALIZED;
	s->command = WAIT;
	s->ssh.endpoint = kOTInvalidEndpointRef;

	// each new window a little below and to the right of the last
	int count = 0;
	for (struct session* t = sessions; t != NULL; t = t->next) count++;
	short offset = (short)((count % 8) * 20);

	if (!console_open(s, (short)(qd.screenBits.bounds.left + 20 + offset), (short)(qd.screenBits.bounds.top + 60 + offset)))
	{
		free(s);
		return NULL;
	}

	s->next = sessions;
	sessions = s;

	update_menus();
	return s;
}

// close a session's window, disconnecting first
void close_session(struct session* s)
{
	disconnect(s);

	// take it out of the list
	for (struct session** p = &sessions; *p != NULL; p = &(*p)->next)
	{
		if (*p == s)
		{
			*p = s->next;
			break;
		}
	}

	console_close(&s->con);

	memset(s->password, 0, sizeof(s->password));
	free(s->pubkey_path);
	free(s->privkey_path);
	free(s);

	update_menus();
}

int main(int argc, char** argv)
{
	// OSStatus err = noErr;

	// expands the application heap to its maximum requested size
	// supposedly good for performance
	// also required before creating threads!
	MaxApplZone();

	// "Call the MoreMasters procedure several times at the beginning of your program"
	MoreMasters();
	MoreMasters();

	// general gui setup, all of it before anything else uses the toolbox
	// (preferences check the screen, and alerts need the Dialog Manager)
	InitGraf(&qd.thePort);
	InitFonts();
	InitWindows();
	InitMenus();
	TEInit();
	InitDialogs(NULL);
	InitCursor();

	// set default preferences, then load from preferences file if possible
	init_prefs();
	load_prefs();

	void* menu = GetNewMBar(MBAR_SSHEVEN);
	SetMenuBar(menu);
	AppendResMenu(GetMenuHandle(MENU_APPLE), 'DRVR');

	// disable stuff in edit menu until we implement it
	menu = GetMenuHandle(MENU_EDIT);
	DisableItem(menu, 1);
	DisableItem(menu, 3);
	//DisableItem(menu, 4);
	DisableItem(menu, 5);
	DisableItem(menu, 6);
	DisableItem(menu, 7);
	DisableItem(menu, 9);

	hosts_setup();

	DrawMenuBar();

	generate_key_mapping();

	console_startup();

	struct session* first = new_session();
	if (first == NULL)
	{
		SysBeep(10); // not enough memory for even one window
		return 1;
	}

	char* logo = "   _____ _____ _    _\r\n"
		"  / ____/ ____| |  | |\r\n"
		" | (___| (___ | |__| | _____   _____ _ __\r\n"
		"  \\___ \\\\___ \\|  __  |/ _ \\ \\ / / _ \\ '_ \\\r\n"
		"  ____) |___) | |  | |  __/\\ V /  __/ | | |\r\n"
		" |_____/_____/|_|  |_|\\___| \\_/ \\___|_| |_|\r\n";

	printf_i(first, logo);
	printf_i(first, "by cy384, version " SSHEVEN_VERSION ", running in ");

	#if defined(__ppc__)
	printf_i(first, "PPC mode.\r\n");
	#else
	printf_i(first, "68k mode.\r\n");
	#endif

	// don't connect right away, so the window can be set up first
	printf_i(first, "\r\nChoose Connect... from the File menu (Command-K) to connect.\r\n");

	update_menus();
	draw_all_sessions();

	event_loop();

	// close every window: each disconnects first, stopping its network
	// thread and waiting for it to return (quitting while one is still
	// alive would leave it running on memory that's been freed)
	while (sessions != NULL) close_session(sessions);

	// then shut down what every connection shared
	network_shutdown();
	if (open_transport_initialized)
	{
		open_transport_initialized = 0;
		CloseOpenTransport(); // also closes any endpoints still open
	}

	if (prefs.pubkey_path != NULL && prefs.pubkey_path[0] != '\0') free(prefs.pubkey_path);
	if (prefs.privkey_path != NULL && prefs.privkey_path[0] != '\0') free(prefs.privkey_path);
}
