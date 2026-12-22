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

#include "common/endian.h"
#include "common/textconsole.h"

#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_code_cursor.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

SysExports::SysExports() {
	const SysExport *rows[kSysExportRowCount];

	for (int32 i = 0; i < 117; i++) {
		rows[i] = &kCommandRows1[i];
		rows[117 + i] = &kCommandRows2[i];
		rows[234 + i] = &kCommandRows3[i];
		rows[351 + i] = &kCommandRows4[i];
	}

	setRecords(nullptr, kSysExportRowCount);
	assignSorted(rows);
}

int SysExports::callPending(SheepCall *call) {
	warning("SysExports::callPending(): the command '%s' is not available yet", call->command->name);
	return 1;
}

int SysExports::callDisableCurrentSheepCaching(SheepCall *call) {
	call->thread->getSheep()->setNoCache(true);
	return 0;
}

int SysExports::callGetCurrentSheepFunction(SheepCall *call) {
	SheepCodeCursor *thread = call->thread;
	const byte *record = thread->getSheep()->getData()->getFunctions().getFunctionAtOffset((int32)(thread->getIp() - thread->getBase()));
	if (record && READ_LE_UINT16(record) != 0)
		call->result->stringValue = (const char *)(record + 2);
	else
		call->result->stringValue = "";

	return 0;
}

int SysExports::callGetCurrentSheepName(SheepCall *call) {
	call->result->stringValue = call->thread->getSheep()->getData()->getName().c_str();
	return 0;
}

int SysExports::callSetTopSheep(SheepCall *call) {
	call->thread->getMachine()->setOwner(InterfaceMgr::getTopOrPendingLayer());
	return 0;
}

} // End of namespace Gk3
