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

#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_object.h"
#include "gk3/sheep/s_object_data.h"
#include "gk3/sheep/sheep_code_cursor.h"

namespace Gk3 {

SheepCodeCursor::SheepCodeCursor() : _base(nullptr), _size(0), _funcStart(nullptr), _funcLength(0), _ip(nullptr), _machine(nullptr), _sheep(nullptr) {
}

int32 SheepCodeCursor::setFunction(SObject *sheep, int functionIndex) {
	_sheep = sheep;
	sheep->touch();

	const SObjectData *data = sheep->getData();
	const SComponent &code = data->getCode();
	const SComponent &functions = data->getFunctions();
	if (!code.isPresent() || !functions.isPresent() || functionIndex < 0 || functionIndex >= functions.getDataCount()) {
		warning("SheepCodeCursor::setFunction(): function %d cannot be located", functionIndex);
		clear();
		return 0;
	}

	_base = code.getData() + code.getDataOffset();
	_size = code.getDataSize();
	_ip = _base;

	int32 codeOffset = functions.getFunctionCodeOffset(functionIndex);

	_funcLength = functions.getFunctionLength(functionIndex, code);
	_funcStart = _base + codeOffset;
	_ip = _funcStart;
	return _funcLength;
}

void SheepCodeCursor::setCode(const byte *functionStart, int32 length) {
	_base = functionStart;
	_size = length;
	_funcStart = functionStart;
	_funcLength = length;
	_ip = functionStart;
}

bool SheepCodeCursor::hasCode() const {
	return _machine && _sheep && isValid();
}

void SheepCodeCursor::clear() {
	_base = nullptr;
	_funcStart = nullptr;
	_ip = nullptr;
	_size = 0;
	_funcLength = 0;
	_sheep = nullptr;
}

bool SheepCodeCursor::isValid() const {
	if (!_base)
		return false;

	if (_size < 0)
		return false;

	if (!_funcStart)
		return false;

	if (_funcLength < 0 || _funcStart < _base)
		return false;

	const byte *functionEnd = _funcStart + _funcLength;
	if (functionEnd > _base + _size)
		return false;

	if (!_ip)
		return false;

	return _ip >= _funcStart && _ip <= functionEnd;
}

} // End of namespace Gk3
