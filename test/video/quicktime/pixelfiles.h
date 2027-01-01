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

#ifndef TEST_VIDEO_QUICKTIME_PIXELFILES_H
#define TEST_VIDEO_QUICKTIME_PIXELFILES_H

// The folders of the pixel tests that compare with frames of the original. Both
// come from the environment, and the tests that need them pass trivially without them.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/str.h"

#include "test/system/null_osystem.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

namespace QuickTimePixelFiles {

inline Common::String environmentValue(const char *name) {
	const char *value = getenv(name);
	return value ? Common::String(value) : Common::String();
}

// QUICKTIME_PIXEL_REFS: the tables, matrices, numbers and frames of the original
inline Common::String referenceFolder() {
	return environmentValue("QUICKTIME_PIXEL_REFS");
}

// QUICKTIME_TEST_MOVIES: the movies of the corpus
inline Common::String corpusFolder() {
	return environmentValue("QUICKTIME_TEST_MOVIES");
}

// The null system that reading files needs, installed only when the folders of a test are given
class FileSystem {
public:
	FileSystem() : _installed(false) {}

	void install(bool needsCorpus) {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!referenceFolder().empty() && (!needsCorpus || !corpusFolder().empty())) {
			Common::install_null_g_system();
			_installed = true;
		}
#endif
	}

	void remove() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_installed)
			Common::uninstall_null_g_system();
#endif
		_installed = false;
	}

	bool installed() const { return _installed; }

private:
	bool _installed;
};

} // End of namespace QuickTimePixelFiles

#endif
