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

#ifndef VIDEO_QUICKTIME_LEGACY_VIDEO_DESCRIPTION_H
#define VIDEO_QUICKTIME_LEGACY_VIDEO_DESCRIPTION_H

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/component/negotiation.h"

namespace QuickTimeLegacy {

/**
 * One sample description of a video track as the player uses it: the size, the
 * depth and the colour table of its images, and the decompressor that is open
 * for it. The description is made when the track is built; the decompressor
 * is opened when the description is first used.
 */
class VideoDescription {
public:
	/**
	 * @param movieTable  The colour table of the movie ('ctab') for the releases that use it, or 0. It
	 *                    is the table of the images of the grey depths and of the colour depths whose
	 *                    description names one of the standard tables; a description that carries a
	 *                    table of its own keeps it.
	 */
	VideoDescription(QuickTime::ComponentManager &manager, const QuickTime::SampleDescription &entry, const QuickTime::ColorTable *movieTable);
	~VideoDescription();

	/**
	 * Whether the images of the description can be shown: its depth is known
	 * and the colour table of an indexed depth could be found.
	 */
	bool isValid() const { return _valid; }

	QuickTime::OSType codec() const { return _entry.format; }
	uint16 width() const { return _entry.video.width; }
	uint16 height() const { return _entry.video.height; }

	/**
	 * Return the depth as the file says it: 1 to 32, or 33 to 40 for grey
	 * levels.
	 */
	uint16 depth() const { return _entry.video.depth; }

	/** Return the bits of the pixels: 1, 2, 4, 8, 16, 24 or 32. */
	uint8 dataDepth() const { return _dataDepth; }

	/**
	 * Return the id of the colour table in the file: 0 for the table in the
	 * description, -1 for the one of the depth.
	 */
	int16 clutId() const { return _entry.video.clutId; }

	/**
	 * Return the red, green and blue bytes of the colour table, or 0 for the
	 * depths that have none.
	 */
	const byte *palette() const { return _paletteSize ? _palette : nullptr; }

	uint paletteSize() const { return _paletteSize; }

	const QuickTime::SampleDescription &entry() const { return _entry; }

	/**
	 * Return the decompressor that won the negotiation.
	 *
	 * It stays open until closeCodec().
	 */
	QuickTime::DecompressorChoice &choice() { return _choice; }

	/** Close the decompressor, so that the next use negotiates again. */
	void closeCodec();

private:
	QuickTime::ComponentManager &_manager;
	const QuickTime::SampleDescription &_entry;
	QuickTime::DecompressorChoice _choice;
	bool _valid;
	uint8 _dataDepth;
	uint _paletteSize;
	byte _palette[256 * 3];
};

} // End of namespace QuickTimeLegacy

#endif
