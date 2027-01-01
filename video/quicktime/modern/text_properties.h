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

#ifndef VIDEO_QUICKTIME_MODERN_TEXT_PROPERTIES_H
#define VIDEO_QUICKTIME_MODERN_TEXT_PROPERTIES_H

#include "common/array.h"
#include "common/rect.h"

#include "video/quicktime/modern/text_sample.h"

namespace QuickTimeModern {

/**
 * The properties of a text track that can be set and read: the numbers that the text
 * property calls of a text handler take. The release 4.1.2 sets the first fourteen, the
 * release 5.02 sets the first twenty one and reads them and three more.
 */
enum TextProperty {
	kTextPropertyText = 1,               // The text, as the bytes of the sample.
	kTextPropertyTextBytes = 2,          // The same, for a program that has no handle.
	kTextPropertyStyle = 3,              // The font, face, size and colour of the characters that are selected.
	kTextPropertySelection = 4,          // The first and the last character of the selection.
	kTextPropertyBackColor = 5,
	kTextPropertyForeColor = 6,          // The colour of the selected characters.
	kTextPropertyFace = 7,               // A face; with a number in its upper half it is switched on and off.
	kTextPropertyFont = 8,
	kTextPropertySize = 9,
	kTextPropertyAlignment = 10,
	kTextPropertyHilite = 11,            // Characters that are highlighted, and the colour.
	kTextPropertyDropShadow = 12,        // The offset and the translucency of the shadow.
	kTextPropertyDisplayFlags = 13,
	kTextPropertyScroll = 14,            // The delay of the scroll.
	kTextPropertyRelativeScroll = 15,    // 5.02: move the text box by a distance.
	kTextPropertyHyperTextFace = 16,     // 5.02: the face of a link.
	kTextPropertyHyperTextColor = 17,    // 5.02: the colour of a link.
	kTextPropertyKeyEntry = 18,          // 5.02: a key that is typed in.
	kTextPropertyMouseDown = 19,         // 5.02: a click at a point.
	kTextPropertyTextBox = 20,
	kTextPropertyEditState = 21,         // 5.02: bit 0 the text takes keys and clicks, bit 1 it may be changed.
	kTextPropertyLength = 22,            // 5.02: the number of bytes of the text (read only).
	kTextPropertyActiveLink = 23,        // 5.02: the link whose behavior is on (read only).
	kTextPropertyActiveLinkText = 24     // 5.02: the text of that link (read only).
};

/**
 * What one property takes or gives. The fields that a property uses are named with it in
 * TextProperty; the others are not looked at.
 */
struct TextPropertyData {
	Common::Array<byte> bytes;    // The text (1, 2; 1 and 24 read).
	TextStyle style;              // 3: the font, the face, the size and the colour.
	TextColor color;              // 5, 6, 11 and 17.
	int32 number;                 // 7, 8, 9, 13, 14, 18, 21 and the numbers that 22 and 23 read.
	int32 start;                  // 4 and 11: the first character and the one after the last.
	int32 end;
	int16 alignment;              // 10.
	Common::Rect box;             // 20.
	Common::Point point;          // 12 the offset of the shadow, 15 the distance of the scroll, 19 the place of the click.
	int16 transparency;           // 12.
	int16 linkIndex;              // 16 and 17: the link, counted from 1.
	byte face[4];                 // 16: the four bytes of the face of the link.

	TextPropertyData() : number(0), start(0), end(0), alignment(0), transparency(0), linkIndex(0) {
		face[0] = face[1] = face[2] = face[3] = 0;
	}
};

} // End of namespace QuickTimeModern

#endif
