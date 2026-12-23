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

#include "gk3/dev/report_scope.h"
#include "gk3/game/inset_data.h"
#include "gk3/game/stage.h"

namespace Gk3 {

void Stage::reportInsets(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (uint32 i = 0; i < _insetColl.size(); i++)
		scope.print("%s\n", _insetColl[i]->getName().c_str());
}

} // End of namespace Gk3
