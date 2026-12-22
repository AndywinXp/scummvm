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

#ifndef GK3_SHEEP_S_OBJECT_H
#define GK3_SHEEP_S_OBJECT_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/sheep/sheep_value.h"

namespace Gk3 {

class ReportScope;
class SLoadContext;
class SObjectData;
class SysExports;
struct SysExport;

class SObject {
public:
	SObject();
	virtual ~SObject();

	void setUsed(bool used);
	int32 touch();
	bool link(SLoadContext *context, SysExports *exports);
	const SObjectData *getData() const { return _data; }
	const char *getStringConstant(int32 offset) const;

	void dump(const ReportScope *parent) const;
	void dumpBrief(const ReportScope *parent) const;

	bool isUsed() const { return _used; }
	int32 getLastUsedMs() const { return _lastUsedMs; }
	int getRefCount() const { return _refCount; }
	void setRefCount(int refCount) { _refCount = refCount; }
	uint16 getMagic() const { return _magic; }
	bool getNoCache() const { return _noCache; }
	void setNoCache(bool noCache) { _noCache = noCache; }
	const SysExport *getImport(int32 index) const;
	int32 getImportCount() const { return (int32)_imports.size(); }
	SheepValue *getVariables() { return _variables.empty() ? nullptr : &_variables[0]; }
	int32 getVariableCount() const { return (int32)_variables.size(); }

private:
	static uint16 _nextMagic;

	bool _used;
	int32 _lastUsedMs;
	int _refCount;
	Common::Array<const SysExport *> _imports;
	Common::Array<SheepValue> _variables;
	SObjectData *_data;
	uint16 _magic;
	bool _noCache;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_OBJECT_H
