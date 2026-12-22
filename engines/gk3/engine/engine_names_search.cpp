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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"

namespace Gk3 {

const char *Gk3Engine::lookupName(const char *const *table, int32 count, int index, const char *function) {
	if (index < 0 || index >= count) {
		warning("Gk3Engine::%s(): index %d out of range", function, index);
		return "";
	}

	return table[index];
}

bool Gk3Engine::stringsEqualIgnoreCase(const char *first, const char *second) {
	return scumm_stricmp(first, second) == 0;
}

int Gk3Engine::searchStringTable(const char *const *table, int32 count, const char *key, bool caseSensitive) {
	for (int32 i = 0; i < count; i++) {
		int difference = caseSensitive ? strcmp(key, table[i]) : scumm_stricmp(key, table[i]);
		if (difference == 0)
			return i;
	}

	return -1;
}

int Gk3Engine::searchSortedStringTable(const char *const *table, int32 count, const char *key, bool caseSensitive) {
	int32 remaining = count;
	int32 low = 0;
	int32 high = count - 1;
	if (high < 0)
		return -1;

	while (true) {
		int32 half = remaining / 2;
		if (half == 0)
			break;

		int32 middle = half;

		if ((remaining & 1) == 0)
			middle = half - 1;

		middle += low;

		int difference = caseSensitive ? strcmp(key, table[middle]) : scumm_stricmp(key, table[middle]);
		if (difference == 0)
			return middle;

		if (difference >= 0) {
			low = middle + 1;
			remaining = half;
		} else {
			high = middle - 1;
			remaining = middle - low;
		}

		if (low > high)
			return -1;
	}

	if (remaining != 0) {
		int difference = caseSensitive ? strcmp(key, table[low]) : scumm_stricmp(key, table[low]);
		if (difference == 0)
			return low;
	}

	return -1;
}

} // End of namespace Gk3
