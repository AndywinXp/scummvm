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
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_system.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/sheep/object.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sys_exports.h"
#include "gk3/sheep/x_sheep_machine.h"

namespace Gk3 {

int32 SysExport::getParamCount() const {
	if (Gk3Engine::isDeveloperMode())
		return paramCount;

	int32 count = 0;

	while (count < kSysExportMaxParams && paramTypes[count])
		count++;

	return count;
}

bool SysExport::matchesSignature(const byte *pattern) const {
	if (returnType != pattern[0])
		return false;

	int32 count = getParamCount();

	if (count != pattern[1])
		return false;

	for (int32 i = 0; i < count; i++) {
		if (paramTypes[i] != pattern[i + 2])
			return false;
	}

	return true;
}

bool SysExport::matchesNoArgSignature(const byte *pattern) const {
	return returnType == pattern[0] && !pattern[1];
}

SysExports::~SysExports() {
}

SysExports::SysExports(int32 count, const SysExport *const *source) {
	setRecords(nullptr, count);
	assignSorted(source);
}

SysExports::SysExports() {
	const SysExport *rows[kSysExportRowCount];
	int32 count = 0;
	bool developer = Gk3Engine::isDeveloperMode();
	bool demo = g_engine->isDemo();

	for (int32 i = 0; i < 117; i++) {
		if (!demo || i != kSysExportDemoAbsentDoesSidneyFileExist)
			rows[count++] = &kCommandRows1[i];

		if (!demo || (i != kSysExportDemoAbsentShowBinocs && i != kSysExportDemoAbsentShowDrivingInterface && i != kSysExportDemoAbsentShowSidney))
			rows[count++] = &kCommandRows2[i];

		if (!demo || (i != kSysExportDemoAbsentFollowOnDrivingMap && i != kSysExportDemoAbsentSidneySearchLoadSubject))
			rows[count++] = &kCommandRows3[i];

		if (developer || i < kSysExportDeveloperRowFirst || i >= kSysExportDeveloperRowFirst + kSysExportDeveloperRowCount)
			rows[count++] = &kCommandRows4[i];
	}

	setRecords(nullptr, count);
	assignSorted(rows);
}

void SysExports::assignSorted(const SysExport *const *source) {
	for (uint32 i = 0; i < _records.size(); i++)
		_records[i] = source[i];

	for (uint32 i = 1; i < _records.size(); i++) {
		const SysExport *current = _records[i];
		uint32 position = i;

		while (position > 0 && compareExportNames(_records[position - 1], current) > 0) {
			_records[position] = _records[position - 1];
			position--;
		}

		_records[position] = current;
	}
}

const SysExport *SysExports::findExport(const char *name, uint32 length) const {
	if (length == 0xFFFFFFFF)
		length = strlen(name);

	for (uint32 i = 0; i < _records.size(); i++) {
		const SysExport *record = _records[i];

		if ((uint32)record->nameLength == length && scumm_strnicmp(record->name, name, length) == 0)
			return record;
	}

	return nullptr;
}

int SysExports::compareExportNames(const SysExport *first, const SysExport *second) {
	return scumm_stricmp(first->name, second->name);
}

int32 SysExports::setRecords(const SysExport *const *source, int32 count) {
	if ((int32)_records.size() != count)
		_records.resize(count);

	int32 index = 0;

	if (source && !_records.empty()) {
		while (index < (int32)_records.size()) {
			_records[index] = source[index];
			index++;
		}
	}

	return index;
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

void SysExports::dumpNamesContaining(const char *text, const ReportScope *parent) const {
	Common::String lowerText(text);

	lowerText.toLowercase();

	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (uint32 i = 0; i < _records.size(); i++) {
		Common::String lowerName(_records[i]->name);

		lowerName.toLowercase();

		if (strstr(lowerName.c_str(), lowerText.c_str()))
			dumpEntry((int32)i, &scope);
	}
}

void SysExports::dumpHelpContaining(const char *text, const ReportScope *parent) const {
	Common::String lowerText(text);

	lowerText.toLowercase();

	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (uint32 i = 0; i < _records.size(); i++) {
		const SysExport *record = _records[i];
		Common::String lowerName(record->name);

		lowerName.toLowercase();

		bool found = strstr(lowerName.c_str(), lowerText.c_str()) != nullptr;
		if (!found) {
			Common::String lowerSignature(record->signatureText);

			lowerSignature.toLowercase();
			found = strstr(lowerSignature.c_str(), lowerText.c_str()) != nullptr;
		}

		if (!found) {
			Common::String lowerHelp(record->help);

			lowerHelp.toLowercase();
			found = strstr(lowerHelp.c_str(), lowerText.c_str()) != nullptr;
		}

		if (found)
			dumpEntry((int32)i, &scope);
	}
}

void SysExports::dumpAll(const ReportScope *parent) const {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (uint32 i = 0; i < _records.size(); i++)
		dumpEntry((int32)i, &scope);
}

void SysExports::dumpHelp(const char *name, const ReportScope *parent) const {
	const SysExport *record = findExport(name, 0xFFFFFFFF);
	if (!record) {
		Gk3Engine::report(__FILE__, __LINE__, 6, 0, "Error: '%s' is not a valid sheep command. Call DumpCommands() to see valid commands.\n", name);
		return;
	}

	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("** ");
	printSignature(record, &scope);
	scope.print(" **\n%s\n", record->help);
}

void SysExports::dumpEntry(int32 index, ReportScope *scope) const {
	scope->print("%s\n", _records[index]->name);
	scope->indent();
	printSignature(_records[index], scope);
	scope->writeRaw("\n", -1);
	scope->unindent();
}

void SysExports::printSignature(const SysExport *record, ReportScope *scope) {
	if (record->level)
		scope->print("[DEBUG] ");

	if (record->flags & 1)
		scope->print("(wait) ");

	scope->writeRaw(record->signatureText, -1);
}

} // End of namespace Gk3
