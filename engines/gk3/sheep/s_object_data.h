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

#ifndef GK3_SHEEP_S_OBJECT_DATA_H
#define GK3_SHEEP_S_OBJECT_DATA_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/sheep/s_component.h"

namespace Gk3 {

class SLoadContext;
class SObjectHeader;

class SObjectData {
public:
	SObjectData(int compileMode, int functionSet);
	~SObjectData();

	void clear();
	bool load(SLoadContext *context);
	int32 getLineForOffset(int32 codeOffset) const;
	void dump(Common::String *out) const;

	static const char *getComponentName(int index);
	static const char *getTypeName(int type);
	static const char *getDebugKindName(int kind);

	const SComponent &getRoot() const { return _root; }
	const SObjectHeader *getHeader() const { return _header; }
	const SComponent &getSysImports() const { return _sysImports; }
	const SComponent &getSheepImports() const { return _sheepImports; }
	const SComponent &getSheepExports() const { return _sheepExports; }
	const SComponent &getStringConsts() const { return _stringConsts; }
	const SComponent &getVariables() const { return _variables; }
	const SComponent &getFunctions() const { return _functions; }
	const SComponent &getCode() const { return _code; }
	const SComponent &getDebug() const { return _debug; }
	const Common::String &getName() const { return _name; }
	int getCompileMode() const { return _compileMode; }
	int getFunctionSet() const { return _functionSet; }

private:
	enum AcceptResult {
		kAcceptNo = 0,
		kAcceptYes = 1,
		kAcceptDuplicate = 2
	};

	static int acceptSysImports(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptSheepImports(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptSheepExports(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptStringConsts(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptVariables(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptFunctions(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptCode(SLoadContext *context, SComponent *slot, const SComponent &candidate);
	static int acceptDebug(SLoadContext *context, SComponent *slot, const SComponent &candidate);

	SComponent _root;
	SObjectHeader *_header;
	SComponent _sysImports;
	SComponent _sheepImports;
	SComponent _sheepExports;
	SComponent _stringConsts;
	SComponent _variables;
	SComponent _functions;
	SComponent _code;
	SComponent _debug;
	int _compileMode;
	int _functionSet;
	Common::String _name;
	byte *_ownedBuffer;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_OBJECT_DATA_H
