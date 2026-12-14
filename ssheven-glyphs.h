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
};

// which icon to draw for each code point; nf- names are Nerd Fonts' names
static const struct glyph_icon_mapping glyph_icon_map[] =
{
	{ 0xE0A0, ICON_BRANCH },       // powerline branch
	{ 0xE235, ICON_PYTHON },       // nf-fae-python
	{ 0xE285, ICON_CHEVRON },      // chevron some prompts end with
	{ 0xE5FE, ICON_FOLDER_OPEN },  // nf-custom-folder_open
	{ 0xE5FF, ICON_FOLDER },       // nf-custom-folder
	{ 0xE606, ICON_PYTHON },       // nf-seti-python
	{ 0xE617, ICON_HOME },         // nf-seti-home
	{ 0xE711, ICON_APPLE },        // nf-dev-apple
	{ 0xE725, ICON_BRANCH },       // nf-dev-git_branch
	{ 0xE73C, ICON_PYTHON },       // nf-dev-python
	{ 0xE795, ICON_TERMINAL },     // nf-dev-terminal
	{ 0xF004, ICON_HEART },        // nf-fa-heart
	{ 0xF005, ICON_STAR },         // nf-fa-star
	{ 0xF00C, ICON_CHECK },        // nf-fa-check
	{ 0xF00D, ICON_CROSS },        // nf-fa-times
	{ 0xF013, ICON_GEAR },         // nf-fa-cog
	{ 0xF015, ICON_HOME },         // nf-fa-home
	{ 0xF017, ICON_CLOCK },        // nf-fa-clock_o
	{ 0xF023, ICON_LOCK },         // nf-fa-lock
	{ 0xF040, ICON_PENCIL },       // nf-fa-pencil
	{ 0xF044, ICON_PENCIL },       // nf-fa-pencil_square_o
	{ 0xF046, ICON_CHECKBOX },     // nf-fa-check_square_o
	{ 0xF054, ICON_CHEVRON },      // nf-fa-chevron_right
	{ 0xF071, ICON_WARNING },      // nf-fa-exclamation_triangle
	{ 0xF07B, ICON_FOLDER },       // nf-fa-folder
	{ 0xF07C, ICON_FOLDER_OPEN },  // nf-fa-folder_open
	{ 0xF0AD, ICON_WRENCH },       // nf-fa-wrench
	{ 0xF0E7, ICON_BOLT },         // nf-fa-bolt
	{ 0xF114, ICON_FOLDER },       // nf-fa-folder_o
	{ 0xF115, ICON_FOLDER_OPEN },  // nf-fa-folder_open_o
	{ 0xF120, ICON_TERMINAL },     // nf-fa-terminal
	{ 0xF126, ICON_BRANCH },       // nf-fa-code_fork
	{ 0xF14A, ICON_CHECKBOX },     // nf-fa-check_square
	{ 0xF179, ICON_APPLE },        // nf-fa-apple
	{ 0xF186, ICON_MOON },         // nf-fa-moon_o
	{ 0xF187, ICON_BOX },          // nf-fa-archive
	{ 0xF1BB, ICON_TREE },         // nf-fa-tree
	{ 0xF418, ICON_BRANCH },       // nf-oct-git_branch
	{ 0xF42E, ICON_CHECK },        // nf-oct-check
	{ 0xF43A, ICON_CLOCK },        // nf-oct-clock
	{ 0xF456, ICON_LOCK },         // nf-oct-lock
	{ 0xF460, ICON_CHEVRON },      // nf-oct-chevron_right
	{ 0xF489, ICON_TERMINAL },     // nf-oct-terminal
	{ 0xF692, ICON_BOX },          // git stash in oh-my-posh themes (Nerd Fonts 2)
	{ 0xF7DB, ICON_HOME },         // home (Nerd Fonts 2)
	{ 0xF817, ICON_TERMINAL },     // SSH session in oh-my-posh themes (Nerd Fonts 2)
	{ 0xF820, ICON_PYTHON },       // python in oh-my-posh themes (Nerd Fonts 2)

	{ 0x23F0, ICON_CLOCK },        // alarm clock
	{ 0x2605, ICON_STAR },         // black star
	{ 0x2611, ICON_CHECKBOX },     // ballot box with check
	{ 0x263D, ICON_MOON },         // first quarter moon
	{ 0x263E, ICON_MOON },         // last quarter moon
	{ 0x2665, ICON_HEART },        // black heart suit
	{ 0x2699, ICON_GEAR },         // gear
	{ 0x26A0, ICON_WARNING },      // warning sign
	{ 0x26A1, ICON_BOLT },         // high voltage
	{ 0x2705, ICON_CHECK },        // white heavy check mark
	{ 0x270E, ICON_PENCIL },       // lower right pencil
	{ 0x270F, ICON_PENCIL },       // pencil
	{ 0x2713, ICON_CHECK },        // check mark
	{ 0x2714, ICON_CHECK },        // heavy check mark
	{ 0x2715, ICON_CROSS },        // multiplication x
	{ 0x2716, ICON_CROSS },        // heavy multiplication x
	{ 0x2717, ICON_CROSS },        // ballot x
	{ 0x2718, ICON_CROSS },        // heavy ballot x
	{ 0x2726, ICON_SPARKLES },     // black four pointed star
	{ 0x2727, ICON_SPARKLES },     // white four pointed star
	{ 0x2728, ICON_SPARKLES },     // sparkles
	{ 0x274C, ICON_CROSS },        // cross mark
	{ 0x2764, ICON_HEART },        // heavy black heart
	{ 0x2B50, ICON_STAR },         // white medium star
	{ 0x1F319, ICON_MOON },        // crescent moon
	{ 0x1F332, ICON_TREE },        // evergreen tree
	{ 0x1F333, ICON_TREE },        // deciduous tree
	{ 0x1F34E, ICON_APPLE },       // red apple
	{ 0x1F3E0, ICON_HOME },        // house
	{ 0x1F40D, ICON_PYTHON },      // snake
	{ 0x1F4C1, ICON_FOLDER },      // file folder
	{ 0x1F4C2, ICON_FOLDER_OPEN }, // open file folder
	{ 0x1F4E6, ICON_BOX },         // package
	{ 0x1F512, ICON_LOCK },        // lock
	{ 0x1F527, ICON_WRENCH },      // wrench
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

// the icon for a code point, or -1 if there isn't one
int glyph_icon_for(uint32_t codepoint)
{
	// cheap early out, every mapped code point is at least this high
	if (codepoint < 0x23F0) return -1;

	for (size_t i = 0; i < sizeof(glyph_icon_map) / sizeof(glyph_icon_map[0]); i++)
	{
		if (glyph_icon_map[i].codepoint == codepoint) return glyph_icon_map[i].icon;
	}

	return -1;
}
