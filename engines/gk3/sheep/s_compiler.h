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

#ifndef GK3_SHEEP_S_COMPILER_H
#define GK3_SHEEP_S_COMPILER_H

#include "common/array.h"
#include "common/memstream.h"
#include "common/scummsys.h"
#include "common/stream.h"
#include "common/util.h"

#include "gk3/sheep/s_compiler_base.h"
#include "gk3/sheep/s_symbol.h"

namespace Gk3 {

class SCodeGen;
class SLexer;
class SParser;
class SysExports;
class ZReporter;

class SCompiler : public SCompilerBase {
public:
	SCompiler(int mode, int functionSet, SysExports *sysExports);
	~SCompiler() override;

	bool compile(const char *name, Common::MemoryReadStream *source, ZReporter *reporter);
	void writeOutput(Common::WriteStream *sink);
	int32 getOutputSize();

	void defineLabel(int32 symbolIndex, int32 codeOffset, int32 line, int32 column);
	int32 referenceLabel(int32 symbolIndex, int32 codeOffset);
	void defineFunction(int32 symbolIndex, int32 codeOffset, bool exported);
	void addExport(int32 functionOffset);
	void defineVariable(int32 type, int32 symbolIndex, int32 value);
	bool getVariableInfo(int32 symbolIndex, int32 *outType, int32 *outIndex);
	int32 internString(int32 symbolIndex);
	bool resolveCall(int32 symbolIndex, int32 argumentCount, int32 *paramTypes, int32 *returnType, int32 *importIndex);
	int32 addLabelFixup(int32 codeOffset);
	void applyLabelFixups();

	SSymbolTable *getSymbolTable() { return &_symbolTable; }

private:
	int _mode;
	int _functionSet;
	Common::Array<Common::Pair<int32, int32> > _labelFixups;
	Common::Array<int32> _labelSlots;
	SSymbolTable _symbolTable;
	SLexer *_lexer;
	SParser *_parser;
	SCodeGen *_codeGen;
	SysExports *_sysExports;
	SysExports *_ownedSysExports;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_COMPILER_H
