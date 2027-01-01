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

#ifndef TEST_VIDEO_QUICKTIME_ATOMS_FILES_H
#define TEST_VIDEO_QUICKTIME_ATOMS_FILES_H

// The corpus of movies: where it is, what is in it and how to read a file of it.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/algorithm.h"
#include "common/array.h"
#include "common/fs.h"
#include "common/str.h"

// forbidden.h hides getenv unless this header was the first to include it; the folders come from
// the environment
#undef getenv

namespace QuickTimeAtomsFiles {

inline bool hasSuffixNoCase(const Common::String &name, const char *suffix) {
	Common::String lower = name;
	lower.toLowercase();
	return lower.hasSuffix(suffix);
}

inline void collect(const Common::FSNode &folder, Common::Array<Common::String> &paths) {
	Common::FSList children;
	if (!folder.getChildren(children, Common::FSNode::kListAll))
		return;

	Common::Array<Common::String> names;
	for (uint i = 0; i < children.size(); i++)
		names.push_back(children[i].getName());
	Common::sort(names.begin(), names.end());

	for (uint i = 0; i < names.size(); i++) {
		Common::FSNode child = folder.getChild(names[i]);
		if (child.isDirectory())
			collect(child, paths);
		else if (hasSuffixNoCase(names[i], ".mov"))
			paths.push_back(child.getPath().toString());
	}
}

inline Common::String environmentValue(const char *name) {
	const char *value = getenv(name);
	return value ? Common::String(value) : Common::String();
}

inline Common::String corpusFolder() {
	return environmentValue("QUICKTIME_TEST_MOVIES");
}

inline bool readWholeFile(const Common::String &path, Common::Array<byte> &bytes) {
	Common::Path filePath(path);
	Common::FSNode node(filePath);
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return false;

	int64 size = stream->size();
	bytes.resize((uint32)size);
	uint32 got = size ? stream->read(bytes.data(), (uint32)size) : 0;
	delete stream;
	return got == (uint32)size;
}

} // End of namespace QuickTimeAtomsFiles

#endif
