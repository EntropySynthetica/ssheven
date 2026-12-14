/*
 * ssheven
 *
 * Copyright (c) 2020 by cy384 <cy384@cy384.com>
 * See LICENSE file for details
 */

#pragma once
#include <stdint.h>
#include <stddef.h>

// Small pictures for characters Monaco can't show: emoji, and the icons that
// Nerd Fonts put in the Unicode Private Use Area, which shell prompts like
// oh-my-posh and starship use. Each icon is 8x8 pixels, drawn as ASCII art
// ('#' is a pixel), and several code points can share one icon.

#define GLYPH_ICON_SIZE 8

enum glyph_icon_id
{
	ICON_MOON,
	ICON_SPARKLES,
	ICON_TERMINAL,
	ICON_BRANCH,
	ICON_PENCIL,
	ICON_CHECKBOX,
	ICON_CHECK,
	ICON_CROSS,
	ICON_BOX,
	ICON_TREE,
	ICON_BOLT,
	ICON_WRENCH,
	ICON_FOLDER,
	ICON_FOLDER_OPEN,
	ICON_PYTHON,
	ICON_CHEVRON,
	ICON_HOME,
	ICON_LOCK,
	ICON_CLOCK,
	ICON_APPLE,
	ICON_WARNING,
	ICON_HEART,
	ICON_STAR,
	ICON_GEAR,
	ICON_COUNT
};

static const char* const glyph_icon_art[ICON_COUNT][GLYPH_ICON_SIZE] =
{
	[ICON_MOON] = {
		"..####..",
		".####...",
		"####....",
		"###.....",
		"###.....",
		"####....",
		".####...",
		"..####..",
	},
	[ICON_SPARKLES] = {
		"..#.....",
		"..#...#.",
		".###.###",
		"#####.#.",
		".###....",
		"..#..#..",
		"..#.###.",
		".....#..",
	},
	[ICON_TERMINAL] = {
		"########",
		"#......#",
		"#.#....#",
		"#..#...#",
		"#.#.##.#",
		"#......#",
		"########",
		"........",
	},
	[ICON_BRANCH] = {
		".#....#.",
		".#....#.",
		".#....#.",
		".#...#..",
		".#..#...",
		".#.#....",
		".##.....",
		".#......",
	},
	[ICON_PENCIL] = {
		"......#.",
		".....###",
		"....###.",
		"...###..",
		"..###...",
		".###....",
		"##......",
		"#.......",
	},
	[ICON_CHECKBOX] = {
		"########",
		"#......#",
		"#.....##",
		"#....#.#",
		"##..#..#",
		"#.##...#",
		"#..#...#",
		"########",
	},
	[ICON_CHECK] = {
		"........",
		"......##",
		".....##.",
		"#...##..",
		"##.##...",
		".###....",
		"..#.....",
		"........",
	},
	[ICON_CROSS] = {
		"##....##",
		".##..##.",
		"..####..",
		"...##...",
		"..####..",
		".##..##.",
		"##....##",
		"........",
	},
	[ICON_BOX] = {
		"########",
		"#......#",
		"########",
		"#......#",
		"#..##..#",
		"#......#",
		"#......#",
		"########",
	},
	[ICON_TREE] = {
		"...##...",
		"..####..",
		".######.",
		"..####..",
		".######.",
		"########",
		"...##...",
		"...##...",
	},
	[ICON_BOLT] = {
		"....##..",
		"...##...",
		"..##....",
		".######.",
		"....##..",
		"...##...",
		"..##....",
		".#......",
	},
	[ICON_WRENCH] = {
		".##.....",
		"#..#....",
		"#..##...",
		".####...",
		"....##..",
		".....##.",
		"......##",
		".......#",
	},
	[ICON_FOLDER] = {
		"........",
		"###.....",
		"#..####.",
		"#......#",
		"#......#",
		"#......#",
		"########",
		"........",
	},
	[ICON_FOLDER_OPEN] = {
		"........",
		"###.....",
		"#..####.",
		"#......#",
		"#.######",
		"##.....#",
		"#.....#.",
		"######..",
	},
	[ICON_PYTHON] = {
		"..####..",
		".#.####.",
		".######.",
		"....###.",
		".###....",
		".######.",
		".####.#.",
		"..####..",
	},
	[ICON_CHEVRON] = {
		"#.......",
		"##......",
		".##.....",
		"..##....",
		"..##....",
		".##.....",
		"##......",
		"#.......",
	},
	[ICON_HOME] = {
		"...##...",
		"..####..",
		".######.",
		"########",
		".#....#.",
		".#.##.#.",
		".#.##.#.",
		".######.",
	},
	[ICON_LOCK] = {
		"..####..",
		".#....#.",
		".#....#.",
		"########",
		"###..###",
		"###..###",
		"########",
		"########",
	},
	[ICON_CLOCK] = {
		"..####..",
		".#..#.#.",
		"#...#..#",
		"#...#..#",
		"#...##.#",
		"#......#",
		".#....#.",
		"..####..",
	},
	[ICON_APPLE] = {
		"....#...",
		"...#....",
		".##.##..",
		"#######.",
		"######..",
		"######..",
		"#######.",
		".##.##..",
	},
	[ICON_WARNING] = {
		"...##...",
		"...##...",
		"..#..#..",
		"..#..#..",
		".#.##.#.",
		".#....#.",
		"#..##..#",
		"########",
	},
	[ICON_HEART] = {
		"........",
		".##.##..",
		"#######.",
		"#######.",
		".#####..",
		"..###...",
		"...#....",
		"........",
	},
	[ICON_STAR] = {
		"...#....",
		"...#....",
		"#######.",
		".#####..",
		"..###...",
		".##.##..",
		".#...#..",
		"........",
	},
	[ICON_GEAR] = {
		"...##...",
		".######.",
		".##..##.",
		"###..###",
		"###..###",
		".##..##.",
		".######.",
		"...##...",
	},
};

struct glyph_icon_mapping
{
	uint32_t codepoint;
	uint8_t icon;
	uint32_t color; // GLYPH_TEXT_COLOR, or GLYPH_RGB(0xRRGGBB)
};

// Nerd Font icons and text symbols are drawn in the text's color; emoji are
// drawn in their own colors, as modern terminals show them
#define GLYPH_TEXT_COLOR 0
#define GLYPH_RGB(rgb) (0x01000000UL | (rgb))
#define GLYPH_RGB_VALUE(color) ((color) & 0xFFFFFFUL)

#define EMOJI_YELLOW GLYPH_RGB(0xFFD23F)
#define EMOJI_RED    GLYPH_RGB(0xE0302F)
#define EMOJI_GREEN  GLYPH_RGB(0x3FA34D)
#define EMOJI_ORANGE GLYPH_RGB(0xF2B33D)
#define EMOJI_BROWN  GLYPH_RGB(0xC4924F)
#define EMOJI_GRAY   GLYPH_RGB(0x9AA4AE)

// which icon to draw for each code point; nf- names are Nerd Fonts' names
static const struct glyph_icon_mapping glyph_icon_map[] =
{
	{ 0xE0A0, ICON_BRANCH, GLYPH_TEXT_COLOR },     // powerline branch
	{ 0xE235, ICON_PYTHON, GLYPH_TEXT_COLOR },     // nf-fae-python
	{ 0xE285, ICON_CHEVRON, GLYPH_TEXT_COLOR },    // chevron some prompts end with
	{ 0xE5FE, ICON_FOLDER_OPEN, GLYPH_TEXT_COLOR }, // nf-custom-folder_open
	{ 0xE5FF, ICON_FOLDER, GLYPH_TEXT_COLOR },     // nf-custom-folder
	{ 0xE606, ICON_PYTHON, GLYPH_TEXT_COLOR },     // nf-seti-python
	{ 0xE617, ICON_HOME, GLYPH_TEXT_COLOR },       // nf-seti-home
	{ 0xE711, ICON_APPLE, GLYPH_TEXT_COLOR },      // nf-dev-apple
	{ 0xE725, ICON_BRANCH, GLYPH_TEXT_COLOR },     // nf-dev-git_branch
	{ 0xE73C, ICON_PYTHON, GLYPH_TEXT_COLOR },     // nf-dev-python
	{ 0xE795, ICON_TERMINAL, GLYPH_TEXT_COLOR },   // nf-dev-terminal
	{ 0xF004, ICON_HEART, GLYPH_TEXT_COLOR },      // nf-fa-heart
	{ 0xF005, ICON_STAR, GLYPH_TEXT_COLOR },       // nf-fa-star
	{ 0xF00C, ICON_CHECK, GLYPH_TEXT_COLOR },      // nf-fa-check
	{ 0xF00D, ICON_CROSS, GLYPH_TEXT_COLOR },      // nf-fa-times
	{ 0xF013, ICON_GEAR, GLYPH_TEXT_COLOR },       // nf-fa-cog
	{ 0xF015, ICON_HOME, GLYPH_TEXT_COLOR },       // nf-fa-home
	{ 0xF017, ICON_CLOCK, GLYPH_TEXT_COLOR },      // nf-fa-clock_o
	{ 0xF023, ICON_LOCK, GLYPH_TEXT_COLOR },       // nf-fa-lock
	{ 0xF040, ICON_PENCIL, GLYPH_TEXT_COLOR },     // nf-fa-pencil
	{ 0xF044, ICON_PENCIL, GLYPH_TEXT_COLOR },     // nf-fa-pencil_square_o
	{ 0xF046, ICON_CHECKBOX, GLYPH_TEXT_COLOR },   // nf-fa-check_square_o
	{ 0xF054, ICON_CHEVRON, GLYPH_TEXT_COLOR },    // nf-fa-chevron_right
	{ 0xF071, ICON_WARNING, GLYPH_TEXT_COLOR },    // nf-fa-exclamation_triangle
	{ 0xF07B, ICON_FOLDER, GLYPH_TEXT_COLOR },     // nf-fa-folder
	{ 0xF07C, ICON_FOLDER_OPEN, GLYPH_TEXT_COLOR }, // nf-fa-folder_open
	{ 0xF0AD, ICON_WRENCH, GLYPH_TEXT_COLOR },     // nf-fa-wrench
	{ 0xF0E7, ICON_BOLT, GLYPH_TEXT_COLOR },       // nf-fa-bolt
	{ 0xF114, ICON_FOLDER, GLYPH_TEXT_COLOR },     // nf-fa-folder_o
	{ 0xF115, ICON_FOLDER_OPEN, GLYPH_TEXT_COLOR }, // nf-fa-folder_open_o
	{ 0xF120, ICON_TERMINAL, GLYPH_TEXT_COLOR },   // nf-fa-terminal
	{ 0xF126, ICON_BRANCH, GLYPH_TEXT_COLOR },     // nf-fa-code_fork
	{ 0xF14A, ICON_CHECKBOX, GLYPH_TEXT_COLOR },   // nf-fa-check_square
	{ 0xF179, ICON_APPLE, GLYPH_TEXT_COLOR },      // nf-fa-apple
	{ 0xF186, ICON_MOON, GLYPH_TEXT_COLOR },       // nf-fa-moon_o
	{ 0xF187, ICON_BOX, GLYPH_TEXT_COLOR },        // nf-fa-archive
	{ 0xF1BB, ICON_TREE, GLYPH_TEXT_COLOR },       // nf-fa-tree
	{ 0xF418, ICON_BRANCH, GLYPH_TEXT_COLOR },     // nf-oct-git_branch
	{ 0xF42E, ICON_CHECK, GLYPH_TEXT_COLOR },      // nf-oct-check
	{ 0xF43A, ICON_CLOCK, GLYPH_TEXT_COLOR },      // nf-oct-clock
	{ 0xF456, ICON_LOCK, GLYPH_TEXT_COLOR },       // nf-oct-lock
	{ 0xF460, ICON_CHEVRON, GLYPH_TEXT_COLOR },    // nf-oct-chevron_right
	{ 0xF489, ICON_TERMINAL, GLYPH_TEXT_COLOR },   // nf-oct-terminal
	{ 0xF692, ICON_BOX, GLYPH_TEXT_COLOR },        // git stash in oh-my-posh themes (Nerd Fonts 2)
	{ 0xF7DB, ICON_HOME, GLYPH_TEXT_COLOR },       // home (Nerd Fonts 2)
	{ 0xF817, ICON_TERMINAL, GLYPH_TEXT_COLOR },   // SSH session in oh-my-posh themes (Nerd Fonts 2)
	{ 0xF820, ICON_PYTHON, GLYPH_TEXT_COLOR },     // python in oh-my-posh themes (Nerd Fonts 2)

	{ 0x23F0, ICON_CLOCK, EMOJI_RED },             // alarm clock
	{ 0x2605, ICON_STAR, GLYPH_TEXT_COLOR },       // black star
	{ 0x2611, ICON_CHECKBOX, GLYPH_TEXT_COLOR },   // ballot box with check
	{ 0x263D, ICON_MOON, GLYPH_TEXT_COLOR },       // first quarter moon
	{ 0x263E, ICON_MOON, GLYPH_TEXT_COLOR },       // last quarter moon
	{ 0x2665, ICON_HEART, GLYPH_TEXT_COLOR },      // black heart suit
	{ 0x2699, ICON_GEAR, GLYPH_TEXT_COLOR },       // gear
	{ 0x26A0, ICON_WARNING, GLYPH_TEXT_COLOR },    // warning sign
	{ 0x26A1, ICON_BOLT, EMOJI_YELLOW },           // high voltage
	{ 0x2705, ICON_CHECK, EMOJI_GREEN },           // white heavy check mark
	{ 0x270E, ICON_PENCIL, GLYPH_TEXT_COLOR },     // lower right pencil
	{ 0x270F, ICON_PENCIL, GLYPH_TEXT_COLOR },     // pencil
	{ 0x2713, ICON_CHECK, GLYPH_TEXT_COLOR },      // check mark
	{ 0x2714, ICON_CHECK, GLYPH_TEXT_COLOR },      // heavy check mark
	{ 0x2715, ICON_CROSS, GLYPH_TEXT_COLOR },      // multiplication x
	{ 0x2716, ICON_CROSS, GLYPH_TEXT_COLOR },      // heavy multiplication x
	{ 0x2717, ICON_CROSS, GLYPH_TEXT_COLOR },      // ballot x
	{ 0x2718, ICON_CROSS, GLYPH_TEXT_COLOR },      // heavy ballot x
	{ 0x2726, ICON_SPARKLES, GLYPH_TEXT_COLOR },   // black four pointed star
	{ 0x2727, ICON_SPARKLES, GLYPH_TEXT_COLOR },   // white four pointed star
	{ 0x2728, ICON_SPARKLES, EMOJI_YELLOW },       // sparkles
	{ 0x274C, ICON_CROSS, EMOJI_RED },             // cross mark
	{ 0x2764, ICON_HEART, EMOJI_RED },             // heavy black heart
	{ 0x2B50, ICON_STAR, EMOJI_YELLOW },           // white medium star
	{ 0x1F319, ICON_MOON, EMOJI_YELLOW },          // crescent moon
	{ 0x1F332, ICON_TREE, EMOJI_GREEN },           // evergreen tree
	{ 0x1F333, ICON_TREE, EMOJI_GREEN },           // deciduous tree
	{ 0x1F34E, ICON_APPLE, EMOJI_RED },            // red apple
	{ 0x1F3E0, ICON_HOME, EMOJI_ORANGE },          // house
	{ 0x1F40D, ICON_PYTHON, EMOJI_GREEN },         // snake
	{ 0x1F4C1, ICON_FOLDER, EMOJI_ORANGE },        // file folder
	{ 0x1F4C2, ICON_FOLDER_OPEN, EMOJI_ORANGE },   // open file folder
	{ 0x1F4E6, ICON_BOX, EMOJI_BROWN },            // package
	{ 0x1F512, ICON_LOCK, EMOJI_ORANGE },          // lock
	{ 0x1F527, ICON_WRENCH, EMOJI_GRAY },          // wrench
};

// the icons as 1 bit bitmaps, 16 pixels wide since a BitMap's rowBytes must
// be even; only the left GLYPH_ICON_SIZE pixels are used
static uint16_t glyph_icon_bits[ICON_COUNT][GLYPH_ICON_SIZE];

void initialize_glyph_icons(void)
{
	for (int icon = 0; icon < ICON_COUNT; icon++)
	{
		for (int row = 0; row < GLYPH_ICON_SIZE; row++)
		{
			uint16_t bits = 0;
			for (int col = 0; col < GLYPH_ICON_SIZE; col++)
			{
				if (glyph_icon_art[icon][row][col] == '#') bits |= (uint16_t)(0x8000 >> col);
			}
			glyph_icon_bits[icon][row] = bits;
		}
	}
}

// the icon for a code point, or NULL if there isn't one
const struct glyph_icon_mapping* glyph_icon_lookup(uint32_t codepoint)
{
	// cheap early out, every mapped code point is at least this high
	if (codepoint < 0x23F0) return NULL;

	for (size_t i = 0; i < sizeof(glyph_icon_map) / sizeof(glyph_icon_map[0]); i++)
	{
		if (glyph_icon_map[i].codepoint == codepoint) return &glyph_icon_map[i];
	}

	return NULL;
}
