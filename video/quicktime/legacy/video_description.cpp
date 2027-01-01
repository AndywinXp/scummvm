/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "video/quicktime/legacy/video_description.h"

#include "common/util.h"

namespace QuickTimeLegacy {

namespace {

const byte kMacColors16[16][3] = {
	{0xFF, 0xFF, 0xFF}, {0xFC, 0xF3, 0x05}, {0xFF, 0x64, 0x02}, {0xDD, 0x08, 0x06}, {0xF2, 0x08, 0x84}, {0x46, 0x00, 0xA5},
	{0x00, 0x00, 0xD4}, {0x02, 0xAB, 0xEA}, {0x1F, 0xB7, 0x14}, {0x00, 0x64, 0x11}, {0x56, 0x2C, 0x05}, {0x90, 0x71, 0x3A},
	{0xC0, 0xC0, 0xC0}, {0x80, 0x80, 0x80}, {0x40, 0x40, 0x40}, {0x00, 0x00, 0x00}
};

// The ramps of the colour table of 256 entries after its cube of 215 colours: red, green, blue and
// grey, each in these levels
const byte kRampLevels[10] = {0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11};

void setColor(byte *palette, uint index, byte red, byte green, byte blue) {
	palette[index * 3] = red;
	palette[index * 3 + 1] = green;
	palette[index * 3 + 2] = blue;
}

// The standard colour table of the Macintosh for 256 colours: the cube of six levels, the ramps
// and black last
void fillColors256(byte *palette) {
	for (uint i = 0; i < 215; i++)
		setColor(palette, i, (byte)(0x33 * (5 - i / 36)), (byte)(0x33 * (5 - (i / 6) % 6)), (byte)(0x33 * (5 - i % 6)));

	for (uint i = 0; i < 10; i++) {
		const byte level = kRampLevels[i];
		setColor(palette, 215 + i, level, 0, 0);
		setColor(palette, 225 + i, 0, level, 0);
		setColor(palette, 235 + i, 0, 0, level);
		setColor(palette, 245 + i, level, level, level);
	}

	setColor(palette, 255, 0, 0, 0);
}

// The tables that the original kept as resources, by id: 1, 2, 4 and 8 are the standard colours of
// the Macintosh and 33, 34, 36 and 40 the grey levels of 1, 2, 4 and 8 bits, white first
bool defaultTable(int id, byte *palette, uint &count) {
	memset(palette, 0, 256 * 3);

	switch (id) {
	case 1:
	case 33:
		setColor(palette, 0, 0xFF, 0xFF, 0xFF);
		count = 2;
		return true;
	case 2:
		for (uint i = 0; i < 4; i++) {
			const byte level[4] = {0xFF, 0xAC, 0x55, 0x00};
			setColor(palette, i, level[i], level[i], level[i]);
		}

		count = 4;
		return true;
	case 34:
		for (uint i = 0; i < 4; i++) {
			const byte level[4] = {0xFF, 0xAA, 0x55, 0x00};
			setColor(palette, i, level[i], level[i], level[i]);
		}

		count = 4;
		return true;
	case 4:
		for (uint i = 0; i < 16; i++)
			setColor(palette, i, kMacColors16[i][0], kMacColors16[i][1], kMacColors16[i][2]);

		count = 16;
		return true;
	case 36:
		for (uint i = 0; i < 16; i++)
			setColor(palette, i, (byte)(0xFF - 0x11 * i), (byte)(0xFF - 0x11 * i), (byte)(0xFF - 0x11 * i));

		count = 16;
		return true;
	case 8:
		fillColors256(palette);
		count = 256;
		return true;
	case 40:
		for (uint i = 0; i < 256; i++)
			setColor(palette, i, (byte)(255 - i), (byte)(255 - i), (byte)(255 - i));

		count = 256;
		return true;
	default:
		return false;
	}
}

// The colour table that the description carries: an entry goes where its value says, or in order
// when the table is indexed
void tableFromDescription(const QuickTime::ColorTable &table, byte *palette, uint &count) {
	const bool indexed = (table.flags & 0x8000) != 0;

	memset(palette, 0, 256 * 3);
	for (uint i = 0; i < table.entries.size(); i++) {
		const uint index = indexed ? i : table.entries[i].value;
		if (index <= 0xFF)
			setColor(palette, index, table.entries[i].red >> 8, table.entries[i].green >> 8, table.entries[i].blue >> 8);
	}

	count = MIN<uint>(table.entries.size(), 256);
}

} // End of anonymous namespace

VideoDescription::VideoDescription(QuickTime::ComponentManager &manager, const QuickTime::SampleDescription &entry, const QuickTime::ColorTable *movieTable)
		: _manager(manager), _entry(entry), _valid(true), _dataDepth(0), _paletteSize(0) {
	memset(_palette, 0, sizeof(_palette));

	const uint16 depth = entry.video.depth;
	switch (depth) {
	case 1:
	case 2:
	case 4:
	case 8:
	case 16:
	case 24:
	case 32:
		_dataDepth = (uint8)depth;
		break;
	case 33:
	case 34:
	case 36:
	case 40:
		_dataDepth = (uint8)(depth - 32);
		break;
	default:
		_valid = false;
		return;
	}

	if (_dataDepth != 2 && _dataDepth != 4 && _dataDepth != 8)
		return;

	// the grey depths name their table themselves; a colour depth looks at the id of the
	// description
	const int16 clutId = entry.video.clutId;
	if (movieTable && (depth > 32 || clutId > 0 || clutId == -1)) {
		tableFromDescription(*movieTable, _palette, _paletteSize);
	} else if (depth > 32) {
		_valid = defaultTable(depth, _palette, _paletteSize);
	} else if (clutId > 0 || clutId == -1) {
		_valid = defaultTable(clutId == -1 ? depth : clutId, _palette, _paletteSize);
	} else if (entry.video.hasColorTable) {
		tableFromDescription(entry.video.colorTable, _palette, _paletteSize);
	} else {
		_valid = false;
	}
}

VideoDescription::~VideoDescription() {
	closeCodec();
}

void VideoDescription::closeCodec() {
	if (_choice.instance)
		_manager.close(_choice.instance);

	_choice = QuickTime::DecompressorChoice();
}

} // End of namespace QuickTimeLegacy
