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

#include "common/algorithm.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/textconsole.h"
#include "common/tokenizer.h"

#include "gk3/gk3.h"
#include "gk3/resources/path_file_mgr.h"

namespace Gk3 {

PathFileMgr::PathFileMgr() {
}

PathFileMgr::~PathFileMgr() {
	clear();
}

bool PathFileMgr::pooledStringEquals(const Common::String &pooledString, const Common::String &text) {
	return pooledString == text;
}

bool PathFileMgr::isFilePresent(const Common::String &path) {
	const Common::Path nodePath(path);
	Common::FSNode node(nodePath);
	return node.exists() && !node.isDirectory();
}

int *PathFileMgr::open(int *handle, const char *name, int mode) {
	int opened = 0;
	if (!findFile(name, mode, &opened, nullptr, -1))
		opened = 0;

	*handle = opened;
	return handle;
}

int PathFileMgr::close(int handle) {
	return GSimpleFileMgr::close(handle);
}

int32 PathFileMgr::read(int handle, void *buffer, int32 size, int32 count) {
	return GSimpleFileMgr::read(handle, buffer, size, count);
}

int32 PathFileMgr::write(int handle, const void *buffer, int32 size, int32 count) {
	return GSimpleFileMgr::write(handle, buffer, size, count);
}

int32 PathFileMgr::readLine(int handle, char *buffer, int32 maxCount) {
	return GSimpleFileMgr::readLine(handle, buffer, maxCount);
}

int *PathFileMgr::createView(int *viewHandle, int fileHandle, int32 offset, int32 size) {
	int created = 0;
	GSimpleFileMgr::createView(&created, fileHandle, offset, size);
	*viewHandle = created;
	return viewHandle;
}

int PathFileMgr::closeView(int viewHandle) {
	return GSimpleFileMgr::closeView(viewHandle);
}

void *PathFileMgr::getViewPointer(int viewHandle, int32 *size) {
	return GSimpleFileMgr::getViewPointer(viewHandle, size);
}

const char *PathFileMgr::getClassName() const {
	return "PathFileMgr";
}

bool PathFileMgr::findResourcePath(const char *name, char *buffer, int32 size) {
	return findFile(name, 0, nullptr, buffer, size);
}

Common::String PathFileMgr::addDefaultPaths(const Common::String &paths) {
	return addPaths(&_defaultDirectories, paths, false);
}

Common::String PathFileMgr::addCustomPaths(const Common::String &paths) {
	return addPaths(&_customDirectories, paths, false);
}

Common::String PathFileMgr::prependCustomPaths(const Common::String &paths) {
	return addPaths(&_customDirectories, paths, true);
}

Common::String PathFileMgr::addPaths(Common::List<DirEntry> *directories, const Common::String &paths, bool prepend) {
	Common::String invalidPaths;
	bool firstInvalid = true;
	Common::StringTokenizer tokenizer(paths, ";");
	while (!tokenizer.empty()) {
		Common::String token = tokenizer.nextToken();
		token.trim();
		int32 length = token.size();
		if (!length)
			continue;

		int recurse = 0;

		if (length > 2) {
			Common::String suffix(token.c_str() + length - 2);
			if (suffix == "\\*") {
				recurse = 2;
				length -= 2;
				token.erase(length);
			} else if (suffix == "\\+") {
				recurse = 1;
				length -= 2;
				token.erase(length);
			}
		}

		if (!recurse) {
			if (token[length - 1] == '\\') {
				length--;
				token.erase(length);
			}
		}

		int kind = 0;

		if (length > 1) {
			if (token[0] == '#') {
				kind = 1;
				token.erase(0, 1);
			} else if (token[0] == '!') {
				kind = 2;
				token.erase(0, 1);
			}
		}

		if (!token.empty()) {
			if (!addDirectory(directories, token, recurse, kind, prepend)) {
				if (firstInvalid)
					firstInvalid = false;
				else
					invalidPaths += ";";

				invalidPaths += token;
			}
		}
	}

	return invalidPaths;
}

bool PathFileMgr::addDirectory(Common::List<DirEntry> *directories, const Common::String &path, int recurse, int kind, bool prepend) {
	const Common::Path nodePath(path);
	Common::FSNode node(nodePath);
	if (!node.exists() || !node.isDirectory())
		return false;

	Common::String lowerPath(path);
	lowerPath.toLowercase();

	DirEntry *found = nullptr;

	for (Common::List<DirEntry>::iterator it = _customDirectories.begin(); it != _customDirectories.end(); ++it) {
		Common::String entryPath(it->path);
		entryPath.toLowercase();
		if (pooledStringEquals(entryPath, lowerPath)) {
			found = &*it;
			break;
		}
	}

	if (!found) {
		for (Common::List<DirEntry>::iterator it = _defaultDirectories.begin(); it != _defaultDirectories.end(); ++it) {
			Common::String entryPath(it->path);
			entryPath.toLowercase();
			if (pooledStringEquals(entryPath, lowerPath)) {
				found = &*it;
				break;
			}
		}
	}

	if (found) {
		if (recurse > found->recurse)
			found->recurse = recurse;

		if (kind > found->kind)
			found->kind = kind;

		return true;
	}

	DirEntry entry;
	entry.path = path;
	entry.recurse = recurse;
	entry.kind = kind;

	if (prepend) {
		directories->push_front(entry);
		_pendingDirectories.push_front(entry);
	} else {
		directories->push_back(entry);
	}

	return true;
}

void PathFileMgr::reset() {
	_pendingDirectories.clear();

	for (Common::List<DirEntry>::iterator it = _customDirectories.begin(); it != _customDirectories.end(); ++it)
		_pendingDirectories.push_back(*it);

	for (Common::List<DirEntry>::iterator it = _defaultDirectories.begin(); it != _defaultDirectories.end(); ++it)
		_pendingDirectories.push_back(*it);

	_indexedPaths.clear();
	_overridePaths.clear();
	_directPaths.clear();
	_fileIndex.clear();
}

void PathFileMgr::clear() {
	_defaultDirectories.clear();
	_customDirectories.clear();
	_pendingDirectories.clear();
	_fileIndex.clear();
	_indexedPaths.clear();
	_overridePaths.clear();
	_directPaths.clear();
}

void PathFileMgr::indexAll() {
	while (!_pendingDirectories.empty())
		indexNextDirectory();
}

bool PathFileMgr::findFile(const char *name, int mode, int *handle, char *path, int32 pathSize) {
	bool hasSeparator = false;

	for (const char *p = name; *p; p++) {
		if (*p == '/' || *p == ':' || *p == '\\') {
			hasSeparator = true;
			break;
		}
	}

	if (handle && mode >= 2 && mode <= 3) {
		GSimpleFileMgr::open(handle, name, mode);
		return *handle != 0;
	}

	if (hasSeparator)
		return tryPath(Common::String(name), handle, path, pathSize);

	bool skipIndex = false;

	if (*name == '#') {
		name++;
		skipIndex = true;
	}

	Common::String lowerName(name);
	lowerName.toLowercase();

	for (PathSet::iterator it = _overridePaths.begin(); it != _overridePaths.end(); ++it) {
		if (tryPath(it->first + "/" + lowerName, handle, path, pathSize))
			return true;
	}

	Common::StableMap<Common::String, Common::String>::iterator indexed = _fileIndex.end();

	if (!skipIndex)
		indexed = _fileIndex.find(lowerName);

	if (indexed == _fileIndex.end()) {
		for (PathSet::iterator it = _directPaths.begin(); it != _directPaths.end(); ++it) {
			if (tryPath(it->first + "/" + lowerName, handle, path, pathSize)) {
				_fileIndex[lowerName] = it->first;
				return true;
			}
		}

		while (!_pendingDirectories.empty()) {
			Common::String front = _pendingDirectories.front().path;
			if (tryPath(front + "/" + lowerName, handle, path, pathSize)) {
				Common::String frontPath = getFrontPath();
				_fileIndex[lowerName] = frontPath;
				return true;
			}

			indexNextDirectory();
		}

		return false;
	}

	bool found = tryPath(indexed->second + "/" + lowerName, handle, path, pathSize);
	if (!found && !isFilePresent(lowerName))
		_fileIndex.erase(indexed);

	return found;
}

bool PathFileMgr::tryPath(const Common::String &path, int *handle, char *outPath, int32 outPathSize) {
	if (handle) {
		GSimpleFileMgr::open(handle, path.c_str(), 1);
		return *handle != 0;
	}

	bool present = isFilePresent(path);

	if (!outPath) {
		warning("PathFileMgr::tryPath(): no output buffer");
		return present;
	}

	if (present)
		Gk3Engine::copyStringToBuffer(outPath, path, outPathSize);
	else
		*outPath = 0;

	return present;
}

void PathFileMgr::indexNextDirectory() {
	if (_pendingDirectories.empty()) {
		warning("PathFileMgr::indexNextDirectory(): no directory is pending");
		return;
	}

	DirEntry entry = _pendingDirectories.front();
	Common::String path = getFrontPath();
	_pendingDirectories.pop_front();
	Common::List<DirEntry>::iterator where = _pendingDirectories.begin();

	if (entry.kind != 0) {
		if (!entry.recurse)
			return;
	} else {
		debug(1, "indexing directory '%s'", path.c_str());
	}

	int childRecurse = entry.recurse;
	if (childRecurse == 1)
		childRecurse = 0;

	const Common::Path directoryPath(path);
	Common::FSNode directory(directoryPath);
	Common::FSList children;
	if (!directory.getChildren(children, Common::FSNode::kListAll, true))
		return;

	Common::sort(children.begin(), children.end());

	for (uint i = 0; i < children.size(); i++) {
		Common::String childName = children[i].getName();
		Common::String lowerName(childName);
		lowerName.toLowercase();

		if (children[i].isDirectory()) {
			if (entry.recurse) {
				DirEntry subdirectory;
				subdirectory.path = path + "/" + childName;
				subdirectory.recurse = childRecurse;
				subdirectory.kind = entry.kind;
				_pendingDirectories.insert(where, subdirectory);
				debug(1, "add subdirectory '%s'", subdirectory.path.c_str());
			}
		} else if (entry.kind == 0) {
			if (_fileIndex.find(lowerName) == _fileIndex.end())
				_fileIndex[lowerName] = path;
		}
	}
}

Common::String PathFileMgr::getFrontPath() {
	if (_pendingDirectories.empty()) {
		warning("PathFileMgr::getFrontPath(): no directory is pending");
		return Common::String();
	}

	const DirEntry &front = _pendingDirectories.front();
	PathSet *paths = nullptr;

	if (front.kind == 0)
		paths = &_indexedPaths;
	else if (front.kind == 1)
		paths = &_directPaths;
	else if (front.kind == 2)
		paths = &_overridePaths;

	if (paths)
		(*paths)[front.path] = true;
	else
		warning("PathFileMgr::getFrontPath(): unknown path kind %d", front.kind);

	return front.path;
}

} // End of namespace Gk3
