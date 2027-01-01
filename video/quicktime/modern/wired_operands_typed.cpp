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

#include <math.h>

#include "common/util.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/wired_operands.h"
#include "video/quicktime/modern/wired_params.h"

namespace QuickTimeModern {

namespace {

using QuickTime::ComponentResult;

enum TypedOperand {
	kOperandSin = 8192,
	kOperandCos = 8193,
	kOperandTan = 8194,
	kOperandArcTan = 8195,
	kOperandArcTan2 = 8196,
	kOperandDegreesToRadians = 8197,
	kOperandRadiansToDegrees = 8198,
	kOperandSquareRoot = 8199,
	kOperandExponent = 8200,
	kOperandLog = 8201,
	kOperandStringLength = 10240,
	kOperandStringCompare = 10241,
	kOperandSubString = 10242,
	kOperandStringConcat = 10243
};

// The length of the text that a string parameter holds: its bytes, without the 0 that ends it
uint32 textLength(const Common::Array<byte> &text) {
	uint32 length = text.size();
	if (length && !text[length - 1])
		length--;

	return length;
}

Common::String textOf(const Common::Array<byte> &text, uint32 start, uint32 length) {
	// The text ends at the first 0 inside it
	uint32 size = 0;
	while (size < length && text[start + size])
		size++;

	return size ? Common::String((const char *)text.data() + start, size) : Common::String();
}

byte lowerCase(byte character) {
	return character >= 'A' && character <= 'Z' ? (byte)(character - 'A' + 'a') : character;
}

// The text is the value, and the number that it makes is the value too: what a movie asked for decides which one is used
void setText(WiredValue &value, const Common::String &text) {
	value.isText = true;
	value.text = text;
	value.number = wiredTextToNumber(text);
}

// The provider of the arithmetic and of the strings
class TypedOperands : public WiredOperandProvider {
public:
	ComponentResult evaluate(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) override {
		if (operand >= kOperandSin && operand <= kOperandLog)
			return evaluateMath(context, operand, actions, valueAtom, value);

		return evaluateString(context, operand, actions, valueAtom, value);
	}

private:
	// The numbers are worked out in double precision, and the answer is rounded to a float
	ComponentResult evaluateMath(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameters parameters(context, actions, valueAtom);
		float x = 0.0f;
		float y = 0.0f;

		ComponentResult result = parameters.readFloat(1, x);
		if (result != QuickTime::kNoErr)
			return result;

		switch (operand) {
		case kOperandSin:
			value.number = (float)sin((double)x);
			break;
		case kOperandCos:
			value.number = (float)cos((double)x);
			break;
		case kOperandTan:
			value.number = (float)tan((double)x);
			break;
		case kOperandArcTan:
			value.number = (float)atan2((double)x, 1.0);
			break;
		case kOperandArcTan2:
			result = parameters.readFloat(2, y);
			if (result == QuickTime::kNoErr)
				value.number = (float)atan2((double)x, (double)y);

			break;
		case kOperandDegreesToRadians:
			// The constants are the ones of the original: pi as a float, and 1 / 180
			value.number = (float)((double)x * (double)3.14159274f * 0.005555555555555556);
			break;
		case kOperandRadiansToDegrees:
			// 1 / pi is not rounded to the nearest number there
			value.number = (float)((double)x * 180.0 * 0.31830988618378997);
			break;
		case kOperandSquareRoot:
			value.number = (float)sqrt((double)x);
			break;
		case kOperandExponent:
			value.number = (float)exp((double)x);
			break;
		default:
			value.number = (float)log((double)x);
			break;
		}

		return result;
	}

	ComponentResult evaluateString(WiredContext &context, int32 operand, const WiredActionList &actions, WiredAtom valueAtom, WiredValue &value) {
		WiredParameterReader reader(context, actions, valueAtom);

		switch (operand) {
		case kOperandStringLength: {
			Common::Array<byte> text;
			ComponentResult result = reader.readCStringBytes(1, text);
			if (result != QuickTime::kNoErr)
				return result;

			value.number = (float)(int32)textLength(text);
			return QuickTime::kNoErr;
		}

		case kOperandStringCompare:
			return compare(reader, value);

		case kOperandSubString:
			return subString(reader, value);

		case kOperandStringConcat:
			return concatenate(reader, value);

		default:
			return QuickTime::kNoErr;
		}
	}

	// 1 when two strings are the same, with the case and the accents mattering or not as the movie says
	ComponentResult compare(WiredParameterReader &reader, WiredValue &value) {
		Common::Array<byte> first;
		Common::Array<byte> second;
		byte caseSensitive = 0;
		byte diacriticSensitive = 0;
		WiredNumberRules none;

		ComponentResult result = reader.readCStringBytes(1, first);
		if (result == QuickTime::kNoErr)
			result = reader.readCStringBytes(2, second);

		if (result == QuickTime::kNoErr)
			result = reader.readByte(3, caseSensitive, &none);

		if (result == QuickTime::kNoErr)
			result = reader.readByte(4, diacriticSensitive, &none);

		if (result != QuickTime::kNoErr)
			return result;

		const uint32 length = textLength(first);
		bool same = false;

		// Strings that are not as long as each other are different, and a string is at most 255 characters
		if (length == textLength(second) && length < 256) {
			same = true;
			for (uint32 i = 0; i < length && same; i++)
				same = caseSensitive ? first[i] == second[i] : lowerCase(first[i]) == lowerCase(second[i]);
		}

		value.number = same ? 1.0f : 0.0f;
		return QuickTime::kNoErr;
	}

	// The text from a place on, as long as asked
	ComponentResult subString(WiredParameterReader &reader, WiredValue &value) {
		Common::Array<byte> text;
		int32 offset = 0;
		int32 length = 0;
		WiredNumberRules none;

		ComponentResult result = reader.readCStringBytes(1, text);
		if (result == QuickTime::kNoErr)
			result = reader.readLong(2, offset, &none);

		if (result == QuickTime::kNoErr)
			result = reader.readLong(3, length, &none);

		if (result != QuickTime::kNoErr)
			return result;

		const int32 size = (int32)textLength(text);
		Common::String part;
		if (length && offset <= size) {
			// A start or a length before the text has no meaning
			if (offset < 0 || length < 0)
				return kParamErr;

			if (length + offset > size)
				length = size - offset;

			part = textOf(text, (uint32)offset, (uint32)length);
		}

		setText(value, part);
		return QuickTime::kNoErr;
	}

	// The first string, then the second
	ComponentResult concatenate(WiredParameterReader &reader, WiredValue &value) {
		Common::Array<byte> first;
		Common::Array<byte> second;

		ComponentResult result = reader.readCStringBytes(1, first);
		if (result == QuickTime::kNoErr)
			result = reader.readCStringBytes(2, second);

		if (result != QuickTime::kNoErr)
			return result;

		// The first string loses the 0 that ends it
		Common::String joined = textOf(first, 0, textLength(first));
		joined += textOf(second, 0, textLength(second));
		setText(value, joined);
		return QuickTime::kNoErr;
	}
};

} // End of anonymous namespace

float wiredTextToNumber(const Common::String &text) {
	return (float)atof(text.c_str());
}

void registerWiredTypedOperands(WiredEngine &engine) {
	TypedOperands *operands = new TypedOperands();
	engine.adoptOperandProvider(operands);
	engine.registerOperands(kOperandSin, kOperandLog, operands);
	engine.registerOperands(kOperandStringLength, kOperandStringConcat, operands);
}

} // End of namespace QuickTimeModern
