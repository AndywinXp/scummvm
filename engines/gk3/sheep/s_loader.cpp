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

#include "common/textconsole.h"

#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

SLoadMessage::SLoadMessage() : _context(nullptr) {
}

SLoadMessage::~SLoadMessage() {
}

void SLoadMessage::beginMessage() {
	reset();
	_origin = kOriginLoader;
	applyManipulator(kManipulatorLocation);
	appendText("'");
	appendText(_context->_name);
	appendText("'");

	if (_context && _context->_componentName[0]) {
		appendText(" in component '");
		appendText(_context->_componentName);
		appendText("'");
	}

	applyManipulator(kManipulatorText);
}

SLoadContext::SLoadContext() : _name(nullptr), _buffer(nullptr), _length(0), _sysExports(nullptr), _objectData(nullptr), _reporter(nullptr), _loader(nullptr) {
	memset(_componentName, 0, sizeof(_componentName));
}

SLoadContext::~SLoadContext() {
	if (_reporter)
		_reporter->reset();
	else
		warning("SLoadContext::~SLoadContext(): the context has no reporter");
}

bool SLoadContext::isLoaded(bool nameOnly) {
	bool result = _name && *_name && _reporter;

	if (!nameOnly && result)
		return _buffer && (int32)_length > 0 && _objectData;

	return result;
}

void SLoadContext::attach() {
	_message._context = this;
	_message.beginMessage();

	if (_loader)
		_loader->setContextViaSlot1(this);
}

SLoaderBase::SLoaderBase() : _context(nullptr) {
}

SLoaderBase::~SLoaderBase() {
}

void SLoaderBase::setContext(SLoadContext *context) {
	_context = context;
}

void SLoaderBase::setContextViaSlot1(SLoadContext *context) {
	setContext(context);
}

bool SLoaderBase::contextIsReady() {
	return _context && _context->isLoaded(false);
}

SLoader::SLoader(int compileMode, int functionSet) : _target(nullptr), _sysExports(nullptr) {
	_objectData = new SObjectData(compileMode, functionSet);
}

SLoader::~SLoader() {
	delete _objectData;
	_objectData = nullptr;
}

bool SLoader::onLoaded() {
	return true;
}

bool SLoader::load(const char *name, const byte *buffer, uint32 length, ZReporter *reporter, SysExports *sysExports) {
	SLoadContext localContext;
	SLoadContext *context = _context;

	if (!context)
		context = &localContext;

	context->_name = name;
	context->_buffer = buffer;
	context->_length = length;
	context->_sysExports = sysExports;
	context->_objectData = _objectData;
	context->_reporter = reporter;
	context->_loader = this;
	context->attach();

	bool result = _objectData->load(context);

	if (result)
		result = onLoaded();

	if (!context->_objectData)
		_objectData = nullptr;

	if (reporter->getErrors() > 0 || reporter->getFatals() > 0) {
		reporter->reset();
		result = false;
	}

	if (_context == &localContext)
		_context = nullptr;

	return result;
}

bool SLoader::loadAndLink(const char *name, const byte *buffer, uint32 length, SObject *target, SysExports *sysExports, ZReporter *reporter) {
	_target = target;
	_sysExports = sysExports;
	return load(name, buffer, length, reporter, sysExports);
}

CompileSession::CompileSession(int compileMode, int functionSet) : SLoader(compileMode, functionSet) {
}

CompileSession::~CompileSession() {
}

bool CompileSession::onLoaded() {
	return _target->link(_context, _sysExports);
}

} // End of namespace Gk3
