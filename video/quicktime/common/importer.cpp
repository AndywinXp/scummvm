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

#include "video/quicktime/common/importer.h"

namespace QuickTime {

ImporterRegistry::ImporterRegistry() {
}

ImporterRegistry::~ImporterRegistry() {
	for (uint i = 0; i < _importers.size(); i++)
		delete _importers[i];
}

void ImporterRegistry::add(MovieImporter *importer) {
	if (importer)
		_importers.push_back(importer);
}

MovieImporter *ImporterRegistry::find(Common::SeekableReadStream *stream) const {
	if (!stream)
		return nullptr;

	for (uint i = 0; i < _importers.size(); i++) {
		if (_importers[i]->recognizes(stream))
			return _importers[i];
	}

	return nullptr;
}

} // End of namespace QuickTime
