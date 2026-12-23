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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/dev/report_scope.h"
#include "gk3/sheep/sys_exports.h"

namespace Gk3 {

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
		warning("SysExports::dumpHelp(): '%s' is not a valid sheep command. Call DumpCommands() to see valid commands", name);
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
