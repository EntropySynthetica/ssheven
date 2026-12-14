/*
 * ssheven
 *
 * Copyright (c) 2020 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#include "ssheven.h"
#include "ssheven-console.h"
#include "ssheven-net.h"
#include "ssheven-unicode.h"
#include "ssheven-glyphs.h"

#include <string.h>

#include <Sound.h>
#include <Gestalt.h>

#include <vterm.h>

// InvalRect on the console window, whatever the current port is
static void inval_console_rect(struct ssheven_console* con, const Rect* r)
{
	if (con->win == NULL) return;

	GrafPtr old_port;
	GetPort(&old_port);
	SetPort(con->win);
	InvalRect(r);
	SetPort(old_port);
}

#define MAX(x, y) (((x) > (y)) ? (x) : (y))
#define MIN(x, y) (((x) < (y)) ? (x) : (y))


char key_to_vterm[256] = { VTERM_KEY_NONE };

int font_offset = 0;

void setup_key_translation(void)
{
	// TODO: figure out how to translate the rest of these
	key_to_vterm[kEnterCharCode] = VTERM_KEY_ENTER;
	key_to_vterm[kTabCharCode] = VTERM_KEY_TAB;
	key_to_vterm[kBackspaceCharCode] = VTERM_KEY_BACKSPACE;
	key_to_vterm[kEscapeCharCode] = VTERM_KEY_ESCAPE;
	key_to_vterm[kUpArrowCharCode] = VTERM_KEY_UP;
	key_to_vterm[kDownArrowCharCode] = VTERM_KEY_DOWN;
	key_to_vterm[kLeftArrowCharCode] = VTERM_KEY_LEFT;
	key_to_vterm[kRightArrowCharCode] = VTERM_KEY_RIGHT;
	//key_to_vterm[0] = VTERM_KEY_INS;
	key_to_vterm[kDeleteCharCode] = VTERM_KEY_DEL;
	key_to_vterm[kHomeCharCode] = VTERM_KEY_HOME;
	key_to_vterm[kEndCharCode] = VTERM_KEY_END;
	key_to_vterm[kPageUpCharCode] = VTERM_KEY_PAGEUP;
	key_to_vterm[kPageDownCharCode] = VTERM_KEY_PAGEDOWN;
	//key_to_vterm[0] = VTERM_KEY_KP_0;
	//key_to_vterm[0] = VTERM_KEY_KP_1;
	//key_to_vterm[0] = VTERM_KEY_KP_2;
	//key_to_vterm[0] = VTERM_KEY_KP_3;
	//key_to_vterm[0] = VTERM_KEY_KP_4;
	//key_to_vterm[0] = VTERM_KEY_KP_5;
	//key_to_vterm[0] = VTERM_KEY_KP_6;
	//key_to_vterm[0] = VTERM_KEY_KP_7;
	//key_to_vterm[0] = VTERM_KEY_KP_8;
	//key_to_vterm[0] = VTERM_KEY_KP_9;
	//key_to_vterm[0] = VTERM_KEY_KP_MULT;
	//key_to_vterm[0] = VTERM_KEY_KP_PLUS;
	//key_to_vterm[0] = VTERM_KEY_KP_COMMA;
	//key_to_vterm[0] = VTERM_KEY_KP_MINUS;
	//key_to_vterm[0] = VTERM_KEY_KP_PERIOD;
	//key_to_vterm[0] = VTERM_KEY_KP_DIVIDE;
	//key_to_vterm[0] = VTERM_KEY_KP_ENTER;
	//key_to_vterm[0] = VTERM_KEY_KP_EQUAL;
}

static inline Rect cell_rect(struct ssheven_console* con, int x, int y, Rect bounds)
{
	Rect r = { (short) (bounds.top + y * con->cell_height + 2), (short) (bounds.left + x * con->cell_width + 2),
		(short) (bounds.top + (y+1) * con->cell_height + 2), (short) (bounds.left + (x+1) * con->cell_width + 2) };
	return r;
}

static void print_string(struct ssheven_console* con, const char* c)
{
	vterm_input_write(con->vterm, c, strlen(c));
}


static void toggle_cursor(struct ssheven_console* con)
{
	con->cursor_state = !con->cursor_state;
	Rect cursor = cell_rect(con, con->cursor_x, con->cursor_y, con->win->portRect);
	inval_console_rect(con, &cursor);
}

void check_cursor(struct ssheven_console* con)
{
	uint32_t now = TickCount();
	if ((now - con->last_cursor_blink) > GetCaretTime())
	{
		toggle_cursor(con);
		con->last_cursor_blink = now;
	}
}

// a window going to the back stops blinking, with its cursor showing; one
// coming to the front starts blinking again
void console_activate(struct ssheven_console* con, int active)
{
	if (!active && !con->cursor_state) toggle_cursor(con);
	con->last_cursor_blink = TickCount();
}

// convert Quickdraw colors into vterm's ANSI color indexes
uint8_t qd2idx(int qdc)
{
	switch (qdc)
	{
		case blackColor: return 0;
		case redColor: return 1;
		case greenColor: return 2;
		case yellowColor: return 3;
		case blueColor: return 4;
		case magentaColor: return 5;
		case cyanColor: return 6;
		case whiteColor: return 7;
		default: return 0;
	}
}

// convert vterm's ANSI color indexes into Quickdraw colors
int idx2qd[16] = { blackColor, redColor, greenColor, yellowColor, blueColor, magentaColor, cyanColor, whiteColor, blackColor, redColor, greenColor, yellowColor, blueColor, magentaColor, cyanColor, whiteColor };

// the eight Quickdraw colors are the corners of the RGB cube, so the nearest
// one to any RGB value is each channel rounded to fully on or off
static inline uint8_t rgb_to_ansi8(uint8_t r, uint8_t g, uint8_t b)
{
	return (uint8_t)((r >= 128 ? 1 : 0) | (g >= 128 ? 2 : 0) | (b >= 128 ? 4 : 0));
}

// convert any vterm color (16 color, 256 color, or 24 bit) into a Quickdraw color
int vterm_color_to_qd(const VTermColor* c)
{
	// color cube levels used by xterm's 256 color palette
	static const uint8_t cube[6] = { 0, 95, 135, 175, 215, 255 };

	if (VTERM_COLOR_IS_RGB(c))
	{
		return idx2qd[rgb_to_ansi8(c->rgb.red, c->rgb.green, c->rgb.blue)];
	}

	uint8_t idx = c->indexed.idx;

	if (idx < 16) return idx2qd[idx];

	if (idx < 232)
	{
		idx -= 16;
		return idx2qd[rgb_to_ansi8(cube[idx / 36], cube[(idx / 6) % 6], cube[idx % 6])];
	}

	// grayscale ramp
	return ((8 + 10 * (idx - 232)) >= 128) ? whiteColor : blackColor;
}

// pick black or white, whichever shows up on the given Quickdraw color
static inline int contrasting_qd(int qdc)
{
	switch (qdc)
	{
		case whiteColor:
		case yellowColor:
		case greenColor:
		case cyanColor:
			return blackColor;
		default:
			return whiteColor;
	}
}

// whether we have Color Quickdraw, and so can draw any RGB color
static int has_color_qd = 0;

static void detect_color_qd(void)
{
	long qd_version = 0;
	has_color_qd = (Gestalt(gestaltQuickdrawVersion, &qd_version) == noErr) && (qd_version >= gestalt8BitQD);
}

// A cell color, ready to draw. Either a 24 bit RGB value (0xRRGGBB), or one of
// the eight classic Quickdraw color constants marked with QD_COLOR_FLAG. Colors
// the terminal leaves at their defaults use the Quickdraw colors from the
// preferences, as do all colors without Color Quickdraw.
typedef uint32_t draw_color;
#define QD_COLOR_FLAG 0x01000000UL

static inline draw_color qd_draw_color(int qdc)
{
	return QD_COLOR_FLAG | (draw_color)qdc;
}

static draw_color resolve_color(struct ssheven_console* con, const VTermColor* c, int is_bg)
{
	if (is_bg ? VTERM_COLOR_IS_DEFAULT_BG(c) : VTERM_COLOR_IS_DEFAULT_FG(c))
	{
		return qd_draw_color(is_bg ? prefs.bg_color : prefs.fg_color);
	}

	if (!has_color_qd) return qd_draw_color(vterm_color_to_qd(c));

	VTermColor rgb = *c;
	vterm_screen_convert_color_to_rgb(con->vts, &rgb);

	return ((draw_color)rgb.rgb.red << 16) | ((draw_color)rgb.rgb.green << 8) | (draw_color)rgb.rgb.blue;
}

static inline void rgb_from_draw_color(draw_color c, RGBColor* rgb)
{
	// scale 8 bits to 16 bits per channel, so 0xFF becomes 0xFFFF
	rgb->red   = (unsigned short)(((c >> 16) & 0xFF) * 0x101);
	rgb->green = (unsigned short)(((c >>  8) & 0xFF) * 0x101);
	rgb->blue  = (unsigned short)(( c        & 0xFF) * 0x101);
}

static void apply_fg(draw_color c)
{
	if (c & QD_COLOR_FLAG)
	{
		ForeColor((long)(c & ~QD_COLOR_FLAG));
	}
	else
	{
		RGBColor rgb;
		rgb_from_draw_color(c, &rgb);
		RGBForeColor(&rgb);
	}
}

static void apply_bg(draw_color c)
{
	if (c & QD_COLOR_FLAG)
	{
		BackColor((long)(c & ~QD_COLOR_FLAG));
	}
	else
	{
		RGBColor rgb;
		rgb_from_draw_color(c, &rgb);
		RGBBackColor(&rgb);
	}
}

// pick black or white, whichever is easier to read on the given color
static draw_color contrasting(draw_color bg)
{
	if (bg & QD_COLOR_FLAG)
	{
		return qd_draw_color(contrasting_qd((int)(bg & ~QD_COLOR_FLAG)));
	}

	unsigned long luma = ((bg >> 16) & 0xFF) * 299 + ((bg >> 8) & 0xFF) * 587 + (bg & 0xFF) * 114;

	return (luma > 128000UL) ? 0x000000 : 0xFFFFFF;
}

// The port's colors. The fgColor/bkColor fields of a color port hold pixel
// values, not Quickdraw color constants, so they can't be saved and restored
// by copying those fields there.
struct saved_colors
{
	RGBColor fg_rgb, bg_rgb;
	long fg, bg;
};

static void save_colors(struct saved_colors* s)
{
	if (has_color_qd)
	{
		GetForeColor(&s->fg_rgb);
		GetBackColor(&s->bg_rgb);
	}
	else
	{
		s->fg = qd.thePort->fgColor;
		s->bg = qd.thePort->bkColor;
	}
}

static void restore_colors(const struct saved_colors* s)
{
	if (has_color_qd)
	{
		RGBForeColor(&s->fg_rgb);
		RGBBackColor(&s->bg_rgb);
	}
	else
	{
		qd.thePort->fgColor = s->fg;
		qd.thePort->bkColor = s->bg;
	}
}

// the Mac Roman character to draw for a cell
static inline char cell_to_char(const VTermScreenCell* cell)
{
	uint32_t glyph = cell->chars[0];

	// erased cell, or the right half of a double width character
	if (glyph == 0 || glyph == (uint32_t)-1) return ' ';

	if (glyph <= 127) return (char)glyph;

	if (glyph <= 0xFFFF) return map_unicode(glyph);

	return MAC_ROMAN_LOZENGE;
}

// solid powerline separators, which we draw as shapes in color mode
static inline int is_powerline_shape(uint32_t glyph)
{
	return glyph == 0xE0B0 || glyph == 0xE0B2 || glyph == 0xE0B4 || glyph == 0xE0B6;
}

static short isqrt(short n)
{
	short r = 0;
	while ((r + 1) * (r + 1) <= n) r++;
	return r;
}

// draw an icon from ssheven-glyphs.h in the current foreground color, as large
// as fits in area (scaled up by whole steps, or squeezed down); centered, or at
// the left like a Nerd Font icon that overflows into the space after it
static void draw_glyph_icon(struct ssheven_console* con, int icon, const Rect* area, int align_left)
{
	short w = (short)(area->right - area->left);
	short h = (short)(area->bottom - area->top);

	short scale = (short)(((w < h) ? w : h) / GLYPH_ICON_SIZE);
	if (scale < 1) scale = 1;

	short icon_w = (short)(GLYPH_ICON_SIZE * scale);
	short icon_h = icon_w;
	if (icon_w > w) icon_w = w;
	if (icon_h > h) icon_h = h;

	Rect dst;
	dst.left = (short)(align_left ? area->left : area->left + (w - icon_w) / 2);
	dst.top = (short)(area->top + (h - icon_h) / 2);
	dst.right = (short)(dst.left + icon_w);
	dst.bottom = (short)(dst.top + icon_h);

	BitMap bm;
	bm.baseAddr = (Ptr)glyph_icon_bits[icon];
	bm.rowBytes = 2;
	SetRect(&bm.bounds, 0, 0, 16, GLYPH_ICON_SIZE);

	Rect src;
	SetRect(&src, 0, 0, GLYPH_ICON_SIZE, GLYPH_ICON_SIZE);

	// srcOr draws the set pixels in the foreground color and leaves the rest
	CopyBits(&bm, &((GrafPtr)con->win)->portBits, &src, &dst, srcOr, NULL);
}

// draw the icon for a cell: a double width character (emoji) gets both its
// cells; a narrow icon spreads from its cell into the next one if that is blank
// (prompts usually put a space after an icon), otherwise it gets just its cell
static void draw_cell_icon(struct ssheven_console* con, int icon, int col, int row, int wide, int next_is_blank)
{
	Rect area = cell_rect(con, col, row, con->win->portRect);
	int spread = !wide && next_is_blank && col + 1 < con->size_x;

	if ((wide || spread) && col + 1 < con->size_x) area.right += con->cell_width;

	draw_glyph_icon(con, icon, &area, spread);
}

// the color to draw an icon in: its own color (for emoji), unless that would
// vanish into the background, otherwise the text color
static draw_color icon_color(uint32_t own_color, draw_color text_fg, draw_color bg)
{
	if (own_color == GLYPH_TEXT_COLOR) return text_fg;

	uint32_t rgb = GLYPH_RGB_VALUE(own_color);
	draw_color c = has_color_qd ? (draw_color)rgb
		: qd_draw_color(idx2qd[rgb_to_ansi8((uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb)]);

	return (c == bg) ? text_fg : c;
}

// draw a powerline separator in the current foreground color, filling the cell
// one scanline at a time so nothing spills into neighboring cells
void draw_powerline_shape(uint32_t glyph, const Rect* cell)
{
	short w = (short)(cell->right - cell->left);
	short h = (short)(cell->bottom - cell->top);
	int round = (glyph == 0xE0B4 || glyph == 0xE0B6);
	int points_right = (glyph == 0xE0B0 || glyph == 0xE0B4);

	for (short y = 0; y < h; y++)
	{
		// distance from the vertical center, in half pixels
		short d = (short)(2 * y - (h - 1));
		if (d < 0) d = (short)-d;

		// width of the shape on this scanline, rounded up so the widest
		// part meets the edge of the cell
		short len;
		if (round)
			len = (short)((w * isqrt((short)(h * h - d * d)) + h - 1) / h);
		else
			len = (short)((w * (h - d) + h - 1) / h);

		if (len <= 0) continue;

		short v = (short)(cell->top + y);
		if (points_right)
		{
			MoveTo(cell->left, v);
			LineTo((short)(cell->left + len - 1), v);
		}
		else
		{
			MoveTo((short)(cell->right - len), v);
			LineTo((short)(cell->right - 1), v);
		}
	}
}

static void point_to_cell(struct ssheven_console* con, Point p, int* x, int* y)
{
	*x = p.h / con->cell_width;
	*y = p.v / con->cell_height;

	if (*x > con->size_x) *x = con->size_x;
	if (*y > con->size_y) *y = con->size_y;
}

void clear_selection(struct ssheven_console* con)
{
	con->select_start_x = -1;
	con->select_start_y = -1;
	con->select_end_x = -1;
	con->select_end_y = -1;
}

static void damage_selection(struct ssheven_console* con)
{
	// damage all rows that have part of the selection (TODO make this better)
	Rect topleft = cell_rect(con, 0, MIN(con->select_start_y, con->select_end_y), (con->win->portRect));
	Rect bottomright = cell_rect(con, con->size_x, MAX(con->select_start_y, con->select_end_y), (con->win->portRect));

	UnionRect(&topleft, &bottomright, &topleft);
	inval_console_rect(con, &topleft);
}

static void update_selection_end(struct ssheven_console* con)
{
	static int last_mouse_cell_x = -1;
	static int last_mouse_cell_y = -1;

	int new_mouse_cell_x;
	int new_mouse_cell_y;

	Point new_mouse;

	GetMouse(&new_mouse);
	point_to_cell(con, new_mouse, &new_mouse_cell_x, &new_mouse_cell_y);

	// only damage the selection if the mouse has moved outside of the last cell
	if (last_mouse_cell_x != new_mouse_cell_x || last_mouse_cell_y != new_mouse_cell_y)
	{
		// damage the old selection
		damage_selection(con);

		con->select_end_x = new_mouse_cell_x;
		con->select_end_y = new_mouse_cell_y;

		last_mouse_cell_x = new_mouse_cell_x;
		last_mouse_cell_y = new_mouse_cell_y;

		// damage the new selection
		damage_selection(con);
	}
}

static inline void prev(struct ssheven_console* con, int* x, int* y)
{
	if (*x == 0)
	{
		*x = con->size_x - 1;
		*y = (*y) - 1;
	}
	else
	{
		*x = (*x) - 1;
	}
}

static inline void next(struct ssheven_console* con, int* x, int* y)
{
	if (*x == con->size_x -1)
	{
		*x = 0;
		*y = (*y) + 1;
	}
	else
	{
		*x = (*x) + 1;
	}
}

static void select_word(struct ssheven_console* con)
{
	Point mouse;
	GetMouse(&mouse);

	VTermPos pos;
	point_to_cell(con, mouse, &pos.col, &pos.row);
	pos.col++;

	char c;

	VTermScreenCell vtsc = {0};

	// scan backwards from mouse click point
	while (!(pos.col == 0 && pos.row == 0))
	{
		prev(con, &pos.col, &pos.row);

		vterm_screen_get_cell(con->vts, pos, &vtsc);

		// TODO FIXME not really unicode safe
		c = (char)vtsc.chars[0];
		if (c == '\0' || c == ' ')
		{
			next(con, &pos.col, &pos.row);
			break;
		}
	}

	con->select_start_x = pos.col;
	con->select_start_y = pos.row;

	// scan forwards from mouse click point
	point_to_cell(con, mouse, &pos.col, &pos.row);
	pos.col--;

	while (!(pos.col == con->size_x - 1 && pos.row == con->size_y -1))
	{
		next(con, &pos.col, &pos.row);

		vterm_screen_get_cell(con->vts, pos, &vtsc);

		// TODO FIXME not really unicode safe
		c = (char)vtsc.chars[0];
		if (c == '\0' || c == ' ')
		{
			break;
		}
	}

	con->select_end_x = pos.col;
	con->select_end_y = pos.row;

	damage_selection(con);
}

// p is in window local coordinates
void mouse_click(struct ssheven_console* con, Point p, int click)
{
	static Point last_click;
	static unsigned last_click_time = 0;

	con->mouse_state = click;

	if (con->mouse_mode == CLICK_SEND)
	{
		int row = p.v / con->cell_height;
		int col = p.h / con->cell_width;
		vterm_mouse_move(con->vterm, row, col, VTERM_MOD_NONE);
		vterm_mouse_button(con->vterm, 1, click, VTERM_MOD_NONE);
	}
	else if (con->mouse_mode == CLICK_SELECT)
	{
		if (click)
		{
			// damage the old selection so it gets wiped from the screen
			damage_selection(con);
			last_click = p;

			// if it's a double click
			if (TickCount() - last_click_time < GetDblTime())
			{
				select_word(con);
			}
			else
			{
				point_to_cell(con, p, &con->select_start_x, &con->select_start_y);
				point_to_cell(con, p, &con->select_end_x, &con->select_end_y);

				update_selection_end(con);
			}

			last_click_time = TickCount();
		}
		else
		{
			int a, b, c, d;
			point_to_cell(con, last_click, &a, &b);
			point_to_cell(con, p, &c, &d);

			// if in same cell, cancel the selection
			//if (a == c && b == d) clear_selection(con);

			//update_selection_end(con);
		}
	}
}

size_t get_selection(struct ssheven_console* con, char** selection)
{
	if (con->select_start_x == -1 || con->select_start_y == -1)
	{
		*selection = NULL;
		return 0;
	}
	size_t a = (size_t)(con->select_start_x + con->select_start_y * con->size_x);
	size_t b = (size_t)(con->select_end_x + con->select_end_y * con->size_x);

	size_t len = MAX(a,b) - MIN(a,b) + 1;

	char* output = malloc(len);
	if (output == NULL)
	{
		*selection = NULL;
		return 0;
	}

	int start_row = MIN(con->select_start_y, con->select_end_y);
	int start_col = MIN(con->select_start_x, con->select_end_x);
	//int end_row = MAX(con->select_start_y, con->select_end_y);
	//int end_col = MAX(con->select_start_x, con->select_end_x);

	VTermPos pos = {.row = start_row, .col = start_col-1};
	VTermScreenCell vtsc = {0};

	for(size_t i = 0; i < len; i++)
	{
		next(con, &pos.col, &pos.row);

		vterm_screen_get_cell(con->vts, pos, &vtsc);

		// TODO FIXME not really unicode safe
		output[i] = (char)vtsc.chars[0];
	}

	output[len-1] = '\0';

	*selection = output;

	return len;
}

// TODO: find a way to render this once and then just paste it on
static inline void draw_resize_corner(struct ssheven_console* con)
{
	// draw the grow icon in the bottom right corner, but not the scroll bars
	// yes, this is really awkward
	MacRegion bottom_right_corner = { 10, con->win->portRect};
	MacRegion* brc = &bottom_right_corner;
	MacRegion** old = con->win->clipRgn;

	bottom_right_corner.rgnBBox.top = bottom_right_corner.rgnBBox.bottom - 15;
	bottom_right_corner.rgnBBox.left = bottom_right_corner.rgnBBox.right - 15;

	con->win->clipRgn = &brc;
	DrawGrowIcon(con->win);
	con->win->clipRgn = old;
}

static void draw_screen_color(struct ssheven_console* con, Rect* r)
{
	// don't clobber font settings
	short save_font      = qd.thePort->txFont;
	short save_font_size = qd.thePort->txSize;
	short save_font_face = qd.thePort->txFace;
	struct saved_colors save_font_colors;
	save_colors(&save_font_colors);

	TextFont(kFontIDMonaco);
	TextSize(prefs.font_size); // fn takes short
	TextFace(normal);
	BackColor(prefs.bg_color);
	ForeColor(prefs.fg_color);
	TextMode(srcOr); // or mode is faster for some common cases

	int select_start = -1;
	int select_end = -1;
	int i = 0;

	// only draw selection if we're not in clicky mode
	if (con->mouse_mode == CLICK_SELECT)
	{
		if (con->mouse_state) update_selection_end(con);

		if (con->select_start_x != -1)
		{
			int a = con->select_start_x + con->select_start_y * con->size_x;
			int b = con->select_end_x + con->select_end_y * con->size_x;

			if (a < b)
			{
				select_start = a;
				select_end = b;
			}
			else
			{
				select_start = b;
				select_end = a;
			}
		}
	}

	VTermScreenCell vtsc = {0};
	VTermPos pos = {.row = 0, .col = 0};

	char row_text[con->size_x];
	uint32_t row_shape[con->size_x];
	signed char row_icon[con->size_x];
	uint32_t row_icon_color[con->size_x];
	char row_wide[con->size_x];
	draw_color row_shape_color[con->size_x];
	draw_color row_bg[con->size_x];
	Rect run_rect;
	short vertical_offset = (short)(r->top + con->cell_height - font_offset + 2);
	short run_start_col, run_length;
	short run_face, next_face;
	draw_color run_fg, run_bg;
	draw_color next_fg, next_bg;

	for (pos.row = 0; pos.row < con->size_y; pos.row++)
	{
		run_length = 0;
		run_start_col = 0;
		run_rect = cell_rect(con, 0, pos.row, con->win->portRect);
		run_fg = run_bg = 0;
		run_face = normal;

		for (pos.col = 0; pos.col < con->size_x; pos.col++)
		{
			vterm_screen_get_cell(con->vts, pos, &vtsc);

			uint32_t glyph = vtsc.chars[0];
			row_shape[pos.col] = 0;
			const struct glyph_icon_mapping* icon = (glyph > 127) ? glyph_icon_lookup(glyph) : NULL;
			row_icon[pos.col] = (signed char)(icon ? icon->icon : -1);
			row_icon_color[pos.col] = icon ? icon->color : GLYPH_TEXT_COLOR;
			row_wide[pos.col] = (char)(vtsc.width > 1);

			if (is_powerline_shape(glyph))
			{
				// drawn after the row's text, so leave the cell blank
				row_shape[pos.col] = glyph;
				row_text[pos.col] = ' ';
			}
			else if (row_icon[pos.col] >= 0)
			{
				// same for icons
				row_text[pos.col] = ' ';
			}
			else
			{
				row_text[pos.col] = cell_to_char(&vtsc);
			}

			next_fg = resolve_color(con, &vtsc.fg, 0);
			next_bg = resolve_color(con, &vtsc.bg, 1);

			if (vtsc.attrs.reverse ^ (i < select_end && i >= select_start))
			{
				draw_color tmp = next_fg;
				next_fg = next_bg;
				next_bg = tmp;
			}

			// two different colors can round to the same Quickdraw color,
			// which would make the text invisible
			if (next_fg == next_bg && (row_text[pos.col] != ' ' || row_icon[pos.col] >= 0))
			{
				next_fg = contrasting(next_bg);
			}

			row_shape_color[pos.col] = next_fg;
			row_bg[pos.col] = next_bg;

			next_face = normal;
			if (vtsc.attrs.bold) next_face |= (condense|bold);
			if (vtsc.attrs.italic) next_face |= (condense|italic);
			if (vtsc.attrs.underline) next_face |= underline;

			// if we cannot add this cell to the run
			if (run_length > 0 && (next_fg != run_fg || next_bg != run_bg || next_face != run_face))
			{
				// draw what we've got so far
				apply_bg(run_bg);
				apply_fg(run_fg);
				EraseRect(&run_rect);
				MoveTo(run_rect.left, vertical_offset);
				TextFace(run_face);
				DrawText(row_text, run_start_col, run_length);

				// then start a new run at this cell
				run_start_col = (short)pos.col;
				run_rect = cell_rect(con, pos.col, pos.row, con->win->portRect);
				run_length = 0;
			}
			else if (run_length > 0)
			{
				run_rect.right += con->cell_width;
			}

			run_fg = next_fg;
			run_bg = next_bg;
			run_face = next_face;
			run_length++;

			i++;
		}

		// draw the last run in the row
		apply_bg(run_bg);
		apply_fg(run_fg);
		EraseRect(&run_rect);
		MoveTo(run_rect.left, vertical_offset);
		TextFace(run_face);
		DrawText(row_text, run_start_col, run_length);

		// then any powerline separators and icons on top
		for (int col = 0; col < con->size_x; col++)
		{
			if (row_shape[col])
			{
				Rect cell = cell_rect(con, col, pos.row, con->win->portRect);
				apply_fg(row_shape_color[col]);
				draw_powerline_shape(row_shape[col], &cell);
			}
			else if (row_icon[col] >= 0)
			{
				int next_is_blank = col + 1 < con->size_x && row_text[col + 1] == ' '
					&& row_shape[col + 1] == 0 && row_icon[col + 1] < 0
					&& row_bg[col + 1] == row_bg[col];

				apply_fg(icon_color(row_icon_color[col], row_shape_color[col], row_bg[col]));
				draw_cell_icon(con, row_icon[col], col, pos.row, row_wide[col], next_is_blank);
			}
		}

		vertical_offset += con->cell_height;
	}

	// do the cursor if needed
	if (con->cursor_state && con->cursor_visible)
	{
		Rect cursor = cell_rect(con, con->cursor_x, con->cursor_y, con->win->portRect);
		InvertRect(&cursor);
	}

	TextFont(save_font);
	TextSize(save_font_size);
	TextFace(save_font_face);
	restore_colors(&save_font_colors);

	draw_resize_corner(con);
}

static void erase_row(struct ssheven_console* con, int i)
{
	Rect left = cell_rect(con, 0, i, (con->win->portRect));
	Rect right = cell_rect(con, con->size_x, i, (con->win->portRect));
	right.right -= 8;

	UnionRect(&left, &right, &left);
	EraseRect(&left);
}

static void draw_screen_fast(struct ssheven_console* con, Rect* r)
{
	// don't clobber font settings
	short save_font      = qd.thePort->txFont;
	short save_font_size = qd.thePort->txSize;
	short save_font_face = qd.thePort->txFace;
	struct saved_colors save_font_colors;
	save_colors(&save_font_colors);

	TextFont(kFontIDMonaco);
	TextSize(prefs.font_size);
	TextFace(normal);
	BackColor(prefs.bg_color);
	ForeColor(prefs.fg_color);
	TextMode(srcOr); // or mode is faster for drawing black on white

	int select_start = -1;
	int select_end = -1;
	int i = 0;

	if (con->mouse_mode == CLICK_SELECT)
	{
		if (con->mouse_state) update_selection_end(con);

		if (con->select_start_x != -1)
		{
			int a = con->select_start_x + con->select_start_y * con->size_x;
			int b = con->select_end_x + con->select_end_y * con->size_x;

			if (a < b)
			{
				select_start = a;
				select_end = b;
			}
			else
			{
				select_start = b;
				select_end = a;
			}
		}
	}

	VTermPos pos = {.row = 0, .col = 0};

	char row_text[con->size_x];
	char row_invert[con->size_x];
	signed char row_icon[con->size_x];
	char row_wide[con->size_x];
	Rect cr;

	VTermScreenCell here = {0};

	short vertical_offset = (short)(r->top + con->cell_height - font_offset + 2);

	for (pos.row = 0; pos.row < con->size_y; pos.row++)
	{
		erase_row(con, pos.row);

		for (pos.col = 0; pos.col < con->size_x; pos.col++)
		{
			vterm_screen_get_cell(con->vts, pos, &here);

			uint32_t glyph = here.chars[0];
			const struct glyph_icon_mapping* icon = (glyph > 127) ? glyph_icon_lookup(glyph) : NULL;
			row_icon[pos.col] = (signed char)(icon ? icon->icon : -1);
			row_wide[pos.col] = (char)(here.width > 1);

			// icons are drawn after the row's text, so leave their cells blank
			row_text[pos.col] = (row_icon[pos.col] >= 0) ? ' ' : cell_to_char(&here);

			bool invert = here.attrs.reverse ^ (i < select_end && i >= select_start);
			row_invert[pos.col] = invert;

			i++;
		}

		MoveTo(r->left + 2, vertical_offset);
		DrawText(row_text, 0, con->size_x);

		for (int col = 0; col < con->size_x; col++)
		{
			if (row_icon[col] >= 0)
			{
				int next_is_blank = col + 1 < con->size_x && row_text[col + 1] == ' '
					&& row_icon[col + 1] < 0 && row_invert[col + 1] == row_invert[col];

				draw_cell_icon(con, row_icon[col], col, pos.row, row_wide[col], next_is_blank);
			}
		}

		for (int i = 0; i < con->size_x; i++)
		{
			if (row_invert[i])
			{
				cr = cell_rect(con, i, pos.row, con->win->portRect);
				InvertRect(&cr);
			}
		}
		vertical_offset += con->cell_height;
	}

	// do the cursor if needed
	if (con->cursor_state && con->cursor_visible)
	{
		Rect cursor = cell_rect(con, con->cursor_x, con->cursor_y, con->win->portRect);
		InvertRect(&cursor);
	}

	TextFont(save_font);
	TextSize(save_font_size);
	TextFace(save_font_face);
	restore_colors(&save_font_colors);

	//draw_resize_corner(con);
}

void draw_screen(struct ssheven_console* con, Rect* r)
{
	GrafPtr old_port;
	GetPort(&old_port);
	SetPort(con->win);

	if (prefs.display_mode == FASTEST)
	{
		draw_screen_fast(con, r);
	}
	else
	{
		draw_screen_color(con, r);
	}

	SetPort(old_port);
}


int is_printable(char c)
{
	if (c >= 32 && c <= 126) return 1; else return 0;
}

static void print_int(struct ssheven_console* con, int d)
{
	char itoc[] = {'0','1','2','3','4','5','6','7','8','9'};

	char buffer[12] = {0};
	int i = 10;
	int negative = 0;

	if (d == 0)
	{
		buffer[0] = '0';
		i = -1;
	}

	if (d < 0)
	{
		negative = 1;
		d *= -1;
	}

	for (; d > 0; i--)
	{
		buffer[i] = itoc[d % 10];
		d /= 10;
	}

	if (negative) buffer[i] = '-';

	print_string(con, buffer+i+1-negative);
}

// print to a session's terminal
void printf_i(struct session* s, const char* str, ...)
{
	struct ssheven_console* con = &s->con;
	va_list args;
	va_start(args, str);

	while (*str != '\0')
	{
		if (*str == '%')
		{
			str++;
			switch (*str)
			{
				case 'd':
					print_int(con, va_arg(args, int));
					break;
				case 's':
					print_string(con, va_arg(args, char*));
					break;
				case '\0':
					vterm_input_write(con->vterm, str-1, 1);
					break;
				default:
					va_arg(args, int); // ignore
					vterm_input_write(con->vterm, str-1, 2);
					break;
			}
		}
		else
		{
			vterm_input_write(con->vterm, str, 1);
		}

		str++;
	}

	va_end(args);
}

int bell(void* user)
{
	(void)user;
	if (prefs.audible_bell) SysBeep(30);

	return 1;
}

int movecursor(VTermPos pos, VTermPos oldpos, int visible, void *user)
{
	struct ssheven_console* con = user;

	// if the cursor is dark, invalidate that location
	if (con->cursor_state == 1)
	{
		Rect inval = cell_rect(con, con->cursor_x, con->cursor_y, (con->win->portRect));
		inval_console_rect(con, &inval);
	}

	con->cursor_x = pos.col;
	con->cursor_y = pos.row;

	return 1;
}

int damage(VTermRect rect, void *user)
{
	struct ssheven_console* con = user;

	Rect topleft = cell_rect(con, rect.start_col, rect.start_row, (con->win->portRect));
	Rect bottomright = cell_rect(con, rect.end_col, rect.end_row, (con->win->portRect));

	UnionRect(&topleft, &bottomright, &topleft);
	inval_console_rect(con, &topleft);

	return 1;
}

int settermprop(VTermProp prop, VTermValue *val, void *user)
{
	struct ssheven_console* con = user;

	switch (prop)
	{
		case VTERM_PROP_TITLE: // string
			// the window shows which host we're connected to instead (see
			// update_window_title); a prompt's title, like oh-my-posh's
			// "bash in erica", doesn't say which machine it is
			return 1;
		case VTERM_PROP_CURSORVISIBLE: // bool
			con->cursor_visible = val->boolean;
			return 1;
		case VTERM_PROP_MOUSE: // number
			// record whether or not the terminal wants mouse clicks
			con->mouse_mode = (val->number == VTERM_PROP_MOUSE_CLICK) ? CLICK_SEND : CLICK_SELECT;
			damage_selection(con);
			clear_selection(con);
			return 1;
		case VTERM_PROP_ALTSCREEN: // bool
		case VTERM_PROP_ICONNAME: // string
		case VTERM_PROP_REVERSE: //bool
		case VTERM_PROP_CURSORSHAPE: // number
		case VTERM_PROP_CURSORBLINK: // bool
		default:
			break;
	}

	return 0;
}

void output_callback(const char *s, size_t len, void *user)
{
	struct ssheven_console* con = user;
	ssh_write(con->session, (char*)s, len);
}

const VTermScreenCallbacks vtscrcb =
{
	.damage = damage,
	.moverect = NULL,
	.movecursor = movecursor,
	.settermprop = settermprop,
	.bell = bell,
	.resize = NULL,
	.sb_pushline = NULL,
	.sb_popline = NULL
};

// measure a character cell in the current font size
static void measure_cells(struct ssheven_console* con)
{
	short save_font = qd.thePort->txFont;
	short save_font_size = qd.thePort->txSize;
	short save_font_face = qd.thePort->txFace;

	TextFont(kFontIDMonaco);
	TextSize(prefs.font_size);
	TextFace(normal);

	FontInfo fi = {0};
	GetFontInfo(&fi);

	con->cell_height = (short)(fi.ascent + fi.descent + fi.leading + 1);
	font_offset = fi.descent;

	// you'd think fi.widMax would be the character width, but no
	con->cell_width = CharWidth(' ');

	TextFont(save_font);
	TextSize(save_font_size);
	TextFace(save_font_face);
}

void font_size_change(struct ssheven_console* con)
{
	clear_selection(con);

	// called from the preferences dialog, so measure and draw in the console
	GrafPtr old_port;
	GetPort(&old_port);
	SetPort(con->win);

	struct saved_colors save_font_colors;
	save_colors(&save_font_colors);

	BackColor(prefs.bg_color);
	ForeColor(prefs.fg_color);

	measure_cells(con);

	SizeWindow(con->win, (short)(con->cell_width * con->size_x + 4), (short)(con->cell_height * con->size_y + 4), true);
	EraseRect(&(con->win->portRect));
	inval_console_rect(con, &(con->win->portRect));

	restore_colors(&save_font_colors);

	SetPort(old_port);
}

void reset_console(struct ssheven_console* con)
{
	// erase this console's window, whichever window is the current port
	GrafPtr old_port;
	GetPort(&old_port);
	SetPort(con->win);

	struct saved_colors save;
	save_colors(&save);

	ForeColor(prefs.fg_color);
	BackColor(prefs.bg_color);

	EraseRect(&con->win->portRect);

	restore_colors(&save);
	SetPort(old_port);

	con->cursor_x = 0;
	con->cursor_y = 0;

	VTermState* vtermstate = vterm_obtain_state(con->vterm);
	vterm_state_reset(vtermstate, 1);

	VTermColor fg = { .type = VTERM_COLOR_INDEXED };
	fg.indexed.idx = qd2idx(prefs.fg_color);

	VTermColor bg  = { .type = VTERM_COLOR_INDEXED };
	bg.indexed.idx = qd2idx(prefs.bg_color);

	vterm_state_set_default_colors(vtermstate, &fg, &bg);

	vterm_output_set_callback(con->vterm, output_callback, con);

	con->vts = vterm_obtain_screen(con->vterm);
	vterm_screen_reset(con->vts, 1);
	vterm_screen_set_callbacks(con->vts, &vtscrcb, con);
}

// once, when starting up
void console_startup(void)
{
	detect_color_qd();
	initialize_unicode_map();
	initialize_glyph_icons();
	setup_key_translation();
}


// make a session's terminal window and terminal; returns 0 if there isn't
// enough memory (nothing is left allocated)
int console_open(struct session* s, short left, short top)
{
	struct ssheven_console* con = &s->con;

	con->session = s;
	con->size_x = 80;
	con->size_y = 24;
	con->select_start_x = con->select_start_y = -1;
	con->select_end_x = con->select_end_y = -1;
	con->cursor_visible = 1;
	con->mouse_mode = CLICK_SELECT;

	struct saved_colors save_font_colors;
	save_colors(&save_font_colors);

	measure_cells(con);

	Rect bounds;
	bounds.left = left;
	bounds.top = top;
	bounds.bottom = (short)(top + con->cell_height * con->size_y + 4);
	bounds.right = (short)(left + con->cell_width * con->size_x + 4);

	ConstStr255Param title = (ConstStr255Param)"\pssheven " SSHEVEN_VERSION;

	// a color window can show any RGB color; a plain one only the eight basic ones
	WindowPtr win;
	if (has_color_qd)
		win = (WindowPtr)NewCWindow(NULL, &bounds, title, true, documentProc, (WindowPtr)-1, true, (long)s);
	else
		win = NewWindow(NULL, &bounds, title, true, documentProc, (WindowPtr)-1, true, (long)s);

	if (win == NULL)
	{
		restore_colors(&save_font_colors);
		return 0;
	}

	SetPort(win);
	BackColor(prefs.bg_color);
	ForeColor(prefs.fg_color);
	EraseRect(&win->portRect);

	con->win = win;

	con->cursor_x = 0;
	con->cursor_y = 0;

	con->vterm = vterm_new(con->size_y, con->size_x);
	if (con->vterm == NULL)
	{
		DisposeWindow(win);
		con->win = NULL;
		set_console_port();
		return 0;
	}

	vterm_set_utf8(con->vterm, 1);
	VTermState* vtermstate = vterm_obtain_state(con->vterm);
	vterm_state_reset(vtermstate, 1);

	VTermColor fg = { .type = VTERM_COLOR_INDEXED };
	fg.indexed.idx = qd2idx(prefs.fg_color);

	VTermColor bg  = { .type = VTERM_COLOR_INDEXED };
	bg.indexed.idx = qd2idx(prefs.bg_color);

	vterm_state_set_default_colors(vtermstate, &fg, &bg);

	vterm_output_set_callback(con->vterm, output_callback, con);

	con->vts = vterm_obtain_screen(con->vterm);

	// full screen programs (vim, htop, less) switch to the alternate screen
	// and back when they exit, restoring what was there before; libvterm only
	// does that switch if the alternate screen's buffer exists
	vterm_screen_enable_altscreen(con->vts, 1);

	vterm_screen_reset(con->vts, 1);
	vterm_screen_set_callbacks(con->vts, &vtscrcb, con);

	restore_colors(&save_font_colors);
	return 1;
}

// free a session's terminal and close its window
void console_close(struct ssheven_console* con)
{
	if (con->vterm != NULL) vterm_free(con->vterm);
	con->vterm = NULL;
	con->vts = NULL;

	if (con->win != NULL) DisposeWindow(con->win);
	con->win = NULL;

	// the current port may have been the window
	set_console_port();
}

// TODO: make this update all the cells with the default colors
void update_console_colors(struct ssheven_console* con)
{
	VTermState* vtermstate = vterm_obtain_state(con->vterm);

	VTermColor fg = { .type = VTERM_COLOR_INDEXED };
	fg.indexed.idx = qd2idx(prefs.fg_color);

	VTermColor bg  = { .type = VTERM_COLOR_INDEXED };
	bg.indexed.idx = qd2idx(prefs.bg_color);

	vterm_state_set_default_colors(vtermstate, &fg, &bg);

	inval_console_rect(con, &(con->win->portRect));
}

