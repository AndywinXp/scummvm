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

#ifndef VIDEO_QUICKTIME_MODERN_SPRITE_FORMAT_H
#define VIDEO_QUICKTIME_MODERN_SPRITE_FORMAT_H

#include "common/endian.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/common/atom_container.h"

namespace QuickTimeModern {

/**
 * What the files of the sprite handler share: the atoms of a key sample and of
 * the property atoms of a track, and the readers of the values that the atoms
 * hold.
 */
namespace SpriteFormat {

using namespace QuickTime;

// The atoms of a key sample and of the property atoms of a track
const OSType kTagSprite = MKTAG('s', 'p', 'r', 't');
const OSType kTagShared = MKTAG('d', 'f', 'l', 't');
const OSType kTagImages = MKTAG('i', 'm', 'c', 't');
const OSType kTagImage = MKTAG('i', 'm', 'a', 'g');
const OSType kTagImageData = MKTAG('i', 'm', 'd', 'a');
const OSType kTagRegistration = MKTAG('i', 'm', 'r', 'g');
const OSType kTagGroup = MKTAG('i', 'm', 'g', 'r');
const OSType kTagDefaultImage = MKTAG('d', 'e', 'f', 'i');
// The data reference of an image that is a file of its own, and the type of that reference
const OSType kTagImageReference = MKTAG('i', 'm', 'r', 'e');
const OSType kTagImageReferenceType = MKTAG('i', 'm', 'r', 't');
// The variables that a key sample starts the track with: texts and numbers, each named by the id
// of its atom
const OSType kTagVariables = MKTAG('v', 'a', 'r', 's');
const OSType kTagTextVariable = MKTAG('s', 't', 'r', 'v');
const OSType kTagNumberVariable = MKTAG('f', 'l', 'o', 'v');
// The graphics mode of the pictures that carry an alpha of their colour, after the ones that the
// compositor names
const uint16 kModeColorAlpha = 261;

// The numbers of the atoms of the properties of a sprite
const OSType kAtomMatrix = 1;
const OSType kAtomVisible = 4;
const OSType kAtomLayer = 5;
const OSType kAtomGraphicsMode = 6;
const OSType kAtomImageIndex = 100;
const OSType kAtomActionHandler = 8;   // From 4.1.2: the sprite whose actions the sprite runs.

// The numbers of the atoms of the properties of a track
const OSType kAtomBackgroundColor = 101;
const OSType kAtomOffscreenDepth = 102;
const OSType kAtomSampleFormat = 103;
const OSType kAtomScaleSprites = 104;
const OSType kAtomHasActions = 105;
const OSType kAtomTrackVisible = 106;
const OSType kAtomIdleFrequency = 107;

// The property atom that says the sprites take the keys (5.02)
const OSType kAtomKeyEntry = MKTAG('k', 'e', 'd', 't');

// The atoms of a sprite atom and of a key sample that the events use
const OSType kTagEvent = MKTAG('e', 'v', 'n', 't');
const OSType kTagFrameEvent = MKTAG('f', 'r', 'a', 'm');
const OSType kTagBehavior = MKTAG('b', 'e', 'h', 'a');

// What the movie can add to the flags of a task, from 4.1.2: bring the events up to date and draw
// nothing, and the movie is a movie of a track of another one
const uint32 kTaskFlagNoDraw = 0x0800;
const uint32 kTaskFlagChildMovie = 0x1000;

const OSType kActionsCharacteristic = MKTAG('a', 'c', 't', 'n');
const OSType kKeyFocusCharacteristic = MKTAG('k', 'e', 'y', 'f');
const OSType kZlibCompressor = MKTAG('z', 'l', 'i', 'b');

// A sprite that nothing says anything of is not shown, has no matrix, is in layer 0 and copies
const uint16 kDefaultMode = kModeDitherCopy;

// The bits of the flags of a record: a property was set by a sample after the key sample, or by the
// host
inline uint32 deltaBit(int property) { return 1u << property; }
inline uint32 overrideBit(int property) { return 1u << (property + 8); }

inline bool readMatrix(const QuickTime::AtomContainer &atoms, QuickTime::AtomContainer::Atom atom, Matrix &matrix) {
	byte raw[36];
	if (atoms.copyData(atom, raw, sizeof(raw)) != (int)sizeof(raw))
		return false;

	for (uint i = 0; i < 9; i++)
		matrix.m[i / 3][i % 3] = (Fixed)READ_BE_UINT32(raw + i * 4);

	return true;
}

inline bool readInt16(const QuickTime::AtomContainer &atoms, QuickTime::AtomContainer::Atom atom, int16 &value) {
	byte raw[2];
	if (atoms.copyData(atom, raw, sizeof(raw)) != (int)sizeof(raw))
		return false;

	value = (int16)READ_BE_UINT16(raw);
	return true;
}

inline bool readMode(const QuickTime::AtomContainer &atoms, QuickTime::AtomContainer::Atom atom, GraphicsMode &mode) {
	byte raw[10];
	if (atoms.copyData(atom, raw, sizeof(raw)) != (int)sizeof(raw))
		return false;

	mode.mode = (uint16)READ_BE_UINT32(raw);
	for (uint i = 0; i < 3; i++)
		mode.opColor[i] = READ_BE_UINT16(raw + 4 + i * 2);

	return true;
}

} // End of namespace SpriteFormat

} // End of namespace QuickTimeModern

#endif
