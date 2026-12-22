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

#ifndef GK3_SHEEP_S_CODE_GEN_H
#define GK3_SHEEP_S_CODE_GEN_H

#include "common/scummsys.h"
#include "common/stream.h"

#include "gk3/sheep/s_compiler_base.h"
#include "gk3/sheep/s_object_header.h"
#include "gk3/sheep/s_section.h"

namespace Gk3 {

class SCodeGen : public SSection, public SCompilerBase {
public:
	explicit SCodeGen(int mode);
	~SCodeGen() override;

	void write(Common::WriteStream *stream) override;
	int32 getSize() override;
	int32 getHeaderSize() override;
	void writeHeader(Common::WriteStream *stream) override;
	int32 getEntryCount() override;
	int32 getEntriesSize() override;
	int32 getEntrySize(int32 index) override;
	void writeEntries(Common::WriteStream *stream) override;

	void emitOpcode(byte opcode);
	int32 getCodeSize() const;
	int32 addStringConstant(const char *text);
	void updateActiveSections();

	void setCurrentLine(int32 line) { _currentLine = line; }
	void setLineStarted(bool lineStarted) { _lineStarted = lineStarted; }
	SSysImportSection *getSysImports() { return &_sysImports; }
	SVariableSection *getVariables() { return &_variables; }
	SFunctionSection *getFunctions() { return &_functions; }
	SExportSection *getExports() { return &_exports; }
	SCodeSection *getCode() { return &_code; }

private:
	SObjectHeader _header;
	SSysImportSection _sysImports;
	SSheepImportSection _sheepImports;
	SExportSection _exports;
	SStringSection _strings;
	SVariableSection _variables;
	SFunctionSection _functions;
	SCodeSection _code;
	SDebugSection _debug;
	int _mode;
	bool _lineStarted;
	int32 _currentLine;
	SSection *_sectionPtrs[8];
	SSection *_activeSections[8];
	int32 _activeCount;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_CODE_GEN_H
