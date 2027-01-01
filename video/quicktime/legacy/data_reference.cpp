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

#include "video/quicktime/legacy/data_reference.h"

#include "common/archive.h"

namespace QuickTimeLegacy {

void dataReferenceNames(const QuickTime::DataRef &reference, Common::Array<Common::String> &names) {
	names.clear();

	Common::String text = reference.path;
	if (text.hasPrefixIgnoreCase("file://"))
		text = Common::String(text.c_str() + 7);

	// the separators of a Macintosh alias and of a Windows path are those of ScummVM
	Common::String path;
	for (uint i = 0; i < text.size(); i++) {
		const char c = text[i];
		path += (c == ':' || c == '\\') ? '/' : c;
	}

	// a drive letter ("C:") has become a folder named by one letter
	Common::Array<Common::String> parts;
	uint start = 0;
	for (uint i = 0; i <= path.size(); i++) {
		if (i == path.size() || path[i] == '/') {
			if (i > start)
				parts.push_back(Common::String(path.c_str() + start, i - start));

			start = i + 1;
		}
	}

	for (uint first = 0; first < parts.size(); first++) {
		Common::String name;
		for (uint i = first; i < parts.size(); i++)
			name += (i > first ? "/" : "") + parts[i];

		names.push_back(name);
	}
}

FileDataRefResolver::FileDataRefResolver() : _hasFolder(false) {
}

FileDataRefResolver::FileDataRefResolver(const Common::FSNode &folder) : _folder(folder), _hasFolder(true) {
}

// A name with folders is followed one folder at a time, whatever the case of the names is on the
// disk.
Common::SeekableReadStream *FileDataRefResolver::openIn(const Common::FSNode &folder, const Common::String &name) const {
	Common::FSNode node = folder;
	uint start = 0;

	while (start <= name.size()) {
		uint end = start;
		while (end < name.size() && name[end] != '/')
			end++;

		const Common::String part(name.c_str() + start, end - start);
		Common::FSList children;
		if (!node.isDirectory() || !node.getChildren(children, Common::FSNode::kListAll))
			return nullptr;

		bool found = false;
		for (uint i = 0; i < children.size() && !found; i++) {
			if (children[i].getName().equalsIgnoreCase(part)) {
				node = children[i];
				found = true;
			}
		}

		if (!found)
			return nullptr;

		start = end + 1;
	}

	return node.isDirectory() ? nullptr : node.createReadStream();
}

Common::SeekableReadStream *FileDataRefResolver::open(const QuickTime::DataRef &ref) {
	Common::Array<Common::String> names;
	dataReferenceNames(ref, names);

	for (uint i = 0; i < names.size(); i++) {
		if (_hasFolder) {
			Common::SeekableReadStream *stream = openIn(_folder, names[i]);
			if (stream)
				return stream;
		}

		const Common::Path path(names[i], '/');
		if (SearchMan.hasFile(path))
			return SearchMan.createReadStreamForMember(path);
	}

	return nullptr;
}

} // End of namespace QuickTimeLegacy
