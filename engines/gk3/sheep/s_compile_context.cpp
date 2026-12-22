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

#include "gk3/sheep/s_code_gen.h"
#include "gk3/sheep/s_compile_context.h"
#include "gk3/sheep/s_compiler.h"
#include "gk3/sheep/s_lexer.h"
#include "gk3/sheep/s_parser.h"

namespace Gk3 {

SCompilerBase::SCompilerBase() : _context(nullptr) {
}

SCompilerBase::~SCompilerBase() {
}

void SCompilerBase::setContext(SCompileContext *context) {
	_context = context;
}

void SCompilerBase::attach(SCompileContext *context) {
	setContext(context);
}

bool SCompilerBase::isAttached() {
	return _context && _context->hasAllComponents();
}

SCompileMessage::SCompileMessage() {
}

SCompileMessage::~SCompileMessage() {
}

void SCompileMessage::beginMessage() {
	reset();
	_origin = kOriginCompiler;

	int32 line = _context->_lexer->getLine();
	int32 column = _context->_lexer->getColumn();

	applyManipulator(kManipulatorLocation);
	appendText("'");
	appendText(_context->_name);
	appendText("' (line ");
	appendInt(line);
	appendText(", col ");
	appendInt(column);
	appendText(") <");
	appendText(_context->_contextText);
	appendText(">");
	applyManipulator(kManipulatorText);
}

SCompileContext::SCompileContext() : _name(nullptr), _source(nullptr), _lexer(nullptr), _parser(nullptr), _codeGen(nullptr), _sysExports(nullptr), _compiler(nullptr), _reporter(nullptr) {
	memset(_contextText, 0, sizeof(_contextText));
}

SCompileContext::~SCompileContext() {
	if (_lexer)
		_lexer->setContext(nullptr);

	if (_parser)
		_parser->setContext(nullptr);

	if (_codeGen)
		_codeGen->setContext(nullptr);

	if (_compiler)
		_compiler->setContext(nullptr);
}

void SCompileContext::bindComponents() {
	_message.setContext(this);
	_lexer->attach(this);
	_parser->attach(this);
	_codeGen->attach(this);
	_compiler->attach(this);
}

bool SCompileContext::hasAllComponents() {
	return _name && *_name && _source && _lexer && _parser && _codeGen && _sysExports && _compiler && _reporter;
}

} // End of namespace Gk3
