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

#include "video/quicktime/modern/text_sample.h"

#include "common/endian.h"
#include "common/str-enc.h"
#include "common/util.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTextFormat = MKTAG('t', 'e', 'x', 't');
const OSType kTextNoLengthFormat = MKTAG('t', 'e', 'X', 't');

// The fixed part of a description, as far as the data holds it: what is missing reads as 0
class Fields {
public:
	explicit Fields(const Common::Array<byte> &data) : _data(data) {}

	byte u8(uint offset) const { return offset < _data.size() ? _data[offset] : 0; }
	uint16 u16(uint offset) const { return (uint16)((u8(offset) << 8) | u8(offset + 1)); }
	uint32 u32(uint offset) const { return ((uint32)u16(offset) << 16) | u16(offset + 2); }

private:
	const Common::Array<byte> &_data;
};

// A rectangle from the four numbers of a box of the file, which need not be the right way up
Common::Rect boxOf(int16 top, int16 left, int16 bottom, int16 right) {
	Common::Rect box;
	box.top = top;
	box.left = left;
	box.bottom = bottom;
	box.right = right;
	return box;
}

const uint kDescriptionFlags = 0;
const uint kDescriptionJustification = 4;
const uint kDescriptionBackground = 8;
const uint kDescriptionBox = 14;
const uint kDescriptionStyle = 22;
const uint kDescriptionName = 42;

// The bytes of the description that come before its fields
const uint32 kDescriptionHeaderSize = 16;

// An atom container: a header of 12 bytes, then atoms whose header of 20 bytes has the size, the
// type, the id and the number of children
class AtomContainer {
public:
	explicit AtomContainer(const Common::Array<byte> &data) : _data(data) {}

	// The offset of the nth child of a type, counted from 1; the root is the parent 0. 0 when there
	// is none.
	uint32 child(uint32 parent, OSType type, int index) const {
		const uint32 parentOffset = parent ? parent : 12;
		if (!isAtom(parentOffset))
			return 0;

		const uint count = READ_BE_UINT16(&_data[parentOffset + 14]);
		uint32 cursor = parentOffset + 20;
		int seen = 0;
		for (uint i = 0; i < count; i++) {
			if (!isAtom(cursor))
				return 0;

			if (READ_BE_UINT32(&_data[cursor + 4]) == type && ++seen == index)
				return cursor;

			cursor += READ_BE_UINT32(&_data[cursor]);
		}

		return 0;
	}

	int count(uint32 parent, OSType type) const {
		int result = 0;
		while (child(parent, type, result + 1))
			result++;

		return result;
	}

	// The data of an atom that has no children
	bool leaf(uint32 atom, const byte *&data, uint32 &size) const {
		if (!atom || !isAtom(atom) || READ_BE_UINT16(&_data[atom + 14]) != 0)
			return false;

		data = &_data[atom + 20];
		size = READ_BE_UINT32(&_data[atom]) - 20;
		return true;
	}

	uint32 sizeOf(uint32 atom) const { return READ_BE_UINT32(&_data[atom]); }
	uint32 idOf(uint32 atom) const { return READ_BE_UINT32(&_data[atom + 8]); }
	const byte *at(uint32 atom) const { return &_data[atom]; }

private:
	const Common::Array<byte> &_data;

	bool isAtom(uint32 offset) const {
		if (offset + 20 > _data.size())
			return false;

		const uint32 size = READ_BE_UINT32(&_data[offset]);
		return size >= 20 && offset + size <= _data.size();
	}
};

// A number of bytes of an atom of a link as a 32 bit number; 4 bytes are wanted, fewer are not
// enough
bool readNumber(const AtomContainer &container, uint32 atom, int32 &value) {
	const byte *data = nullptr;
	uint32 size = 0;
	if (!container.leaf(atom, data, size) || size < 4)
		return false;

	value = (int32)READ_BE_UINT32(data);
	return true;
}

} // End of anonymous namespace

bool TextDescription::parse(const SampleDescription &description) {
	if (description.format != kTextFormat && description.format != kTextNoLengthFormat)
		return false;

	const Fields fields(description.data);
	displayFlags = fields.u32(kDescriptionFlags);
	justification = (int16)fields.u32(kDescriptionJustification);
	background = TextColor(fields.u16(kDescriptionBackground), fields.u16(kDescriptionBackground + 2), fields.u16(kDescriptionBackground + 4));

	const int16 top = (int16)fields.u16(kDescriptionBox);
	const int16 left = (int16)fields.u16(kDescriptionBox + 2);
	const int16 bottom = (int16)fields.u16(kDescriptionBox + 4);
	const int16 right = (int16)fields.u16(kDescriptionBox + 6);
	defaultBox = boxOf(top, left, bottom, right);

	defaultStyle.startChar = (int32)fields.u32(kDescriptionStyle);
	defaultStyle.height = (int16)fields.u16(kDescriptionStyle + 4);
	defaultStyle.ascent = (int16)fields.u16(kDescriptionStyle + 6);
	defaultStyle.font = (int16)fields.u16(kDescriptionStyle + 8);
	defaultStyle.face = fields.u8(kDescriptionStyle + 10);
	defaultStyle.flags = fields.u8(kDescriptionStyle + 11);
	defaultStyle.size = (int16)fields.u16(kDescriptionStyle + 12);
	defaultStyle.color = TextColor(fields.u16(kDescriptionStyle + 14), fields.u16(kDescriptionStyle + 16), fields.u16(kDescriptionStyle + 18));

	// A name of a font follows as a Pascal string
	fontName.clear();
	if (description.data.size() > kDescriptionName) {
		const uint length = MIN<uint>(description.data[kDescriptionName], description.data.size() - kDescriptionName - 1);
		for (uint i = 0; i < length; i++)
			fontName += (char)description.data[kDescriptionName + 1 + i];
	}

	// The atoms of the description follow the name; the one that holds a picture gives the picture that the samples show
	hasImage = false;
	imageDescription.clear();
	if (description.data.size() > kDescriptionName) {
		uint32 cursor = kDescriptionName + 1 + description.data[kDescriptionName];
		const uint32 size = description.data.size();
		while (cursor + 8 <= size) {
			const uint32 atomSize = READ_BE_UINT32(&description.data[cursor]);
			if ((int32)atomSize <= 0 || atomSize > size + kDescriptionHeaderSize)
				break;

			if (READ_BE_UINT32(&description.data[cursor + 4]) == MKTAG('i', 'd', 's', 'c')) {
				hasImage = true;
				imageDescription.assign(description.data.begin() + cursor + 8, description.data.end());
			}

			cursor += atomSize;
		}
	}

	return true;
}

TextSample::TextSample() : hasLength(true), encoding(0), hasOriginal(false), originalEncoding(0), hasTextBox(false), highlightStart(-1), highlightEnd(-1),
		hasHighlightColor(false), shadowOffsetV(1), shadowOffsetH(1), shadowTranslucency(127), scrollDelay(0), hasKaraoke(false), hasExtensions(false), hasImage(false) {
}

bool TextSample::parse(const Common::Array<byte> &bytes, OSType format, bool withHyper, bool withOrig, int16 defaultShadow, bool withAlternateFonts) {
	if (format != kTextFormat && format != kTextNoLengthFormat)
		return false;

	shadowOffsetV = shadowOffsetH = defaultShadow;
	hasLength = format == kTextFormat;
	const uint32 size = bytes.size();

	uint32 textOffset = 0;
	uint32 textLength = size;
	if (hasLength) {
		textLength = size >= 2 ? READ_BE_UINT16(bytes.data()) : 0;
		textOffset = 2;

		// The length may reach into the atoms by a byte or two: the text is cut to what the sample
		// holds
		if (textLength > size)
			return false;
	}

	const uint32 available = textOffset <= size ? size - textOffset : 0;
	text.clear();
	for (uint32 i = 0; i < MIN(textLength, available); i++)
		text.push_back(bytes[textOffset + i]);

	if (!hasLength || textOffset + textLength >= size)
		return true;

	hasExtensions = true;
	uint32 cursor = textOffset + textLength;
	while (cursor + 8 <= size) {
		const uint32 atomSize = READ_BE_UINT32(&bytes[cursor]);
		if ((int32)atomSize <= 0 || atomSize > size)
			break;

		const OSType type = READ_BE_UINT32(&bytes[cursor + 4]);
		const uint32 atomBytes = MIN<uint32>(atomSize, size - cursor);
		const byte *payload = &bytes[cursor + 8];
		const uint32 payloadSize = atomBytes > 8 ? atomBytes - 8 : 0;

		switch (type) {
		case MKTAG('a', 'l', 't', 'f'):
			if (withAlternateFonts) {
				// Pascal strings one after the other; the last atom of the sample is the one that counts
				alternateFonts.clear();
				uint offset = 0;
				while (offset < payloadSize && (int8)payload[offset] >= 0) {
					const uint length = payload[offset];
					if (offset + 1 + length > payloadSize)
						break;

					alternateFonts.push_back(Common::String((const char *)payload + offset + 1, length));
					offset += 1 + length;
				}
			}

			break;
		case MKTAG('d', 'l', 'a', 'y'):
			if (payloadSize >= 4)
				scrollDelay = READ_BE_UINT32(payload);

			break;
		case MKTAG('d', 'r', 'p', 'o'):
			if (payloadSize >= 4) {
				shadowOffsetV = (int16)READ_BE_UINT16(payload);
				shadowOffsetH = (int16)READ_BE_UINT16(payload + 2);
			}

			break;
		case MKTAG('d', 'r', 'p', 't'):
			if (payloadSize >= 2)
				shadowTranslucency = (int16)READ_BE_UINT16(payload);

			break;
		case MKTAG('e', 'n', 'c', 'd'):
			if (payloadSize >= 4)
				encoding = READ_BE_UINT32(payload);

			break;
		case MKTAG('e', 'v', 'n', 't'):
			eventActions.assign(payload, payload + payloadSize);
			break;
		case MKTAG('f', 'r', 'a', 'm'):
			frameLoadedActions.assign(payload, payload + payloadSize);
			break;
		case MKTAG('f', 't', 'a', 'b'): {
			// Pairs of a number and a Pascal string
			uint offset = 0;
			while (offset + 3 <= payloadSize) {
				FontName font;
				font.id = (int16)READ_BE_UINT16(payload + offset);
				const uint length = payload[offset + 2];
				if (offset + 3 + length > payloadSize)
					break;

				for (uint i = 0; i < length; i++)
					font.name += (char)payload[offset + 3 + i];

				fonts.push_back(font);
				offset += 3 + length;
			}

			break;
		}
		case MKTAG('h', 'c', 'l', 'r'):
			if (payloadSize >= 6) {
				hasHighlightColor = true;
				highlightColor = TextColor(READ_BE_UINT16(payload), READ_BE_UINT16(payload + 2), READ_BE_UINT16(payload + 4));
			}

			break;
		case MKTAG('h', 'l', 'i', 't'):
			if (payloadSize >= 8) {
				// The numbers are 32 bits in the file and 16 bits where the text uses them
				highlightStart = (int16)READ_BE_UINT32(payload);
				highlightEnd = (int16)READ_BE_UINT32(payload + 4);
			}

			break;
		case MKTAG('i', 'm', 'a', 'g'):
			readImage(payload, payloadSize);
			break;
		case MKTAG('k', 'r', 'o', 'k'):
			if (payloadSize >= 4) {
				karaoke.clear();
				const uint32 count = READ_BE_UINT32(payload);
				for (uint32 i = 0; i < count && 4 + (i + 1) * 8 <= payloadSize; i++) {
					KaraokeEntry entry;
					entry.endTime = (TimeValue)READ_BE_UINT32(payload + 4 + i * 8);
					entry.startChar = (int16)READ_BE_UINT16(payload + 8 + i * 8);
					entry.endChar = (int16)READ_BE_UINT16(payload + 10 + i * 8);
					karaoke.push_back(entry);
				}

				hasKaraoke = true;
			}

			break;
		case MKTAG('m', 'e', 't', 'r'):
			readMetrics(payload, payloadSize, textLength);
			break;
		case MKTAG('o', 'r', 'i', 'g'):
			if (withOrig && payloadSize >= 4) {
				hasOriginal = true;
				originalEncoding = READ_BE_UINT32(payload);
				text.assign(payload + 4, payload + payloadSize);
			}

			break;
		case MKTAG('s', 't', 'y', 'l'):
			if (payloadSize >= 2) {
				styles.clear();
				const uint count = READ_BE_UINT16(payload);
				for (uint i = 0; i < count && 2 + (i + 1) * 20 <= payloadSize; i++) {
					const byte *run = payload + 2 + i * 20;
					TextStyle style;
					style.startChar = (int32)READ_BE_UINT32(run);
					style.height = (int16)READ_BE_UINT16(run + 4);
					style.ascent = (int16)READ_BE_UINT16(run + 6);
					style.font = (int16)READ_BE_UINT16(run + 8);
					style.face = run[10];
					style.flags = run[11];
					style.size = (int16)READ_BE_UINT16(run + 12);
					style.color = TextColor(READ_BE_UINT16(run + 14), READ_BE_UINT16(run + 16), READ_BE_UINT16(run + 18));
					styles.push_back(style);
				}
			}

			break;
		case MKTAG('t', 'b', 'o', 'x'):
			if (payloadSize >= 8) {
				const int16 top = (int16)READ_BE_UINT16(payload);
				const int16 left = (int16)READ_BE_UINT16(payload + 2);
				const int16 bottom = (int16)READ_BE_UINT16(payload + 4);
				const int16 right = (int16)READ_BE_UINT16(payload + 6);
				textBox = boxOf(top, left, bottom, right);
				hasTextBox = true;
			}

			break;
		case MKTAG('h', 't', 'x', 't'):
		case MKTAG('w', 't', 'x', 't'):
			if (withHyper)
				hyperText.assign(payload, payload + payloadSize);

			break;
		default:
			break;
		}

		cursor += atomSize;
	}

	if (!hyperText.empty())
		parseHyperText(hyperText, links);

	return true;
}

// The atom that holds a picture. When it starts with an 'idsc' atom, the bytes of that atom are the record that the
// description is read from, and the atom of the data follows it; otherwise the data is the first atom and the description
// is the one of the description of the samples.
void TextSample::readImage(const byte *payload, uint32 payloadSize) {
	uint32 dataAtom = 0;
	if (payloadSize >= 8 && READ_BE_UINT32(payload + 4) == MKTAG('i', 'd', 's', 'c')) {
		const uint32 recordSize = READ_BE_UINT32(payload);
		imageDescription.assign(payload, payload + MIN<uint32>(recordSize, payloadSize));
		hasImage = true;
		dataAtom = recordSize;
	}

	if (dataAtom > payloadSize || payloadSize - dataAtom < 8 || READ_BE_UINT32(payload + dataAtom + 4) != MKTAG('i', 'd', 'a', 't'))
		return;

	const uint32 atomSize = READ_BE_UINT32(payload + dataAtom);
	if (atomSize < 8 || atomSize > payloadSize - dataAtom)
		return;

	imageData.assign(payload + dataAtom + 8, payload + dataAtom + atomSize);
}

// The metrics of a sample that carries its text as a picture: a header of twelve bytes with the colour of the picture, the
// number of characters and the direction, then the atom of the lines and the atom of the places of the characters.
void TextSample::readMetrics(const byte *payload, uint32 payloadSize, uint32 textLength) {
	const uint32 headerSize = 12;
	if (payloadSize < headerSize + 8 || READ_BE_UINT32(payload + headerSize + 4) != MKTAG('L', 'd', 'a', 't'))
		return;

	const uint32 lineAtomSize = READ_BE_UINT32(payload + headerSize);
	if (lineAtomSize < 8 || lineAtomSize > payloadSize - headerSize || payloadSize - headerSize - lineAtomSize < 8)
		return;

	const byte *placeAtom = payload + headerSize + lineAtomSize;
	if (READ_BE_UINT32(placeAtom + 4) != MKTAG('c', 'd', 'a', 't'))
		return;

	const uint32 placeAtomSize = READ_BE_UINT32(placeAtom);
	if (placeAtomSize < 8 || placeAtomSize > payloadSize - headerSize - lineAtomSize)
		return;

	TextMetrics made;
	made.present = true;
	made.background = TextColor(READ_BE_UINT16(payload), READ_BE_UINT16(payload + 2), READ_BE_UINT16(payload + 4));
	made.characterCount = READ_BE_UINT32(payload + 6);
	made.layoutDirection = (int16)READ_BE_UINT16(payload + 10);

	// The table of lines starts with its count, then four words for each line
	const byte *lineBytes = payload + headerSize + 8;
	const uint32 lineBytesSize = lineAtomSize - 8;
	if (lineBytesSize >= 2) {
		const uint32 declared = READ_BE_UINT16(lineBytes);
		const uint32 count = MIN<uint32>(declared, (lineBytesSize - 2) / 8);
		for (uint32 i = 0; i < count; i++) {
			TextMetricLine line;
			line.firstChar = (int16)READ_BE_UINT16(lineBytes + 2 + i * 8);
			line.origin = (int16)READ_BE_UINT16(lineBytes + 4 + i * 8);
			line.horizontalExtent = (int16)READ_BE_UINT16(lineBytes + 6 + i * 8);
			line.verticalExtent = (int16)READ_BE_UINT16(lineBytes + 8 + i * 8);
			made.lines.push_back(line);
		}
	}

	// The places of the characters start with a word that is not a place
	const byte *placeBytes = placeAtom + 8;
	const uint32 words = (placeAtomSize - 8) / 2;
	for (uint32 i = 1; i < words; i++)
		made.positions.push_back((int16)READ_BE_UINT16(placeBytes + i * 2));

	made.textLength = (int16)textLength;
	metrics = made;
}

Common::U32String TextSample::textUnicode() const {
	const uint32 code = hasOriginal ? originalEncoding : encoding;
	const uint length = text.size();

	if ((code & 0xFFFF) == 0x100) {
		const uint format = (code >> 24) & 0xFF;
		if (format == 2 || format == 8) {
			Common::String utf8;
			for (uint i = 0; i < length; i++)
				utf8 += (char)text[i];

			return Common::U32String(utf8, Common::kUtf8);
		}

		// Sixteen bit characters; a mark of the order at the start tells it, big endian is the
		// default
		Common::Array<uint16> units;
		bool littleEndian = false;
		uint start = 0;
		if (length >= 2) {
			const uint16 mark = (uint16)((text[0] << 8) | text[1]);
			if (mark == 0xFEFF) {
				start = 2;
			} else if (mark == 0xFFFE) {
				start = 2;
				littleEndian = true;
			}
		}

		for (uint i = start; i + 1 < length; i += 2)
			units.push_back(littleEndian ? (uint16)((text[i + 1] << 8) | text[i]) : (uint16)((text[i] << 8) | text[i + 1]));

		return units.empty() ? Common::U32String() : Common::U32String::decodeUTF16Native(units.data(), units.size());
	}

	Common::CodePage page = Common::kMacRoman;
	if (code == 0x500)
		page = Common::kWindows1252;
	else if (code == 0x420)
		page = Common::kWindows932;

	if (text.empty())
		return Common::U32String();

	return Common::U32String((const char *)text.data(), length, page);
}

bool parseHyperText(const Common::Array<byte> &container, Common::Array<TextLink> &links) {
	links.clear();
	const AtomContainer atoms(container);
	const uint32 hyper = atoms.child(0, MKTAG('w', 't', 'x', 't'), 1);
	if (!hyper)
		return false;

	const int count = atoms.count(hyper, MKTAG('h', 't', 'x', 't'));
	for (int number = 1; number <= count; number++) {
		const uint32 link = atoms.child(hyper, MKTAG('h', 't', 'x', 't'), number);
		TextLink result;
		if (!readNumber(atoms, atoms.child(link, MKTAG('s', 't', 'r', 't'), 1), result.start) ||
				!readNumber(atoms, atoms.child(link, MKTAG('e', 'n', 'd', ' '), 1), result.end)) {
			// A link without its range ends the list, as the rectangles of the links of a damaged
			// sample do
			break;
		}

		const uint32 style = atoms.child(link, MKTAG('s', 't', 'y', 'l'), 1);
		if (style) {
			const byte *data = nullptr;
			uint32 size = 0;
			if (atoms.leaf(atoms.child(style, MKTAG('h', 'f', 'a', 'c'), 1), data, size) && size >= 4) {
				result.hasFace = true;
				result.face = data[0];
			}

			if (atoms.leaf(atoms.child(style, MKTAG('h', 'c', 'o', 'l'), 1), data, size) && size >= 6) {
				result.hasColor = true;
				result.color = TextColor(READ_BE_UINT16(data), READ_BE_UINT16(data + 2), READ_BE_UINT16(data + 4));
			}
		}

		const int events = atoms.count(link, MKTAG('e', 'v', 'n', 't'));
		for (int e = 1; e <= events; e++) {
			const uint32 atom = atoms.child(link, MKTAG('e', 'v', 'n', 't'), e);
			TextLink::Event event;
			event.type = atoms.idOf(atom);
			event.data.assign(atoms.at(atom), atoms.at(atom) + atoms.sizeOf(atom));
			result.events.push_back(event);
		}

		links.push_back(result);
	}

	return true;
}

int karaokeStepAt(const Common::Array<KaraokeEntry> &entries, TimeValue elapsed) {
	if (entries.empty())
		return -1;

	const int count = (int)entries.size();
	int index = 0;
	if (entries[0].endTime < elapsed) {
		do {
			++index;
		} while (index < count && entries[index].endTime < elapsed);
	}

	return index;
}

} // End of namespace QuickTimeModern
