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

#ifndef GK3_SHEEP_SYS_EXPORTS_H
#define GK3_SHEEP_SYS_EXPORTS_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

class ReportScope;

enum {
	kSysExportRowCount = 468,
	kSysExportProductionRowCount = 455,
	kSysExportDeveloperRowFirst = 99,
	kSysExportDeveloperRowCount = 13,
	kSysExportDemoRowCount = 449,
	kSysExportDemoAbsentDoesSidneyFileExist = 104,
	kSysExportDemoAbsentShowBinocs = 13,
	kSysExportDemoAbsentShowDrivingInterface = 15,
	kSysExportDemoAbsentShowSidney = 17,
	kSysExportDemoAbsentFollowOnDrivingMap = 106,
	kSysExportDemoAbsentSidneySearchLoadSubject = 113,
	kSysExportMaxParams = 9
};

struct SysExport {
	int32 getParamCount() const;
	bool matchesSignature(const byte *pattern) const;
	bool matchesNoArgSignature(const byte *pattern) const;

	int32 nameLength;
	const char *name;
	const char *signatureText;
	const char *help;
	SheepCommandFunction wrapper;
	uint32 flags;
	int32 level;
	int32 returnType;
	int32 paramCount;
	int32 paramTypes[kSysExportMaxParams];
};

class SysExports {
public:
	SysExports();
	SysExports(int32 count, const SysExport *const *source);
	~SysExports();

	const SysExport *findExport(const char *name, uint32 length) const;

	static int callDisableCurrentSheepCaching(SheepCall *call);
	static int callGetCurrentSheepFunction(SheepCall *call);
	static int callGetCurrentSheepName(SheepCall *call);
	static int callSetTopSheep(SheepCall *call);

	void dumpNamesContaining(const char *text, const ReportScope *parent) const;
	void dumpHelpContaining(const char *text, const ReportScope *parent) const;
	void dumpAll(const ReportScope *parent) const;
	void dumpHelp(const char *name, const ReportScope *parent) const;
	void dumpEntry(int32 index, ReportScope *scope) const;
	static void printSignature(const SysExport *record, ReportScope *scope);

private:
	void assignSorted(const SysExport *const *source);
	int32 setRecords(const SysExport *const *source, int32 count);
	static int compareExportNames(const SysExport *first, const SysExport *second);

	static const SysExport kCommandRows1[117];
	static const SysExport kCommandRows2[117];
	static const SysExport kCommandRows3[117];
	static const SysExport kCommandRows4[117];

	Common::Array<const SysExport *> _records;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_SYS_EXPORTS_H
