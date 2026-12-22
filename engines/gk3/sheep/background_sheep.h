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

#ifndef GK3_SHEEP_BACKGROUND_SHEEP_H
#define GK3_SHEEP_BACKGROUND_SHEEP_H

#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class Layer;
class Persist;

class BackgroundSheep {
public:
	BackgroundSheep();
	BackgroundSheep(const Common::String &sheepName, const Common::String &functionName, Layer *layer);

	bool persist(Persist *archive, const char *name);

	const Common::String &getSheepName() const { return _sheepName; }
	const Common::String &getFunctionName() const { return _functionName; }
	Layer *getLayer() const { return _layer; }

private:
	Common::String _sheepName;
	Common::String _functionName;
	Layer *_layer;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_BACKGROUND_SHEEP_H
