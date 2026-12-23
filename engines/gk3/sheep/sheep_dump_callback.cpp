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
#include "gk3/dev/report_scope.h"
#include "gk3/interface/app.h"
#include "gk3/sheep/sheep_dump_callback.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

void SheepDumpCallback::execute() {
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);

	switch (_dumpKind) {
	case 0:
		scope.print("Dumping active sheep objects...\n\n");
		g_engine->getApp()->getSheepEngine()->dumpSheep(&scope);
		break;
	case 1:
		scope.print("Dumping active sheep threads...\n\n");
		g_engine->getApp()->getSheepEngine()->dumpThreads(&scope);
		break;
	case 2:
		scope.print("Dumping sheep engine...\n\n");
		g_engine->getApp()->getSheepEngine()->dumpState(&scope);
		break;
	default:
		break;
	}
}

} // End of namespace Gk3
