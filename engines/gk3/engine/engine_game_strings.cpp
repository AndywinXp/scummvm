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
#include "gk3/config/config_file.h"
#include "gk3/host/registry.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/path_file_mgr.h"

namespace Gk3 {

Registry *Gk3Engine::getRegistry() const {
	return _registry;
}

Common::String Gk3Engine::getMappedString(const char *section, const char *key, bool reportMissing) {
	Common::String value;

	if (_stringsConfig->setSection(section)) {
		if (!_stringsConfig->getString(key, &value) && reportMissing && isDeveloperMode())
			warning("String mapping for [%s] '%s' does not exist.", section, key);
	} else if (isDeveloperMode()) {
		warning("String mapping section '%s' does not exist.", section);
	}

	return value;
}

Common::String Gk3Engine::getStringDefaultSection(const char *key, bool reportMissing) {
	return getMappedString("", key, reportMissing);
}

bool Gk3Engine::hasStringMapping(const char *section, const char *key) {
	if (_stringsConfig->setSection(section))
		return _stringsConfig->hasKey(key);

	if (isDeveloperMode())
		warning("String mapping section '%s' does not exist.", section);

	return false;
}

Common::String Gk3Engine::getSpriteName(int handle) {
	char buffer[52];

	buffer[0] = 0;
	copySpriteName(handle, buffer, 50);
	return Common::String(buffer);
}

Common::String Gk3Engine::getAnimName(int handle) {
	char buffer[32];

	buffer[0] = 0;
	getAnimName(handle, buffer, 32);
	return Common::String(buffer);
}

Common::String Gk3Engine::getModelName(int model) {
	char buffer[32];

	buffer[0] = 0;
	getModelName(model, buffer, 32);
	return Common::String(buffer);
}

bool Gk3Engine::saveSpriteToFile(int handle, const char *path, int mode) {
	if (mode != 1)
		return saveSprite(handle, path, mode);

	Common::String developerPath = Common::String::format("p:\\content\\ambient maps\\%s.bmp", getSpriteName(handle).c_str());
	return saveSprite(handle, developerPath.c_str(), 1);
}

void Gk3Engine::setCurrentDisc(int disc, int unused) {
	if (disc)
		_currentDisc = disc;
}

int Gk3Engine::getCurrentDisc() const {
	return _currentDisc;
}

bool Gk3Engine::verifyDiscFiles(int disc, Common::String *missingName) {
	return true;
}

void Gk3Engine::addSearchDirectory(const char *paths, bool custom) {
	PathFileMgr **manager = custom ? &_customPathMgr : &_defaultPathMgr;
	if (!*manager) {
		*manager = new PathFileMgr();
		_fileMgr->insertManager(0, *manager);
		(*manager)->reset();
	}

	showInvalidPathsError((*manager)->prependCustomPaths(paths));
}

void Gk3Engine::addDirectoryIfNetPathAllowed(const char *netPath) {
	if (_registry->getAllowNetPath())
		addSearchDirectory(netPath, false);
}

void Gk3Engine::resetPathMgrs() {
	if (_customPathMgr)
		_customPathMgr->reset();

	_defaultPathMgr->reset();
}

void Gk3Engine::indexAllPaths() {
	if (_customPathMgr)
		_customPathMgr->indexAll();

	_defaultPathMgr->indexAll();
}

} // End of namespace Gk3
