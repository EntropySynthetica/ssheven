/* 
 * ssheven
 * 
 * Copyright (c) 2020 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#pragma once

#include <OpenTransport.h>
#include <OpenTptInternet.h>
#include <StandardFile.h>
#include <Folders.h>
#include <Threads.h>

#include <libssh2.h>

#include <vterm.h>
#include <vterm_keycodes.h>

#include "ssheven-constants.r"

struct session;

// a terminal window: what's on screen, and how it's drawn
struct ssheven_console
{
	struct session* session; // the session this console belongs to

	WindowPtr win;

	short size_x;
	short size_y;

	int cursor_x;
	int cursor_y;

	short cell_height;
	short cell_width;

	int cursor_state;
	uint32_t last_cursor_blink;
	int cursor_visible;

	int select_start_x;
	int select_start_y;

	int select_end_x;
	int select_end_y;

	int mouse_state; // 1 for down, 0 for up

	enum { CLICK_SEND, CLICK_SELECT } mouse_mode;

	VTerm* vterm;
	VTermScreen* vts;
};

// a session's network connection
struct ssheven_ssh_connection
{
	LIBSSH2_CHANNEL* channel;
	LIBSSH2_SESSION* session;

	EndpointRef endpoint;

	char* recv_buffer;
};

enum THREAD_COMMAND { WAIT, READ, EXIT };
// UNINITIALIZED: no connection yet; CONNECTING: the read thread is setting up
// the connection; OPEN: logged in; CLEANUP: closing; DONE: closed
enum THREAD_STATE { UNINITIALIZED, CONNECTING, OPEN, CLEANUP, DONE };

// bytes waiting for a session's network thread to send
#define SEND_QUEUE_SIZE (16 * 1024)

// one terminal window and its connection. Each has its own network (read)
// thread while connecting or connected, and only that thread uses the ssh
// session and endpoint; other threads hand it things to send.
struct session
{
	struct session* next; // all open sessions, in a list

	struct ssheven_console con;
	struct ssheven_ssh_connection ssh;

	// the network thread, and what it's been told and is doing
	ThreadID thread;
	volatile enum THREAD_COMMAND command;
	volatile enum THREAD_STATE state;

	// set when the window is resized; the network thread tells the server
	volatile int pty_resize_pending;

	// typing, pastes and the terminal's replies, for the network thread
	char send_queue[SEND_QUEUE_SIZE];
	size_t send_queue_len;

	// when libssh2 couldn't finish a write, how many bytes it was given: it
	// has to be called again with the same ones
	size_t send_in_progress;

	// what this session connects with, copied from prefs when connecting
	// (pascal strings, laid out like the ones in prefs)
	char hostname[514];
	char username[257];
	char password[257];
	char port[257];
	int auth_type; // USE_KEY or USE_PASSWORD
	char* pubkey_path; // malloc'd copies
	char* privkey_path;
};

// every open session
extern struct session* sessions;

struct preferences
{
	int major_version;
	int minor_version;

	int loaded_from_file;

	// pascal strings
	char hostname[514]; // of the form: "hostname:portnumber", size is first only
						// len(hostname component) + hostname:port[512] + null
	char username[257]; // len + data[255] + null
	char password[257]; // len + data[255] + null
	char port[257]; // len + data[255] + null

	// malloc'd c strings
	char* pubkey_path;
	char* privkey_path;

	const char* terminal_string;

	enum { USE_KEY, USE_PASSWORD } auth_type;

	enum { FASTEST, COLOR } display_mode;
	int fg_color;
	int bg_color;

	int font_size;

	int audible_bell; // beep when the terminal rings the bell
};

extern struct preferences prefs;

extern char key_to_vterm[256];

// the length of a pascal string; the length byte is unsigned, but our pascal
// strings are char arrays, so reading it directly gives a negative number for
// lengths over 127
#define PSTRLEN(s) ((size_t)(unsigned char)(s)[0])

// make a terminal window the current port again (dialogs change it, and
// disposing them leaves it pointing at freed memory)
void set_console_port(void);

// show who a session is connected to in its window's title, or the app's name
void update_window_title(struct session* s);

// enable the File and Edit menu items for the front window's session
void update_menus(void);

// the session a window belongs to, or NULL if it isn't a terminal window
struct session* session_for_window(WindowPtr w);

int save_prefs(void);
void set_window_title(WindowPtr w, const char* c_name, size_t length);

OSErr FSpPathFromLocation(FSSpec* spec, int* length, Handle* fullPath);

pascal void ButtonFrameProc(DialogRef dlg, DialogItemIndex itemNo);

void disconnect(struct session* s);

// a new terminal window with its own session; NULL if there isn't enough memory
struct session* new_session(void);

// disconnect a session and close its window
void close_session(struct session* s);
