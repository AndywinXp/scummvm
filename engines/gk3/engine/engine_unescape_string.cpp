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

#include "gk3/gk3.h"

namespace Gk3 {

Common::String Gk3Engine::unescapeString(const Common::String &text) {
	Common::String result;
	uint32 length = text.size();

	for (uint32 i = 0; i < length; i++) {
		if (text[i] == '\\' && i + 1 < length) {
			i++;

			switch (text[i]) {
			case '\\':
				result += '\\';
				break;

			case 'n':
				result += '\n';
				break;

			case 'r':
				result += '\r';
				break;

			case 't':
				result += '\t';
				break;

			default:
				result += '\\';
				result += text[i];
				break;
			}
		} else {
			result += text[i];
		}
	}

	return result;
}

} // End of namespace Gk3
