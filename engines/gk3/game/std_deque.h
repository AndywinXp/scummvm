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

#ifndef GK3_GAME_STD_DEQUE_H
#define GK3_GAME_STD_DEQUE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"

namespace Gk3 {

template<class T>
struct StdDequeCompare {
	static bool same(const T &first, const T &second) {
		return first == second;
	}
};

template<>
struct StdDequeCompare<Common::String> {
	static bool same(const Common::String &first, const Common::String &second) {
		return first.compareToIgnoreCase(second) == 0;
	}
};

template<class T>
struct StdDequeDescribe {
	static Common::String describe(const T &value) {
		return Common::String();
	}
};

template<>
struct StdDequeDescribe<Common::String> {
	static Common::String describe(const Common::String &value) {
		return value;
	}
};

template<class T>
class StdDeque : public Common::Array<T> {
public:
	bool appendReportingDuplicate(const T &value, bool logDuplicate) {
		bool result = true;

		for (uint32 i = 0; i < this->size(); i++) {
			if (StdDequeCompare<T>::same((*this)[i], value)) {
				if (logDuplicate && Gk3Engine::isDeveloperMode())
					warning("StdDeque::appendReportingDuplicate(): attempted to insert duplicate entry '%s' into deque", StdDequeDescribe<T>::describe(value).c_str());

				result = false;
				break;
			}
		}

		this->push_back(value);
		return result;
	}

	bool insertUnique(const T &value) {
		for (uint32 i = 0; i < this->size(); i++) {
			if (StdDequeCompare<T>::same((*this)[i], value))
				return false;
		}

		this->push_back(value);
		return true;
	}
};

} // End of namespace Gk3

#endif // GK3_GAME_STD_DEQUE_H
