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

#include "common/textconsole.h"

#include "gk3/gk3.h"

namespace Gk3 {

static const char kBase64Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const byte kBase64InvalidSymbol = 0x40;
static const byte kBase64LastSymbol = 0x3F;

int32 Gk3Engine::base64Encode(const byte *data, int32 size, char *out) {
	if (size < 0) {
		warning("Gk3Engine::base64Encode(): negative size %d", size);
		size = 0;
	}

	char *cursor = out;
	int32 groups = (size + 2) / 3;
	int32 paddedSize = 3 * groups;

	for (int32 group = 0; group < groups; group++) {
		int32 offset = 3 * group;
		byte first = data[offset];
		byte second = (offset + 1 < size) ? data[offset + 1] : 0;
		byte third = (offset + 2 < size) ? data[offset + 2] : 0;

		*cursor++ = kBase64Alphabet[first >> 2];
		*cursor++ = kBase64Alphabet[((first & 3) << 4) | (second >> 4)];
		*cursor++ = kBase64Alphabet[((second & 0xF) << 2) | (third >> 6)];
		*cursor++ = kBase64Alphabet[third & 0x3F];
	}

	if (paddedSize == size + 1) {
		cursor[-1] = '=';
	} else if (paddedSize == size + 2) {
		cursor[-1] = '=';
		cursor[-2] = '=';
	}

	*cursor = '\0';
	return (int32)(cursor - out);
}

int32 Gk3Engine::base64Decode(const char *text, byte *out, int32 maxBytes) {
	byte table[256];

	memset(table, kBase64InvalidSymbol, sizeof(table));

	for (int32 i = 0; i < 64; i++)
		table[(byte)kBase64Alphabet[i]] = (byte)i;

	while (*text == ' ' || *text == '\t')
		text++;

	int32 textLength = (int32)strlen(text);
	int32 count = 0;
	while (table[(byte)text[count]] <= kBase64LastSymbol)
		count++;

	int32 total = 3 * ((count + 3) / 4);
	int32 length = count;

	if (total > maxBytes)
		length = 4 * maxBytes / 3;

	if (length < 0) {
		warning("Gk3Engine::base64Decode(): negative byte limit %d", maxBytes);
		length = 0;
	}

	int32 quads = (length + 3) >> 2;
	byte *cursor = out;

	for (int32 quad = 0; quad < quads; quad++) {
		byte symbols[4];

		for (int32 i = 0; i < 4; i++) {
			int32 index = 4 * quad + i;

			symbols[i] = (index < textLength) ? table[(byte)text[index]] : kBase64InvalidSymbol;
		}

		cursor[0] = (byte)((symbols[0] << 2) | (symbols[1] >> 4));
		cursor[1] = (byte)((symbols[1] << 4) | (symbols[2] >> 2));
		cursor[2] = (byte)((symbols[2] << 6) | symbols[3]);
		cursor += 3;
	}

	if ((length & 3) != 0) {
		int32 index = 4 * quads - 2;
		byte symbol = (index < textLength) ? table[(byte)text[index]] : kBase64InvalidSymbol;

		if (symbol > kBase64LastSymbol)
			return total - 2;

		return total - 1;
	}

	return total;
}

} // End of namespace Gk3
