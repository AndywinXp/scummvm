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

#ifndef VIDEO_QUICKTIME_MODERN_TEXT_SAMPLE_H
#define VIDEO_QUICKTIME_MODERN_TEXT_SAMPLE_H

#include "common/array.h"
#include "common/rect.h"
#include "common/str.h"
#include "common/ustr.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

enum TextDisplayFlag : uint32 {
	kTextDontDisplay = 0x00000001,         // Nothing is written, the box is only filled.
	kTextDontAutoScale = 0x00000002,       // The text does not grow and shrink with the track.
	kTextClipToTextBox = 0x00000004,       // With kTextShrinkBoxToFit the track is only its box.
	kTextUseMovieBackground = 0x00000008,
	kTextShrinkBoxToFit = 0x00000010,      // With kTextClipToTextBox the track is only its box.
	kTextScrollIn = 0x00000020,
	kTextScrollOut = 0x00000040,
	kTextHorizontalScroll = 0x00000080,    // The scroll is sideways; otherwise it is vertical.
	kTextReverseScroll = 0x00000100,
	kTextContinuousScroll = 0x00000200,    // The text of the samples before is still scrolling out.
	kTextFlowHorizontally = 0x00000400,    // A sideways scroll that keeps the width of the box.
	kTextContinuousKaraoke = 0x00000800,   // The highlight starts at the first character.
	kTextDropShadow = 0x00001000,
	kTextAntiAlias = 0x00002000,
	kTextKeyedText = 0x00004000,           // The background of the text is not drawn.
	kTextInverseHighlight = 0x00008000,
	kTextColorHighlight = 0x00010000       // The highlight changes the colour of the characters.
};

static const uint32 kTextScrollMask = kTextScrollIn | kTextScrollOut;

// The number of the font that a name that the fonts do not have gives way to
static const int16 kApplicationFont = 1;

static const uint32 kTextNotOpaqueMask = kTextDropShadow | kTextAntiAlias | kTextKeyedText;

enum TextJustification {
	kTextJustifyLeftOrDefault = 0,
	kTextJustifyCenter = 1,
	kTextJustifyRight = -1,
	kTextJustifyLeft = -2
};

enum TextFace {
	kFaceBold = 1,
	kFaceItalic = 2,
	kFaceUnderline = 4,
	kFaceOutline = 8,
	kFaceShadow = 16,
	kFaceCondense = 32,
	kFaceExtend = 64
};

struct TextColor {
	uint16 red;
	uint16 green;
	uint16 blue;

	TextColor() : red(0), green(0), blue(0) {}
	TextColor(uint16 r, uint16 g, uint16 b) : red(r), green(g), blue(b) {}
	bool operator==(const TextColor &other) const { return red == other.red && green == other.green && blue == other.blue; }
	bool operator!=(const TextColor &other) const { return !(*this == other); }
};

/**
 * The style of a run of characters, as the style table of a sample and the
 * description keep it.
 */
struct TextStyle {
	int32 startChar;   // The first character of the run.
	int16 height;      // Of a line of this style, as the author's computer measured it.
	int16 ascent;
	int16 font;        // The number of a Macintosh font.
	uint8 face;        // TextFace bits.
	uint8 flags;
	int16 size;        // In points.
	TextColor color;

	TextStyle() : startChar(0), height(0), ascent(0), font(0), face(0), flags(0), size(0) {}
};

/**
 * The description of the samples of a text track: the display flags, the
 * justification, the background and the box of the text, and the style that
 * applies where a sample has none.
 */
struct TextDescription {
	uint32 displayFlags;
	int16 justification;       // A TextJustification.
	TextColor background;
	Common::Rect defaultBox;   // The text box of the samples that do not have their own; empty for the whole track.
	TextStyle defaultStyle;
	Common::String fontName;   // The name of the default font, empty when the description has none.
	bool hasImage;             // An 'idsc' atom after the name holds the description of a picture that the samples draw instead of their text.
	Common::Array<byte> imageDescription;   // The image description of that atom, from after its header to the end of the description.

	TextDescription() : displayFlags(0), justification(kTextJustifyCenter), hasImage(false) {}

	/**
	 * Read the fields of a description of the 'text' format.
	 *
	 * @param description  The description of the sample table; its data holds the
	 *                     fields from the display flags on.
	 * @return false for a description of another format. A description that is
	 *         shorter than its fields keeps zeros for the ones that are missing.
	 */
	bool parse(const QuickTime::SampleDescription &description);

	bool scrolls() const { return (displayFlags & kTextScrollMask) != 0; }
	bool scrollsSideways() const { return scrolls() && (displayFlags & kTextHorizontalScroll) != 0; }
	bool scrollsVertically() const { return scrolls() && (displayFlags & kTextHorizontalScroll) == 0; }
};

/** One step of a karaoke sample: the range that is highlighted until a time. */
struct KaraokeEntry {
	QuickTime::TimeValue endTime;  // The end of the step, counted from the start of the sample, in the time scale of the media.
	int16 startChar;
	int16 endChar;

	KaraokeEntry() : endTime(0), startChar(0), endChar(0) {}
};

/**
 * A link of the hypertext of a sample: a range of the text with a style and
 * the actions of its events.
 */
struct TextLink {
	int32 start;                        // The first character.
	int32 end;                          // One past the last.
	bool hasFace;
	uint8 face;
	bool hasColor;
	TextColor color;

	/**
	 * The actions that an event of the link runs: the event type and the atoms
	 * of its action list, as stored.
	 */
	struct Event {
		QuickTime::OSType type;
		Common::Array<byte> data;
		Event() : type(0) {}
	};
	Common::Array<Event> events;

	TextLink() : start(0), end(0), hasFace(false), face(0), hasColor(false) {}
};

/** A line of the metrics of a text that was made into a picture: the fields are the four words of the line table. */
struct TextMetricLine {
	int16 firstChar;
	int16 origin;            // Where the line starts across the direction of the text.
	int16 horizontalExtent;
	int16 verticalExtent;

	TextMetricLine() : firstChar(0), origin(0), horizontalExtent(0), verticalExtent(0) {}
};

/**
 * The 'metr' atom of a sample: the lines and the places of the characters of a text that the sample
 * carries as a picture, for the highlight to be drawn over the picture.
 */
struct TextMetrics {
	bool present;                       // The atom has a line table and a table of places.
	TextColor background;               // The colour of the picture under the text.
	uint32 characterCount;
	int16 layoutDirection;              // 2 for a text that runs down the page.
	int16 textLength;                   // The bytes of the text of the sample.
	Common::Array<TextMetricLine> lines;
	Common::Array<int16> positions;     // The place of each character along its line.

	TextMetrics() : present(false), characterCount(0), layoutDirection(0), textLength(0) {}
};

/**
 * What the extension atoms of a text sample say, as typed values.
 *
 * The text itself is kept as the bytes of the file with the encoding that goes
 * with them; textUnicode() turns them into characters.
 */
struct TextSample {
	Common::Array<byte> text;
	bool hasLength;                    // The sample starts with the length of the text (the format 'text'); the other format is all text.
	uint32 encoding;                   // The 'encd' value; 0 is the Macintosh Roman set.
	bool hasOriginal;                  // An 'orig' atom gave the text again, in the encoding of the computer that made the movie.
	uint32 originalEncoding;

	Common::Array<TextStyle> styles;   // The 'styl' table; empty when the sample has none.
	struct FontName {
		int16 id;
		Common::String name;
	};
	Common::Array<FontName> fonts;     // The 'ftab' table.
	Common::Array<Common::String> alternateFonts;   // The names of the 'altf' atom, for a description whose font the host has not.

	bool hasTextBox;                   // A 'tbox' atom gave a box of its own.
	Common::Rect textBox;

	int16 highlightStart;              // From 'hlit', -1 for none.
	int16 highlightEnd;
	bool hasHighlightColor;
	TextColor highlightColor;

	int16 shadowOffsetV;               // 'drpo', in pixels.
	int16 shadowOffsetH;
	int16 shadowTranslucency;          // 'drpt', 127 without the atom.

	uint32 scrollDelay;                // 'dlay', in the time scale of the media.
	Common::Array<KaraokeEntry> karaoke;
	bool hasKaraoke;

	Common::Array<byte> hyperText;     // The atom container of 'wtxt'.
	Common::Array<TextLink> links;

	Common::Array<byte> eventActions;        // The atom container of 'evnt': the actions of the events of the whole text (5.02).
	Common::Array<byte> frameLoadedActions;  // The atom container of 'fram': the actions of the frame loaded event (5.02).

	bool hasExtensions;                // The sample has atoms after its text.
	bool hasImage;                     // An 'imag' atom gave the description of a picture that is drawn in the place of the text.
	Common::Array<byte> imageDescription;   // From the header of the 'idsc' atom, as the record that the description is read from.
	Common::Array<byte> imageData;
	TextMetrics metrics;

	TextSample();

	/**
	 * Read a sample.
	 *
	 * @param bytes      The sample as the media stores it.
	 * @param format     The data format of its description: 'text' or 'texT'.
	 * @param withHyper  Read the hypertext atoms ('wtxt' and 'htxt').
	 * @param withOrig   Read the 'orig' atom that keeps the text of the author's computer.
	 * @param defaultShadow  The offset of the shadow of a sample that has no 'drpo' atom.
	 * @param withAlternateFonts  Read the 'altf' atom with the names of the fonts to try.
	 * @return false for a sample that is shorter than the text it declares
	 */
	bool parse(const Common::Array<byte> &bytes, QuickTime::OSType format, bool withHyper, bool withOrig, int16 defaultShadow, bool withAlternateFonts = false);

	/**
	 * The text as characters: the bytes of 'orig' when the sample has them, else
	 * the text, in the encoding that goes with them.
	 */
	Common::U32String textUnicode() const;

private:
	void readImage(const byte *payload, uint32 payloadSize);
	void readMetrics(const byte *payload, uint32 payloadSize, uint32 textLength);
};

bool parseHyperText(const Common::Array<byte> &container, Common::Array<TextLink> &links);

/**
 * Pick a step of a karaoke table for an elapsed time.
 *
 * It is the first step that does not end before the time. After the end of the
 * last step it is the number of steps, a step that does not exist: the text has
 * no highlight any more.
 *
 * @param elapsed  The time since the start of the sample.
 * @return the index of the step, -1 for a table without steps
 */
int karaokeStepAt(const Common::Array<KaraokeEntry> &entries, QuickTime::TimeValue elapsed);

} // End of namespace QuickTimeModern

#endif
