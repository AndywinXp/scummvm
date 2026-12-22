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

#ifndef GK3_SHEEP_S_COMPILE_CONTEXT_H
#define GK3_SHEEP_S_COMPILE_CONTEXT_H

#include "common/memstream.h"
#include "common/scummsys.h"

#include "gk3/sheep/s_compiler_base.h"
#include "gk3/sheep/s_message.h"

namespace Gk3 {

class SCodeGen;
class SCompiler;
class SLexer;
class SParser;
class SysExports;
class ZReporter;

class SCompileMessage : public SMessage, public SCompilerBase {
public:
	SCompileMessage();
	~SCompileMessage() override;

	void beginMessage() override;
};

class SCompileContext {
public:
	SCompileContext();
	virtual ~SCompileContext();

	void bindComponents();
	bool hasAllComponents();

	SCompileMessage *getMessage() { return &_message; }
	ZReporter *getReporter() const { return _reporter; }

private:
	friend class SCompileMessage;
	friend class SCompiler;
	friend class SLexer;
	friend class SParser;

	SCompileMessage _message;
	char _contextText[13];
	const char *_name;
	Common::MemoryReadStream *_source;
	SLexer *_lexer;
	SParser *_parser;
	SCodeGen *_codeGen;
	SysExports *_sysExports;
	SCompiler *_compiler;
	ZReporter *_reporter;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_COMPILE_CONTEXT_H
