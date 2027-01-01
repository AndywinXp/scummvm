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

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_expression.h"
#include "video/quicktime/modern/wired_numbers.h"
#include "video/quicktime/modern/wired_params.h"

namespace QuickTimeModern {

namespace {

using QuickTime::AtomContainer;
using QuickTime::ComponentResult;

// The kinds of value that a parameter can be read as, by the numbers of the original
enum ValueType {
	kTypeByte = 1,
	kTypeShort = 2,
	kTypeLong = 3,
	kTypeMatrix = 4,
	kTypeGraphicsMode = 5,
	kTypeBytes = 6,
	kTypePascalString = 7,
	kTypeFloat = 8,
	kTypePoint = 9,
	kTypeAtom = 10,
	kTypeEvent = 11,
	kTypeFixed = 12,
	kTypeFixed88 = 13,
	kTypeRegion = 14,
	kTypeLongs = 15,
	kTypeCString = 16
};

const QuickTime::OSType kTagFlag = MKTAG('f', 'l', 'a', 'g');
const QuickTime::OSType kTagParameter = MKTAG('p', 'a', 'r', 'm');
const QuickTime::OSType kTagExpression = MKTAG('e', 'x', 'p', 'r');
const QuickTime::OSType kTagMinimum = MKTAG('m', 'i', 'n', 'v');
const QuickTime::OSType kTagMaximum = MKTAG('m', 'a', 'x', 'v');

// The atoms that stand for a text inside a parameter: the variable of a sprite track (the operand 3079)
// and the variable of a Flash track (9216)
const QuickTime::OSType kVariableAtom = 0x00000C07;
const QuickTime::OSType kFlashVariableAtom = 0x00002400;
const int32 kSpriteVariableOperand = 3079;

// unimpErr of the original headers
const ComponentResult kUnimplemented = -4;

// The data of an atom that has no atoms inside it, copied into a buffer. A number of bytes that the
// buffer cannot hold is an error, and so is one that it does not fill unless it may be filled in part.
// Atom 0 is the root of the container.
ComponentResult copyAtomData(const AtomContainer *container, WiredAtom atom, bool sizeOrLess, uint32 size, void *out, uint32 *actual) {
	if (actual)
		*actual = 0;

	if (!container)
		return QuickTime::kAtomErrInvalidAtom;

	if (!size || !out)
		return kParamErr;

	const WiredAtom target = atom ? atom : AtomContainer::kRoot;
	if (container->countChildren(target, 0))
		return QuickTime::kAtomErrNotLeaf;

	uint32 held = 0;
	const byte *data = container->dataOf(target, held);
	if (!data)
		return QuickTime::kAtomErrInvalidAtom;

	if (held > size || (!sizeOrLess && held < size))
		return kParamErr;

	memcpy(out, data, held);
	if (actual)
		*actual = held;

	return QuickTime::kNoErr;
}

// All the data of an atom that has no atoms inside it
ComponentResult copyAtomDataToArray(const AtomContainer *container, WiredAtom atom, Common::Array<byte> &out) {
	out.clear();
	if (!container)
		return QuickTime::kAtomErrInvalidAtom;

	const WiredAtom target = atom ? atom : AtomContainer::kRoot;
	if (container->countChildren(target, 0))
		return QuickTime::kAtomErrNotLeaf;

	uint32 held = 0;
	const byte *data = container->dataOf(target, held);
	if (!data)
		return QuickTime::kAtomErrInvalidAtom;

	out.resize(held);
	if (held)
		memcpy(out.data(), data, held);

	return QuickTime::kNoErr;
}

bool isTextType(int valueType) {
	return valueType == kTypePascalString || valueType == kTypeCString;
}

// The limits and the number now of a rule, as the integers that the original takes
uint16 asShort(double value) {
	return (uint16)(int32)wiredTruncateToInt64(value);
}

uint32 asLong(double value) {
	return (uint32)wiredTruncateToInt64(value);
}

// A value that the toggle flag is applied to: it is 1 when the property is 0
bool isZeroByte(const WiredNumberRules *rules) {
	return rules && rules->hasCurrent ? (byte)asLong(rules->current) == 0 : true;
}

// The text of a string of a C string: up to the first 0
Common::String stringOfBytes(const Common::Array<byte> &bytes) {
	uint32 length = 0;
	while (length < bytes.size() && bytes[length])
		length++;

	return length ? Common::String((const char *)bytes.data(), length) : Common::String();
}

void storePascal(const Common::String &text, byte *value256) {
	const uint32 length = MIN<uint32>(text.size(), 255);
	value256[0] = (byte)length;
	if (length)
		memcpy(value256 + 1, text.c_str(), length);
}

} // End of anonymous namespace

struct WiredParameterReader::Parameter {
	uint32 flags;
	WiredAtom atom;
	WiredAtom minimumAtom;
	WiredAtom maximumAtom;
	bool hasNumber;         // an expression gave a number
	bool hasText;           // an expression gave a text, which was asked for (QuickTime 5.02)
	float number;
	Common::String text;

	Parameter() : flags(0), atom(0), minimumAtom(0), maximumAtom(0), hasNumber(false), hasText(false), number(0) {}
};

WiredParameterReader::WiredParameterReader(WiredContext &context, const WiredActionList &actions, WiredAtom action) : _context(context), _actions(actions), _action(action) {
}

// What every kind of value starts with: the flags, the atom of the parameter, the expression it holds
// and the atoms of its limits
ComponentResult WiredParameterReader::prepare(uint index, int32 flagsMask, int valueType, Parameter &parameter) {
	const AtomContainer *container = _actions.container;

	WiredAtom flagsAtom = container ? container->findChildById(_action, kTagFlag, (int32)index) : 0;
	if (flagsAtom) {
		byte raw[4];
		ComponentResult result = copyAtomData(container, flagsAtom, false, 4, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		parameter.flags = READ_BE_UINT32(raw);
	}

	parameter.flags &= (uint32)flagsMask;
	parameter.atom = container ? container->findChild(_action, kTagParameter, index) : 0;
	if (!(parameter.flags & kWiredFlagToggle) && !parameter.atom)
		return kParamErr;

	WiredAtom expression = container ? container->findChild(parameter.atom, kTagExpression, 1) : 0;
	if (expression) {
		if (wiredVersion(_context) >= QuickTime::kVersion5_02) {
			WiredValue value;
			ComponentResult result = _context.evaluate(_actions, expression, value);
			if (result != QuickTime::kNoErr)
				return result;

			// The texts that a number type is given have been turned into numbers by the operand
			parameter.number = value.number;
			if (isTextType(valueType) && value.isText) {
				parameter.hasText = true;
				parameter.text = value.text;
			} else {
				parameter.hasNumber = true;
			}
		} else {
			ComponentResult result = _context.evaluate(_actions, expression, parameter.number);
			if (result != QuickTime::kNoErr)
				return result;

			parameter.hasNumber = true;
		}
	}

	parameter.minimumAtom = container ? container->findChildById(_action, kTagMinimum, (int32)index) : 0;
	parameter.maximumAtom = container ? container->findChildById(_action, kTagMaximum, (int32)index) : 0;
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readByte(uint index, byte &value, const WiredNumberRules *rules) {
	Parameter parameter;
	ComponentResult result = prepare(index, rules ? rules->flagsMask : 0, kTypeByte, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (parameter.flags & kWiredFlagToggle) {
		value = isZeroByte(rules) ? 1 : 0;
		return QuickTime::kNoErr;
	}

	if (parameter.hasNumber) {
		value = (byte)wiredRoundFloat(parameter.number);
		return QuickTime::kNoErr;
	}

	return copyAtomData(_actions.container, parameter.atom, false, 1, &value, nullptr);
}

ComponentResult WiredParameterReader::readShort(uint index, int16 &value, const WiredNumberRules *rules) {
	Parameter parameter;
	ComponentResult result = prepare(index, rules ? rules->flagsMask : 0, kTypeShort, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	const AtomContainer *container = _actions.container;
	const uint16 current = rules && rules->hasCurrent ? asShort(rules->current) : 0;
	if (parameter.flags & kWiredFlagToggle) {
		value = current == 0 ? 1 : 0;
		return QuickTime::kNoErr;
	}

	uint16 destination;
	if (parameter.hasNumber) {
		destination = (uint16)wiredRoundFloat(parameter.number);
	} else {
		byte raw[2];
		result = copyAtomData(container, parameter.atom, false, 2, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		destination = READ_BE_UINT16(raw);
	}

	const bool hasMinimum = rules && rules->hasMinimum;
	const bool hasMaximum = rules && rules->hasMaximum;
	uint16 minimum = hasMinimum ? asShort(rules->minimum) : 0;
	uint16 maximum = hasMaximum ? asShort(rules->maximum) : 0;
	if (hasMinimum && parameter.minimumAtom) {
		byte raw[2];
		result = copyAtomData(container, parameter.minimumAtom, false, 2, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		minimum = READ_BE_UINT16(raw);
	}

	if (hasMaximum && parameter.maximumAtom) {
		byte raw[2];
		result = copyAtomData(container, parameter.maximumAtom, false, 2, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		maximum = READ_BE_UINT16(raw);
	}

	const bool isSigned = rules && rules->isSigned;
	if (parameter.flags & kWiredFlagDelta)
		wiredScaleAndClampShort(destination, current, (int16)destination, (uint8)parameter.flags, hasMinimum, minimum, hasMaximum, maximum, isSigned);
	else
		wiredScaleAndClampShort(destination, destination, 0, (uint8)parameter.flags, hasMinimum, minimum, hasMaximum, maximum, isSigned);

	value = (int16)destination;
	return QuickTime::kNoErr;
}

// The long, fixed and 8.8 fixed numbers are read the same way; a number that an expression gives is
// made into the kind that was asked for
ComponentResult WiredParameterReader::readInteger32(uint index, int valueType, int32 &value, const WiredNumberRules *rules) {
	Parameter parameter;
	ComponentResult result = prepare(index, rules ? rules->flagsMask : 0, valueType, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	const AtomContainer *container = _actions.container;
	const int32 current = rules && rules->hasCurrent ? (int32)asLong(rules->current) : 0;
	if (parameter.flags & kWiredFlagToggle) {
		value = current == 0 ? 1 : 0;
		return QuickTime::kNoErr;
	}

	int32 destination;
	if (parameter.hasNumber) {
		if (valueType == kTypeFixed)
			destination = wiredDoubleToFixed((double)parameter.number);
		else if (valueType == kTypeFixed88)
			destination = (int32)wiredTruncateToInt64((double)parameter.number * 256.0);
		else
			destination = (int32)wiredRoundFloat(parameter.number);
	} else {
		byte raw[4];
		result = copyAtomData(container, parameter.atom, false, 4, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		destination = (int32)READ_BE_UINT32(raw);
	}

	const bool hasMinimum = rules && rules->hasMinimum;
	const bool hasMaximum = rules && rules->hasMaximum;
	uint32 minimum = hasMinimum ? asLong(rules->minimum) : 0;
	uint32 maximum = hasMaximum ? asLong(rules->maximum) : 0;
	if (hasMinimum && parameter.minimumAtom) {
		byte raw[4];
		result = copyAtomData(container, parameter.minimumAtom, false, 4, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		minimum = READ_BE_UINT32(raw);
	}

	if (hasMaximum && parameter.maximumAtom) {
		byte raw[4];
		result = copyAtomData(container, parameter.maximumAtom, false, 4, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		maximum = READ_BE_UINT32(raw);
	}

	const bool isSigned = rules && rules->isSigned;
	if (parameter.flags & kWiredFlagDelta)
		wiredScaleAndClampLong(destination, current, destination, (uint8)parameter.flags, hasMinimum, minimum, hasMaximum, (int32)maximum, isSigned);
	else
		wiredScaleAndClampLong(destination, destination, 0, (uint8)parameter.flags, hasMinimum, minimum, hasMaximum, (int32)maximum, isSigned);

	value = destination;
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readLong(uint index, int32 &value, const WiredNumberRules *rules) {
	return readInteger32(index, kTypeLong, value, rules);
}

ComponentResult WiredParameterReader::readFixed(uint index, QuickTime::Fixed &value, const WiredNumberRules *rules) {
	return readInteger32(index, kTypeFixed, value, rules);
}

ComponentResult WiredParameterReader::readFixed88(uint index, int32 &value, const WiredNumberRules *rules) {
	return readInteger32(index, kTypeFixed88, value, rules);
}

ComponentResult WiredParameterReader::readFloat(uint index, float &value, const WiredNumberRules *rules) {
	Parameter parameter;
	ComponentResult result = prepare(index, rules ? rules->flagsMask : 0, kTypeFloat, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	const AtomContainer *container = _actions.container;
	const float current = rules && rules->hasCurrent ? (float)rules->current : 0.0f;
	if (parameter.flags & kWiredFlagToggle) {
		value = current == 0.0f ? 1.0f : 0.0f;
		return QuickTime::kNoErr;
	}

	float destination;
	if (parameter.hasNumber) {
		destination = parameter.number;
	} else {
		byte raw[4];
		result = copyAtomData(container, parameter.atom, false, 4, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		const uint32 bits = READ_BE_UINT32(raw);
		memcpy(&destination, &bits, sizeof(destination));
	}

	const bool hasMinimum = rules && rules->hasMinimum;
	const bool hasMaximum = rules && rules->hasMaximum;
	float minimum = hasMinimum ? (float)rules->minimum : 0.0f;
	float maximum = hasMaximum ? (float)rules->maximum : 0.0f;
	if (hasMinimum && parameter.minimumAtom) {
		byte raw[4];
		result = copyAtomData(container, parameter.minimumAtom, false, 4, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		const uint32 bits = READ_BE_UINT32(raw);
		memcpy(&minimum, &bits, sizeof(minimum));
	}

	if (hasMaximum && parameter.maximumAtom) {
		byte raw[4];
		result = copyAtomData(container, parameter.maximumAtom, false, 4, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		const uint32 bits = READ_BE_UINT32(raw);
		memcpy(&maximum, &bits, sizeof(maximum));
	}

	if (parameter.flags & kWiredFlagDelta)
		destination = current + destination;

	if (hasMinimum && hasMaximum)
		wiredClampOrWrapFloat(destination, (uint8)parameter.flags, minimum, maximum, wiredVersion(_context));

	value = destination;
	return QuickTime::kNoErr;
}

// The text that a variable of the sprite track holds, a string as it is and a number as it is written
ComponentResult WiredParameterReader::variableText(WiredAtom variableAtom, Common::String &text) {
	WiredOperandProvider *provider = _context.engine().findOperandProvider(kSpriteVariableOperand);
	if (!provider)
		return kUnimplemented;

	WiredValue value;
	ComponentResult result = provider->evaluate(_context, kSpriteVariableOperand, _actions, variableAtom, value);
	if (result != QuickTime::kNoErr)
		return result;

	text = value.isText ? value.text : wiredFormatFloat(value.number, wiredVersion(_context));
	return QuickTime::kNoErr;
}

// The text of a parameter that is not given by an expression and is a string with its length: the
// text of a variable, or the data
ComponentResult WiredParameterReader::plainText(const Parameter &parameter, Common::String &text) {
	const AtomContainer *container = _actions.container;
	WiredAtom variable = container ? container->findChild(parameter.atom, kVariableAtom, 1) : 0;
	if (variable)
		return variableText(variable, text);

	if (wiredVersion(_context) >= QuickTime::kVersion5_02) {
		// The variable of a Flash track needs the Flash handler of the original, which this engine does not have
		if (container && container->findChild(parameter.atom, kFlashVariableAtom, 1))
			return kUnimplemented;
	}

	byte buffer[256];
	buffer[0] = 0;
	uint32 held = 0;
	ComponentResult result = copyAtomData(container, parameter.atom, true, 256, buffer, &held);
	if (result != QuickTime::kNoErr)
		return result;

	text = Common::String((const char *)buffer + 1, MIN<uint32>(buffer[0], held ? held - 1 : 0));
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readPascalString(uint index, byte *value256) {
	Parameter parameter;
	ComponentResult result = prepare(index, 0, kTypePascalString, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	const QuickTime::Version version = wiredVersion(_context);
	if (version < QuickTime::kVersion4_12) {
		// QuickTime 3.0 does not give a number as a string
		if (parameter.hasNumber)
			return kInvalidMedia;

		value256[0] = 0;
		return copyAtomData(_actions.container, parameter.atom, true, 256, value256, nullptr);
	}

	Common::String text;
	if (parameter.hasNumber) {
		text = wiredFormatFloat(parameter.number, version);
	} else if (parameter.hasText) {
		text = parameter.text;
	} else {
		// A parameter that holds a variable gives its text, any other one the string that its data is
		value256[0] = 0;
		result = plainText(parameter, text);
		if (result != QuickTime::kNoErr)
			return result;
	}

	storePascal(text, value256);
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readCStringBytes(uint index, Common::Array<byte> &handle) {
	handle.clear();

	Parameter parameter;
	ComponentResult result = prepare(index, 0, kTypeCString, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	const QuickTime::Version version = wiredVersion(_context);
	if (version < QuickTime::kVersion4_12)
		return kParamErr;

	Common::String text;
	bool isText = true;
	if (parameter.hasNumber) {
		text = wiredFormatFloat(parameter.number, version);
	} else if (parameter.hasText) {
		text = parameter.text;
	} else {
		const AtomContainer *container = _actions.container;
		WiredAtom variable = container ? container->findChild(parameter.atom, kVariableAtom, 1) : 0;
		if (variable) {
			result = variableText(variable, text);
			if (result != QuickTime::kNoErr)
				return result;
		} else {
			// The variable of a Flash track needs the Flash handler of the original, which this engine does not have
			if (version >= QuickTime::kVersion5_02 && container && container->findChild(parameter.atom, kFlashVariableAtom, 1))
				return kUnimplemented;

			// The data as it is; QuickTime 5 makes sure that the string ends with 0
			result = copyAtomDataToArray(container, parameter.atom, handle);
			if (result != QuickTime::kNoErr)
				return result;

			if (version >= QuickTime::kVersion5_02 && (handle.empty() || handle.back() != 0))
				handle.push_back(0);

			isText = false;
		}
	}

	if (isText) {
		for (uint i = 0; i < text.size(); i++)
			handle.push_back((byte)text[i]);

		handle.push_back(0);
	}

	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readCString(uint index, Common::String &value) {
	Common::Array<byte> handle;
	ComponentResult result = readCStringBytes(index, handle);
	if (result != QuickTime::kNoErr)
		return result;

	value = stringOfBytes(handle);
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readBytes(uint index, Common::Array<byte> &value) {
	Parameter parameter;
	ComponentResult result = prepare(index, 0, kTypeBytes, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	return copyAtomDataToArray(_actions.container, parameter.atom, value);
}

ComponentResult WiredParameterReader::readRegion(uint index, QuickTime::Region &value) {
	Parameter parameter;
	ComponentResult result = prepare(index, 0, kTypeRegion, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	Common::Array<byte> bytes;
	result = copyAtomDataToArray(_actions.container, parameter.atom, bytes);
	if (result != QuickTime::kNoErr)
		return result;

	decodeQuickDrawRegion(bytes, value);
	return QuickTime::kNoErr;
}

namespace {

// A matrix as the atom holds it: nine numbers, big endian
void readMatrixBytes(const byte *raw, QuickTime::Matrix &matrix) {
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++)
			matrix.m[row][column] = (int32)READ_BE_UINT32(raw + (row * 3 + column) * 4);
	}
}

} // End of anonymous namespace

ComponentResult WiredParameterReader::readMatrix(uint index, QuickTime::Matrix &value, const WiredMatrixRules *rules) {
	Parameter parameter;
	ComponentResult result = prepare(index, rules ? rules->flagsMask : 0, kTypeMatrix, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	// A matrix cannot be the value of an expression
	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	const AtomContainer *container = _actions.container;
	byte raw[36];
	result = copyAtomData(container, parameter.atom, false, 36, raw, nullptr);
	if (result != QuickTime::kNoErr)
		return result;

	QuickTime::Matrix destination;
	readMatrixBytes(raw, destination);

	const bool hasLimits = rules && rules->minimum && rules->maximum;
	QuickTime::Matrix minimum;
	QuickTime::Matrix maximum;
	QuickTime::matrixIdentity(minimum);
	QuickTime::matrixIdentity(maximum);
	if (rules && rules->minimum) {
		minimum = *rules->minimum;
		if (parameter.minimumAtom) {
			result = copyAtomData(container, parameter.minimumAtom, false, 36, raw, nullptr);
			if (result != QuickTime::kNoErr)
				return result;

			readMatrixBytes(raw, minimum);
		}
	}

	if (rules && rules->maximum) {
		maximum = *rules->maximum;
		if (parameter.maximumAtom) {
			result = copyAtomData(container, parameter.maximumAtom, false, 36, raw, nullptr);
			if (result != QuickTime::kNoErr)
				return result;

			readMatrixBytes(raw, maximum);
		}
	}

	if (parameter.flags & kWiredFlagDelta) {
		QuickTime::Matrix combined;
		if (rules && rules->current)
			combined = *rules->current;
		else
			QuickTime::matrixIdentity(combined);

		QuickTime::matrixConcat(destination, combined);
		destination = combined;
	}

	if (hasLimits) {
		for (int row = 0; row < 3; row++) {
			for (int column = 0; column < 3; column++)
				wiredScaleLongUsingCurrent(destination.m[row][column], (uint8)parameter.flags, (uint32)minimum.m[row][column], maximum.m[row][column]);
		}
	}

	value = destination;
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readGraphicsMode(uint index, GraphicsMode &value, const WiredGraphicsModeRules *rules) {
	Parameter parameter;
	ComponentResult result = prepare(index, rules ? rules->flagsMask : 0, kTypeGraphicsMode, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	// The mode is 32 bits, then the opcolor: three numbers of 16 bits
	const AtomContainer *container = _actions.container;
	byte raw[10];
	result = copyAtomData(container, parameter.atom, false, 10, raw, nullptr);
	if (result != QuickTime::kNoErr)
		return result;

	GraphicsMode destination;
	destination.mode = (uint16)READ_BE_UINT32(raw);
	for (int i = 0; i < 3; i++)
		destination.opColor[i] = READ_BE_UINT16(raw + 4 + i * 2);

	GraphicsMode minimum;
	GraphicsMode maximum;
	if (rules && rules->minimum) {
		minimum = *rules->minimum;
		if (parameter.minimumAtom) {
			result = copyAtomData(container, parameter.minimumAtom, false, 10, raw, nullptr);
			if (result != QuickTime::kNoErr)
				return result;

			minimum.mode = (uint16)READ_BE_UINT32(raw);
			for (int i = 0; i < 3; i++)
				minimum.opColor[i] = READ_BE_UINT16(raw + 4 + i * 2);
		}
	}

	if (rules && rules->maximum) {
		maximum = *rules->maximum;
		if (parameter.maximumAtom) {
			result = copyAtomData(container, parameter.maximumAtom, false, 10, raw, nullptr);
			if (result != QuickTime::kNoErr)
				return result;

			maximum.mode = (uint16)READ_BE_UINT32(raw);
			for (int i = 0; i < 3; i++)
				maximum.opColor[i] = READ_BE_UINT16(raw + 4 + i * 2);
		}
	}

	const bool hasMinimum = rules && rules->minimum;
	const bool hasMaximum = rules && rules->maximum;
	const bool isSigned = rules && rules->isSigned;
	const bool delta = (parameter.flags & kWiredFlagDelta) != 0;
	for (int i = 0; i < 3; i++) {
		const uint16 given = destination.opColor[i];
		const uint16 current = delta && rules && rules->current ? rules->current->opColor[i] : given;
		wiredScaleAndClampShort(destination.opColor[i], current, delta ? (int16)given : (int16)0, (uint8)parameter.flags, hasMinimum, minimum.opColor[i], hasMaximum, maximum.opColor[i], isSigned);
	}

	value = destination;
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readPoint(uint index, Common::Point &value, const WiredPointRules *rules) {
	Parameter parameter;
	ComponentResult result = prepare(index, rules ? rules->flagsMask : 0, kTypePoint, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	const AtomContainer *container = _actions.container;
	byte raw[4];
	result = copyAtomData(container, parameter.atom, false, 4, raw, nullptr);
	if (result != QuickTime::kNoErr)
		return result;

	// The first number is the vertical one, as in a QuickDraw point
	uint16 destination[2] = {READ_BE_UINT16(raw), READ_BE_UINT16(raw + 2)};
	uint16 minimum[2] = {0, 0};
	uint16 maximum[2] = {0, 0};
	uint16 current[2] = {0, 0};
	if (rules && rules->current) {
		current[0] = (uint16)rules->current->y;
		current[1] = (uint16)rules->current->x;
	}

	if (rules && rules->minimum) {
		minimum[0] = (uint16)rules->minimum->y;
		minimum[1] = (uint16)rules->minimum->x;
		if (parameter.minimumAtom) {
			result = copyAtomData(container, parameter.minimumAtom, false, 4, raw, nullptr);
			if (result != QuickTime::kNoErr)
				return result;

			minimum[0] = READ_BE_UINT16(raw);
			minimum[1] = READ_BE_UINT16(raw + 2);
		}
	}

	if (rules && rules->maximum) {
		maximum[0] = (uint16)rules->maximum->y;
		maximum[1] = (uint16)rules->maximum->x;
		if (parameter.maximumAtom) {
			result = copyAtomData(container, parameter.maximumAtom, false, 4, raw, nullptr);
			if (result != QuickTime::kNoErr)
				return result;

			maximum[0] = READ_BE_UINT16(raw);
			maximum[1] = READ_BE_UINT16(raw + 2);
		}
	}

	const bool hasMinimum = rules && rules->minimum;
	const bool hasMaximum = rules && rules->maximum;
	const bool isSigned = rules && rules->isSigned;
	const bool delta = (parameter.flags & kWiredFlagDelta) != 0;

	// The second number is done first, as the original does
	for (int i = 1; i >= 0; i--) {
		const uint16 given = destination[i];
		wiredScaleAndClampShort(destination[i], delta ? current[i] : given, delta ? (int16)given : (int16)0, (uint8)parameter.flags, hasMinimum, minimum[i], hasMaximum, maximum[i], isSigned);
	}

	value = Common::Point((int16)destination[1], (int16)destination[0]);
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readAtom(uint index, AtomContainer &value) {
	Parameter parameter;
	ComponentResult result = prepare(index, 0, kTypeAtom, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	const AtomContainer *container = _actions.container;
	if (!container)
		return QuickTime::kAtomErrInvalidAtom;

	// The first atom inside the parameter; without one the whole container is copied
	WiredAtom child = container->firstChild(parameter.atom);
	return container->copyAtom(child, value);
}

ComponentResult WiredParameterReader::readEvent(uint index, WiredEvent &value) {
	Parameter parameter;
	ComponentResult result = prepare(index, 0, kTypeEvent, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	const AtomContainer *container = _actions.container;
	WiredEvent event;
	if (wiredVersion(_context) >= QuickTime::kVersion5_02) {
		// The first 16 bytes are big endian, the rest is stored as the processor of the original keeps it
		byte raw[32];
		memset(raw, 0, sizeof(raw));
		result = copyAtomData(container, parameter.atom, true, 32, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		event.version = (int32)READ_BE_UINT32(raw);
		event.type = READ_BE_UINT32(raw + 4);
		event.where = Common::Point(READ_BE_INT16(raw + 10), READ_BE_INT16(raw + 8));
		event.flags = READ_BE_UINT32(raw + 12);
		if (event.version >= 2) {
			event.payload = READ_LE_UINT32(raw + 16);
			event.param[0] = READ_LE_UINT32(raw + 20);
			event.param[1] = READ_LE_UINT32(raw + 24);
			event.param[2] = READ_LE_UINT32(raw + 28);
		}
	} else {
		byte raw[16];
		result = copyAtomData(container, parameter.atom, false, 16, raw, nullptr);
		if (result != QuickTime::kNoErr)
			return result;

		event.version = (int32)READ_BE_UINT32(raw);
		event.type = READ_BE_UINT32(raw + 4);
		event.where = Common::Point(READ_BE_INT16(raw + 10), READ_BE_INT16(raw + 8));
		event.flags = READ_BE_UINT32(raw + 12);
	}

	value = event;
	return QuickTime::kNoErr;
}

ComponentResult WiredParameterReader::readFiveLongs(uint index, uint32 value[5]) {
	Parameter parameter;
	ComponentResult result = prepare(index, 0, kTypeLongs, parameter);
	if (result != QuickTime::kNoErr)
		return result;

	if (wiredVersion(_context) < QuickTime::kVersion4_12)
		return kParamErr;

	if (parameter.hasNumber || parameter.hasText)
		return kInvalidMedia;

	byte raw[20];
	result = copyAtomData(_actions.container, parameter.atom, false, 20, raw, nullptr);
	if (result != QuickTime::kNoErr)
		return result;

	for (int i = 0; i < 5; i++)
		value[i] = READ_BE_UINT32(raw + i * 4);

	return QuickTime::kNoErr;
}

// The interface of the parameters of an action, which does the work with the reader above

WiredParameters::WiredParameters(WiredContext &context, const WiredActionList &actions, WiredAtom action) : _context(context), _actions(actions), _action(action) {
}

ComponentResult WiredParameters::readByte(uint index, byte &value, const WiredNumberRules *rules) {
	return WiredParameterReader(_context, _actions, _action).readByte(index, value, rules);
}

ComponentResult WiredParameters::readShort(uint index, int16 &value, const WiredNumberRules *rules) {
	return WiredParameterReader(_context, _actions, _action).readShort(index, value, rules);
}

ComponentResult WiredParameters::readLong(uint index, int32 &value, const WiredNumberRules *rules) {
	return WiredParameterReader(_context, _actions, _action).readLong(index, value, rules);
}

ComponentResult WiredParameters::readFixed(uint index, QuickTime::Fixed &value, const WiredNumberRules *rules) {
	return WiredParameterReader(_context, _actions, _action).readFixed(index, value, rules);
}

ComponentResult WiredParameters::readFixed88(uint index, int32 &value, const WiredNumberRules *rules) {
	return WiredParameterReader(_context, _actions, _action).readFixed88(index, value, rules);
}

ComponentResult WiredParameters::readFloat(uint index, float &value, const WiredNumberRules *rules) {
	return WiredParameterReader(_context, _actions, _action).readFloat(index, value, rules);
}

ComponentResult WiredParameters::readPascalString(uint index, byte *value256) {
	return WiredParameterReader(_context, _actions, _action).readPascalString(index, value256);
}

ComponentResult WiredParameters::readCString(uint index, Common::String &value) {
	return WiredParameterReader(_context, _actions, _action).readCString(index, value);
}

ComponentResult WiredParameters::readMatrix(uint index, QuickTime::Matrix &value) {
	return WiredParameterReader(_context, _actions, _action).readMatrix(index, value, nullptr);
}

ComponentResult WiredParameters::readGraphicsMode(uint index, GraphicsMode &value) {
	return WiredParameterReader(_context, _actions, _action).readGraphicsMode(index, value, nullptr);
}

ComponentResult WiredParameters::readRegion(uint index, QuickTime::Region &value) {
	return WiredParameterReader(_context, _actions, _action).readRegion(index, value);
}

ComponentResult WiredParameters::readBytes(uint index, Common::Array<byte> &value) {
	return WiredParameterReader(_context, _actions, _action).readBytes(index, value);
}

WiredAtom WiredParameters::parameterAtom(uint index) const {
	if (!_actions.container)
		return 0;

	// The parameters are the `parm` children of the action, counted from 1
	return _actions.container->findChild(_action, kTagParameter, index);
}

} // End of namespace QuickTimeModern
