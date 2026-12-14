/* 
 * ssheven
 * 
 * Copyright (c) 2021 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#include "ssheven.h"
#include "ssheven-net.h"
#include "ssheven-console.h"
#include "ssheven-debug.h"

#include <errno.h>
#include <Script.h>
#include <Threads.h>

#include <mbedtls/base64.h>

// Only the network thread uses the ssh session: libssh2 isn't safe to call
// from two threads, and the network thread can be paused partway through a
// libssh2 call whenever it yields. Other threads hand it what to send.

// set by the main thread when the window is resized; the network thread
// sends the new size
volatile int pty_resize_pending = 0;

// the network (read) thread, while it's running
static ThreadID network_thread = kNoThreadID;

// bytes waiting to be sent: typing, pastes and the terminal's replies
#define SEND_QUEUE_SIZE (16 * 1024)
static char send_queue[SEND_QUEUE_SIZE];
static size_t send_queue_len = 0;

// when libssh2 couldn't finish a write, how many bytes it was given: it has
// to be called again with the same ones
static size_t send_in_progress = 0;

// whether libssh2_init has been done
static int libssh2_initialized = 0;

// when quitting, after every connection has closed
void network_shutdown(void)
{
	if (libssh2_initialized)
	{
		libssh2_initialized = 0;
		libssh2_exit();
	}
}

static int is_network_thread(void)
{
	ThreadID current = kNoThreadID;
	return network_thread != kNoThreadID
		&& GetCurrentThread(&current) == noErr
		&& current == network_thread;
}

static int connection_open(void)
{
	return read_thread_state == OPEN && read_thread_command == READ;
}

static void clear_send_queue(void)
{
	send_queue_len = 0;
	send_in_progress = 0;
}

// send what's queued, as far as the connection will take it right now;
// network thread only
static void flush_send_queue(void)
{
	while (send_queue_len > 0 && connection_open())
	{
		size_t n = send_in_progress ? send_in_progress : send_queue_len;
		ssize_t r = libssh2_channel_write(ssh_con.channel, send_queue, n);

		if (r == LIBSSH2_ERROR_EAGAIN)
		{
			// try again later, with the same bytes
			send_in_progress = n;
			return;
		}

		send_in_progress = 0;

		if (r < 0)
		{
			printf_i("Failed to write to channel, closing connection.\r\n");
			read_thread_command = EXIT;
			clear_send_queue();
			return;
		}

		if (r == 0) return;

		send_queue_len -= (size_t)r;
		memmove(send_queue, send_queue + r, send_queue_len);
	}
}

// queue bytes for the network thread to send; does nothing when not connected.
// Typing and the terminal's replies are tiny, so if the queue is full (only
// in the middle of a huge paste) the rest is dropped rather than waiting:
// these can be called from inside the terminal, and waiting would let the
// network thread change the terminal underneath.
void ssh_write(char* buf, size_t len)
{
	if (!connection_open()) return;

	size_t room = SEND_QUEUE_SIZE - send_queue_len;
	if (len > room && is_network_thread())
	{
		flush_send_queue();
		room = SEND_QUEUE_SIZE - send_queue_len;
	}

	size_t n = len < room ? len : room;
	memcpy(send_queue + send_queue_len, buf, n);
	send_queue_len += n;
}

// queue all of a paste, waiting for the network thread to send some whenever
// the queue fills up; main thread only, outside the terminal
void ssh_write_all(char* buf, size_t len)
{
	// the network thread can't wait for itself
	if (is_network_thread())
	{
		ssh_write(buf, len);
		return;
	}

	while (len > 0 && connection_open())
	{
		size_t room = SEND_QUEUE_SIZE - send_queue_len;

		if (room == 0)
		{
			// keep the window up to date while waiting
			BeginUpdate(con.win);
			draw_screen(&(con.win->portRect));
			EndUpdate(con.win);
			YieldToAnyThread();
			continue;
		}

		size_t n = len < room ? len : room;
		memcpy(send_queue + send_queue_len, buf, n);
		send_queue_len += n;
		buf += n;
		len -= n;
	}
}

// read from the channel and print to console; returns whether there was
// anything to read
int ssh_read(void)
{
	// must be signed: errors are negative, and as a size_t they would look
	// like a huge read and send random memory to the terminal
	ssize_t rc = libssh2_channel_read(ssh_con.channel, ssh_con.recv_buffer, SSHEVEN_BUFFER_SIZE);

	// nothing to read right now
	if (rc == 0 || rc == LIBSSH2_ERROR_EAGAIN) return 0;

	if (rc < 0)
	{
		// expected when we're shutting the connection down ourselves
		if (read_thread_command != EXIT)
		{
			printf_i("channel read error: %s\r\n", libssh2_error_string((int)rc));
			read_thread_command = EXIT;
		}
		return 0;
	}

	size_t remaining = (size_t)rc;
	const char* data = ssh_con.recv_buffer;

	while (remaining > 0)
	{
		size_t written = vterm_input_write(con.vterm, data, remaining);
		if (written == 0) break;
		data += written;
		remaining -= written;
	}

	return 1;
}

void end_connection(void)
{
	read_thread_state = CLEANUP;

	// from here on, network reads that would wait for more data fail instead,
	// so closing can't get stuck waiting on the server
	read_thread_command = EXIT;
	clear_send_queue();
	pty_resize_pending = 0;

	// close in blocking mode, so each step finishes (reads that would wait
	// fail straight away now, so this can't hang)
	if (ssh_con.session != NULL) libssh2_session_set_blocking(ssh_con.session, 1);

	if (ssh_con.channel != NULL)
	{
		libssh2_channel_send_eof(ssh_con.channel);
		libssh2_channel_close(ssh_con.channel);
		libssh2_channel_free(ssh_con.channel);
		ssh_con.channel = NULL;
	}

	// the session needs closing even without a channel, e.g. after a failed login
	if (ssh_con.session != NULL)
	{
		libssh2_session_disconnect(ssh_con.session, "Normal Shutdown, Thank you for playing");
		libssh2_session_free(ssh_con.session);
		ssh_con.session = NULL;
	}

	if (ssh_con.endpoint != kOTInvalidEndpointRef)
	{
		EndpointRef endpoint = ssh_con.endpoint;
		OSStatus err = noErr;
		OTResult rc;
		OTFlags ot_flags;
		char discard[64];

		// request to close the TCP connection
		OTSndOrderlyDisconnect(endpoint);

		// Set nonblocking before spinning to flush and shut down
		OTSetNonBlocking(endpoint);

		// every loop here is bounded: an endpoint in an unexpected state
		// returns errors we don't otherwise check for, and spinning on one
		// would hang the whole machine
		for (int pass = 0; pass < 8; pass++)
		{
			// discard remaining data so we can finish closing the connection
			int reads = 0;
			do
			{
				rc = OTRcv(endpoint, discard, sizeof(discard), &ot_flags);
			} while (rc > 0 && ++reads < 4096);

			// some servers seem to completely kill the socket on login error, and
			// never send a clean shutdown; if there is no pending data and no pending
			// shutdown, bail
			if (rc != kOTLookErr)
			{
				OTSndDisconnect(endpoint, NULL);
			}

			OTResult result = OTLook(endpoint);
			int data_pending = 0;

			switch (result)
			{
				case 0x0:
					break;
				case T_DISCONNECT:
					printf_i("Disconnect event received\r\n");
					OTRcvDisconnect(endpoint, nil);
					break;
				case T_DATA:
				case T_EXDATA:
					data_pending = 1;
					break;
				case T_ORDREL:
					err = OTRcvOrderlyDisconnect(endpoint);
					if (err == noErr)
					{
						err = OTSndOrderlyDisconnect(endpoint);
					}
					break;
				case T_RESET:
					printf_i("Connection reset by remote end\r\n");
					break;
				case T_DISCONNECTCOMPLETE:
					printf_i("Disconnect complete\r\n");
					break;
				default:
					if (result < 0) break; // nothing to look at
					printf_i("Unexpected OTLook result while closing: %d %s\r\n", result, OT_event_string(result));
					break;
			}

			if (!data_pending) break;
		}

		// release endpoint
		err = OTUnbind(endpoint);
		if (err != noErr && err != kOTOutStateErr) printf_i("OTUnbind failed. %d\r\n", err);

		// the endpoint is going away, make sure nothing else tries to use it
		ssh_con.endpoint = kOTInvalidEndpointRef;

		err = OTCloseProvider(endpoint);
		if (err != noErr) printf_i("OTCloseProvider failed.\r\n");
	}

	printf_i("\r\nDisconnected\r\n");

	read_thread_state = DONE;
}

int check_network_events(void)
{
	int ok = 1;
	OSStatus err = noErr;

	if (ssh_con.endpoint == kOTInvalidEndpointRef) return 0;

	// check if we have any new network events
	OTResult look_result = OTLook(ssh_con.endpoint);

	switch (look_result)
	{
		case T_DATA:
		case T_EXDATA:
			// got data
			// we always try to read, so ignore this event
			break;

		case T_RESET:
			// connection reset? close it/give up
			end_connection();
			ok = 0;
			break;

		case T_DISCONNECT:
			// got disconnected
			OTRcvDisconnect(ssh_con.endpoint, nil);
			end_connection();
			ok = 0;
			break;

		case T_ORDREL:
			// nice tcp disconnect requested by remote
			err = OTRcvOrderlyDisconnect(ssh_con.endpoint);
			if (err == noErr)
			{
				err = OTSndOrderlyDisconnect(ssh_con.endpoint);
			}
			end_connection();
			ok = 0;
			break;

		default:
			// something weird or irrelevant: ignore it
			break;
	}

	return ok;
}

int ssh_setup_terminal(void)
{
	int rc = 0;

	// the pty request below has the current size
	pty_resize_pending = 0;
	clear_send_queue();

	SSH_CHECK(libssh2_channel_request_pty_ex(ssh_con.channel, prefs.terminal_string, (strlen(prefs.terminal_string)), NULL, 0, con.size_x, con.size_y, 0, 0));
	SSH_CHECK(libssh2_channel_shell(ssh_con.channel));

	read_thread_state = OPEN;

	return 1;
}

// returns base64 sha256 hash of key as a malloc'd pascal string
char* host_hash(void)
{
	size_t length = 0;
	char* human_readable = malloc(66);
	if (human_readable == NULL) return NULL;
	memset(human_readable, 0, 66);

	const char* host_key_hash = libssh2_hostkey_hash(ssh_con.session, LIBSSH2_HOSTKEY_HASH_SHA256);
	if (host_key_hash == NULL)
	{
		free(human_readable);
		return NULL;
	}

	mbedtls_base64_encode((unsigned char*)human_readable+1, 64, &length, (unsigned const char*)host_key_hash, 32);

	human_readable[0] = (unsigned char)length;

	return human_readable;
}

// returns the known hosts file's full path as a malloc'd C string, creating
// the file if needed, or NULL if that fails
char* known_hosts_full_path(int* found)
{
	short foundVRefNum = 0;
	long foundDirID = 0;
	FSSpec known_hosts_file;
	*found = 0;

	OSType pref_type = 'pref';
	OSType creator_type = 'SSH7';

	// find the preferences folder on the system disk, create folder if needed
	OSErr e = FindFolder(kOnSystemDisk, kPreferencesFolderType, kCreateFolder, &foundVRefNum, &foundDirID);
	if (e != noErr) return NULL;

	// make an FSSpec for the file
	e = FSMakeFSSpec(foundVRefNum, foundDirID, (ConstStr255Param)"\pknown_hosts", &known_hosts_file);

	// if the file exists, we found it, else make an empty one
	if (e == noErr) *found = 1;
	else if (e == fnfErr) e = FSpCreate(&known_hosts_file, creator_type, pref_type, smSystemScript);

	if (e != noErr) return NULL;

	Handle full_path_handle = NULL;
	int path_length = 0;

	e = FSpPathFromLocation(&known_hosts_file, &path_length, &full_path_handle);
	if (e != noErr || full_path_handle == NULL) return NULL;

	char* full_path = malloc((size_t)(path_length+1));
	if (full_path != NULL)
	{
		memcpy(full_path, *full_path_handle, (size_t)path_length);
		full_path[path_length] = '\0';
	}
	DisposeHandle(full_path_handle);

	return full_path;
}

int known_hosts(void)
{
	int safe_to_connect = 1;
	int recognized_key = 0;
	int known_hosts_file_exists = 0;

	char* known_hosts_file_path = known_hosts_full_path(&known_hosts_file_exists);
	char* hash_string = NULL;
	DialogPtr dlg = NULL;

	size_t key_len = 0;
	int key_type = 0;
	const char* host_key = libssh2_session_hostkey(ssh_con.session, &key_len, &key_type);

	LIBSSH2_KNOWNHOSTS* known_hosts = libssh2_knownhost_init(ssh_con.session);

	// without the key, or the list to check it against, we can't tell if
	// the server is who it says it is
	if (host_key == NULL || known_hosts == NULL)
	{
		printf_i("Couldn't check the server's public key.\r\n");
		if (known_hosts != NULL) libssh2_knownhost_free(known_hosts);
		free(known_hosts_file_path);
		return 0;
	}

	// the key can still be checked and accepted, just not saved
	if (known_hosts_file_path == NULL)
	{
		printf_i("Couldn't open the known hosts file.\r\n");
	}
	else if (known_hosts_file_exists)
	{
		// load known hosts file

		int e = libssh2_knownhost_readfile(known_hosts, known_hosts_file_path, LIBSSH2_KNOWNHOST_FILE_OPENSSH);
		if (e < 0)
		{
			printf_i("Failed to load known hosts file: %s\r\n", libssh2_error_string(e));
		}
	}
	else
	{
		printf_i("No known hosts file found.\r\n");
	}

	if (safe_to_connect)
	{
		// hostnames need to be either plain or of the format "[host]:port"
		prefs.hostname[PSTRLEN(prefs.hostname)+1] = '\0';
		int e = libssh2_knownhost_check(known_hosts, prefs.hostname+1, host_key, key_len, LIBSSH2_KNOWNHOST_TYPE_PLAIN | LIBSSH2_KNOWNHOST_KEYENC_RAW, NULL);
		prefs.hostname[PSTRLEN(prefs.hostname)+1] = ':';

		switch (e)
		{
			case LIBSSH2_KNOWNHOST_CHECK_FAILURE:
				printf_i("Failed to check known hosts against server public key!\r\n");
				safe_to_connect = 0;
				break;
			case LIBSSH2_KNOWNHOST_CHECK_NOTFOUND:
				printf_i("No matching host found.\r\n");
				break;
			case LIBSSH2_KNOWNHOST_CHECK_MATCH:
				//printf_i("Host and key match found in known hosts.\r\n");
				recognized_key = 1;
				break;
			case LIBSSH2_KNOWNHOST_CHECK_MISMATCH:
				printf_i("WARNING! Host found in known hosts but key doesn't match!\r\n");
				safe_to_connect = 0;
				break;
			default:
				printf_i("Unexpected error while checking known-hosts: %d\r\n", e);
				safe_to_connect = 0;
				break;
		}
	}

	hash_string = host_hash();
	//printf_i("Host key hash (SHA256): %s\r\n", hash_string+1);

	// ask the user to confirm if we're seeing a new host+key combo
	if (safe_to_connect && !recognized_key)
	{
		// ask the user if the key is OK
		dlg = hash_string != NULL ? GetNewDialog(DLOG_NEW_HOST, 0, (WindowPtr)-1) : NULL;

		// if we can't ask, don't trust it
		if (dlg == NULL)
		{
			printf_i("Couldn't ask whether to trust the server's public key.\r\n");
			safe_to_connect = 0;
		}
	}

	if (safe_to_connect && !recognized_key)
	{
		DialogItemType type;
		Handle itemH;
		Rect box;

		// draw default button indicator around the connect button
		GetDialogItem(dlg, 2, &type, &itemH, &box);
		SetDialogItem(dlg, 2, type, (Handle)NewUserItemUPP(&ButtonFrameProc), &box);

		// write the hash string into the dialog window
		ControlHandle hash_text_box;
		GetDialogItem(dlg, 4, &type, &itemH, &box);
		hash_text_box = (ControlHandle)itemH;
		SetDialogItemText((Handle)hash_text_box, (ConstStr255Param)hash_string);

		// let the modalmanager do everything
		// stop on reject or accept
		short item;
		do {
			ModalDialog(NULL, &item);
		} while(item != 1 && item != 5);

		// reject if user hit reject
		if (item == 1)
		{
			safe_to_connect = 0;
		}

		DisposeDialog(dlg);
		set_console_port();
		FlushEvents(everyEvent, 0);
	}

	// save the key the user accepted, so we recognize it next time
	if (safe_to_connect && !recognized_key && known_hosts_file_path != NULL)
	{
		printf_i("Saving host and key... ");

		int save_type = 0;
		save_type |= LIBSSH2_KNOWNHOST_TYPE_PLAIN;
		save_type |= LIBSSH2_KNOWNHOST_KEYENC_RAW;

		switch (key_type)
		{
			default:
				__attribute__ ((fallthrough));
			case LIBSSH2_HOSTKEY_TYPE_UNKNOWN:
				save_type |= LIBSSH2_KNOWNHOST_KEY_UNKNOWN;
				break;
			case LIBSSH2_HOSTKEY_TYPE_RSA:
				save_type |= LIBSSH2_KNOWNHOST_KEY_SSHRSA;
				break;
			case LIBSSH2_HOSTKEY_TYPE_DSS:
				save_type |= LIBSSH2_KNOWNHOST_KEY_SSHDSS;
				break;
			case LIBSSH2_HOSTKEY_TYPE_ECDSA_256:
				save_type |= LIBSSH2_KNOWNHOST_KEY_ECDSA_256;
				break;
			case LIBSSH2_HOSTKEY_TYPE_ECDSA_384:
				save_type |= LIBSSH2_KNOWNHOST_KEY_ECDSA_384;
				break;
			case LIBSSH2_HOSTKEY_TYPE_ECDSA_521:
				save_type |= LIBSSH2_KNOWNHOST_KEY_ECDSA_521;
				break;
			case LIBSSH2_HOSTKEY_TYPE_ED25519:
				save_type |= LIBSSH2_KNOWNHOST_KEY_ED25519;
				break;
		}

		// hostnames need to be either plain or of the format "[host]:port"
		prefs.hostname[PSTRLEN(prefs.hostname)+1] = '\0';
		int e = libssh2_knownhost_addc(known_hosts, prefs.hostname+1, NULL, host_key, key_len, NULL, 0, save_type, NULL);
		prefs.hostname[PSTRLEN(prefs.hostname)+1] = ':';

		if (e != 0) printf_i("failed to add to known hosts: %s\r\n", libssh2_error_string(e));
		else
		{
			e = libssh2_knownhost_writefile(known_hosts, known_hosts_file_path, LIBSSH2_KNOWNHOST_FILE_OPENSSH);
			if (e != 0) printf_i("failed to save known hosts file: %s\r\n", libssh2_error_string(e));
			else printf_i("done.\r\n");
		}
	}

	free(hash_string);

	libssh2_knownhost_free(known_hosts);

	free(known_hosts_file_path);

	return safe_to_connect;
}


ssize_t network_recv_callback(libssh2_socket_t sock, void *buffer,
               size_t length, int flags, void **abstract)
{
	OTResult ret = kOTNoDataErr;
	OTFlags ot_flags = 0;

	if (length == 0) return 0;
	if (ssh_con.endpoint == kOTInvalidEndpointRef) return -1;

	// in non-blocking mode, returns instantly always
	ret = OTRcv(ssh_con.endpoint, buffer, length, &ot_flags);

	// if we got bytes, return them
	if (ret >= 0) return ret;

	// if no data, tell libssh2 to call again; while setting up the
	// connection libssh2 is in blocking mode and calls again straight away, so
	// let the rest of the app run first (only this thread uses the session,
	// so pausing it partway through a libssh2 call is safe)
	if (ret == kOTNoDataErr && read_thread_command != EXIT)
	{
		if (ssh_con.session == NULL || libssh2_session_get_blocking(ssh_con.session)) YieldToAnyThread();
		return -EAGAIN;
	}

	// anything else (including no data when we're closing) is an error
	return -1;
}

ssize_t network_send_callback(libssh2_socket_t sock, const void *buffer,
               size_t length, int flags, void **abstract)
{
	// when Open Transport's send buffer filled up, so we can give up if it stays full
	static unsigned long flow_blocked_since = 0;

	if (ssh_con.endpoint == kOTInvalidEndpointRef) return -1;

	OTResult ret = OTSnd(ssh_con.endpoint, (void*) buffer, length, 0);

	if (ret >= 0)
	{
		flow_blocked_since = 0;
		return (ssize_t) ret;
	}

	if (ret == kOTFlowErr)
	{
		// the send buffer is full (e.g. pasting a lot of text); Open Transport
		// empties it in the background. Once connected, libssh2 is in
		// non-blocking mode and passes this up, and the network thread tries
		// again on its next pass. While setting up, libssh2 retries straight
		// away, so let the rest of the app run meanwhile.
		if (ssh_con.session != NULL && !libssh2_session_get_blocking(ssh_con.session))
		{
			flow_blocked_since = 0;
			return -EAGAIN;
		}

		if (flow_blocked_since == 0) flow_blocked_since = TickCount();
		if (TickCount() - flow_blocked_since < 10 * 60)
		{
			YieldToAnyThread();
			return -EAGAIN;
		}
	}

	// a lost connection (kOTLookErr) or anything unexpected, or stuck for 10 seconds
	flow_blocked_since = 0;
	return -1;
}

// the server sent a disconnect message (e.g. too many login attempts)
void ssh_end_msg_callback(LIBSSH2_SESSION* session, int reason, const char *message,
           int message_len, const char *language, int language_len,
           void **abstract)
{
	char text[128];
	int n = 0;

	// the message isn't null-terminated and comes from the server: copy only
	// printable characters
	if (message != NULL)
	{
		for (int i = 0; i < message_len && n < (int)sizeof(text) - 1; i++)
		{
			if (message[i] >= 32 && message[i] <= 126) text[n++] = message[i];
		}
	}
	text[n] = '\0';

	printf_i("\r\nServer disconnected: %s\r\n", n > 0 ? text : "(no reason given)");
}

// lets Open Transport hand time to the main thread while waiting in a
// synchronous call (looking up or connecting to the host), so the app stays
// usable and Disconnect can cancel it. Called at interrupt time for other
// events, so it must do nothing else.
static pascal void ot_notifier(void* context, OTEventCode code, OTResult result, void* cookie)
{
	if (code == kOTSyncIdleEvent) YieldToAnyThread();
}

int init_connection(char* hostname)
{
	int rc;

	// OT vars
	OSStatus err = noErr;
	TCall sndCall;
	DNSAddress hostDNSAddress;


	// open TCP endpoint
	ssh_con.endpoint = OTOpenEndpoint(OTCreateConfiguration(kTCPName), 0, nil, &err);

	if (err != noErr || ssh_con.endpoint == kOTInvalidEndpointRef)
	{
		printf_i("Failed to open Open Transport TCP endpoint.\r\n");
		return 0;
	}

	OT_CHECK(OTSetSynchronous(ssh_con.endpoint));
	OT_CHECK(OTSetBlocking(ssh_con.endpoint));

	// without the notifier the whole machine waits in each synchronous call
	static OTNotifyUPP notifier_upp = NULL;
	if (notifier_upp == NULL) notifier_upp = NewOTNotifyUPP(ot_notifier);

	if (OTInstallNotifier(ssh_con.endpoint, notifier_upp, NULL) == noErr)
	{
		OT_CHECK(OTUseSyncIdleEvents(ssh_con.endpoint, true));
	}
	else
	{
		OT_CHECK(OTUseSyncIdleEvents(ssh_con.endpoint, false));
	}

	OT_CHECK(OTBind(ssh_con.endpoint, nil, nil));

	OT_CHECK(OTSetNonBlocking(ssh_con.endpoint));

	// set up address struct, do the DNS lookup, and connect
	OTMemzero(&sndCall, sizeof(TCall));

	sndCall.addr.buf = (UInt8 *) &hostDNSAddress;
	sndCall.addr.len = OTInitDNSAddress(&hostDNSAddress, (char *) hostname);

	printf_i("Connecting endpoint... "); YieldToAnyThread();

	// Disconnect may have been chosen while we yielded
	if (read_thread_command == EXIT)
	{
		printf_i("cancelled.\r\n");
		return 0;
	}

	OT_CHECK(OTConnect(ssh_con.endpoint, &sndCall, nil));
	printf_i("done.\r\n"); YieldToAnyThread();

	// libssh2 (and its crypto library) is set up once, on the first
	// connection, and shared by every connection after
	if (!libssh2_initialized)
	{
		SSH_CHECK(libssh2_init(0));
		libssh2_initialized = 1;
		YieldToAnyThread();
	}

	ssh_con.session = libssh2_session_init();
	if (ssh_con.session == 0)
	{
		printf_i("Failed to initialize SSH session.\r\n");
		return 0;
	}
	YieldToAnyThread();

	// register callbacks
	libssh2_session_callback_set2(ssh_con.session, LIBSSH2_CALLBACK_SEND, (libssh2_cb_generic*)network_send_callback);
	libssh2_session_callback_set2(ssh_con.session, LIBSSH2_CALLBACK_RECV, (libssh2_cb_generic*)network_recv_callback);
	libssh2_session_callback_set2(ssh_con.session, LIBSSH2_CALLBACK_DISCONNECT, (libssh2_cb_generic*)ssh_end_msg_callback);

	long unsigned s = TickCount();
	printf_i("Beginning SSH session handshake... "); YieldToAnyThread();
	SSH_CHECK(libssh2_session_handshake(ssh_con.session, 0));

	printf_i("done. (%d ticks)\r\n", TickCount() - s); YieldToAnyThread();

	//const char* banner = libssh2_session_banner_get(ssh_con.session);
	//if (banner) printf_i("Server banner: %s\r\n", banner);

	return 1;
}

void* read_thread(void* arg)
{
	int ok = 1;
	int rc = LIBSSH2_ERROR_NONE;
	void* edit_menu = GetMenuHandle(MENU_EDIT);

	GetCurrentThread(&network_thread);

	// yield until we're given a command
	while (read_thread_command == WAIT) YieldToAnyThread();

	if (read_thread_command == EXIT) goto done;

	// connect
	ok = init_connection(prefs.hostname+1);
	if (!ok) goto done;

	YieldToAnyThread();

	// check the server pub key vs. known hosts
	if (ok && read_thread_command != EXIT)
	{
		ok = known_hosts();
		if (!ok) printf_i("Rejected server public key!\r\n");
	}

	// actually log in
	if (ok && read_thread_command != EXIT)
	{
		printf_i("Authenticating... "); YieldToAnyThread();

		if (prefs.auth_type == USE_PASSWORD)
		{
			rc = libssh2_userauth_password(ssh_con.session, prefs.username+1, prefs.password+1);
		}
		else
		{
			rc = libssh2_userauth_publickey_fromfile_ex(ssh_con.session,
				prefs.username+1,
				(unsigned int)PSTRLEN(prefs.username),
				prefs.pubkey_path,
				prefs.privkey_path,
				prefs.password+1);
		}

		if (rc == LIBSSH2_ERROR_NONE)
		{
			printf_i("done.\r\n");
		}
		else
		{
			printf_i("failed!\r\n");
			if (read_thread_command == EXIT) ; // cancelled, no need for an alert
			else if (rc == LIBSSH2_ERROR_AUTHENTICATION_FAILED && prefs.auth_type == USE_PASSWORD) StopAlert(ALRT_PW_FAIL, nil);
			else if (rc == LIBSSH2_ERROR_FILE) StopAlert(ALRT_FILE_FAIL, nil);
			else if (rc == LIBSSH2_ERROR_PUBLICKEY_UNVERIFIED)
			{
				printf_i("Username/public key combination invalid!\r\n"); // TODO: have an alert for this
				if (prefs.pubkey_path[0] != '\0' || prefs.privkey_path[0] != '\0')
				{
					prefs.pubkey_path[0] = '\0';
					prefs.privkey_path[0] = '\0';
				}
			}
			else printf_i("unexpected failure: %s\r\n", libssh2_error_string(rc));
			ok = 0;
		}
	}

	save_prefs();

	// if we logged in, open and set up the tty
	if (ok && read_thread_command != EXIT)
	{
		ssh_con.channel = libssh2_channel_open_session(ssh_con.session);

		if (ssh_con.channel == NULL)
		{
			printf_i("Failed to open a session channel.\r\n");
			ok = 0;
		}
		else
		{
			libssh2_channel_handle_extended_data2(ssh_con.channel, LIBSSH2_CHANNEL_EXTENDED_DATA_MERGE);
			ok = ssh_setup_terminal();
		}

		YieldToAnyThread();
	}

	// if we failed, close everything and exit
	if (!ok || read_thread_state != OPEN || read_thread_command != READ) goto done;

	// if we connected, allow pasting
	EnableItem(edit_menu, 5);

	update_window_title(1);

	// from here on, libssh2 calls return instead of waiting, so this thread
	// can take turns reading, sending and letting the rest of the app run
	libssh2_session_set_blocking(ssh_con.session, 0);

	// the size we last told the server, while telling it
	int pty_sending = 0;
	int pty_sent_x = 0, pty_sent_y = 0;

	// read until failure, command to EXIT, or remote EOF
	while (read_thread_command == READ && read_thread_state == OPEN && libssh2_channel_eof(ssh_con.channel) == 0)
	{
		if (!check_network_events()) break;

		flush_send_queue();

		// tell the server about a new window size
		if (pty_resize_pending || pty_sending)
		{
			if (!pty_sending)
			{
				pty_resize_pending = 0;
				pty_sending = 1;
				pty_sent_x = con.size_x;
				pty_sent_y = con.size_y;
			}

			// if it can't be sent yet, libssh2 needs the same call again
			rc = libssh2_channel_request_pty_size(ssh_con.channel, pty_sent_x, pty_sent_y);
			if (rc != LIBSSH2_ERROR_EAGAIN)
			{
				pty_sending = 0;

				// resized again meanwhile
				if (con.size_x != pty_sent_x || con.size_y != pty_sent_y) pty_resize_pending = 1;
			}
		}

		// read what's arrived, a few buffers at a time so output keeps up,
		// but not so much that typing and drawing wait
		for (int i = 0; i < 4 && connection_open(); i++)
		{
			if (!ssh_read()) break;
		}

		YieldToAnyThread();
	}

	if (read_thread_state == OPEN && libssh2_channel_eof(ssh_con.channel) == 1)
	{
		// the server's last output (e.g. "logout") can arrive along with the
		// end of the session, so show what's left before closing
		for (int i = 0; i < 64 && ssh_read(); i++) ;

		printf_i("(disconnected by server)");
	}

done:
	// every way out comes through here, so the connection is always closed
	// and everything released, however far we got
	if (read_thread_state != DONE) end_connection();

	// disallow pasting after connection is closed
	DisableItem(edit_menu, 5);

	// release memory and Open Transport, and let the user connect again
	disconnect();

	network_thread = kNoThreadID;
	return 0;
}
