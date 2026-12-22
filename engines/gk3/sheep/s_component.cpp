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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/sheep/s_component.h"
#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

int32 SComponent::getRecordSize(int32 index) const {
	int32 end;

	if (index == getDataCount() - 1)
		end = getDataSize();
	else
		end = getEntryOffset(index + 1);

	return end - getEntryOffset(index);
}

bool SComponent::validate(SLoadContext *context, const char *name) const {
	if (getExtraOffset() < 0 || getDataOffset() < 0 || getDataSize() < 0 || getDataCount() < 0) {
		SMessage *message = context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

		message->setSeverity(SMessage::kSeverityFatal);
		message->appendText("corrupt/invalid data in header for component '");
		message->appendText(name);
		message->appendText("'");
		context->getReporter()->report(message);
		return false;
	}

	return true;
}

bool SComponent::nameEqualsBinary(const byte *other) const {
	return memcmp(_data, other, 12) == 0;
}

bool SComponent::nameEquals(const char *text) const {
	return strncmp((const char *)_data, text, 12) == 0;
}

void SComponent::getName(char *buffer) const {
	memcpy(buffer, _data, 12);
	buffer[12] = 0;
}

void SComponent::setName(byte *tag, const char *name) {
	uint32 length = strlen(name);

	if (length > 12) {
		warning("SComponent::setName(): name '%s' is longer than 12 characters", name);
		length = 12;
	}

	memcpy(tag, name, length);

	if (length < 12)
		memset(tag + length, 0, 12 - length);
}

void SComponent::writeName(const byte *tag, Common::WriteStream *stream) {
	stream->write(tag, 12);
}

bool SComponent::nameMatches(const byte *record, const char *text, uint32 length) {
	if (length == 0xFFFFFFFF)
		length = strlen(text);

	if ((uint32)(int32)(int16)READ_LE_UINT16(record) == length)
		return scumm_strnicmp((const char *)record + 2, text, length) == 0;

	return false;
}

int32 SComponent::getFunctionRecordCodeOffset(const byte *record) {
	int16 nameLength = (int16)READ_LE_UINT16(record);
	int32 nameBytes = 0;

	if (nameLength != 0)
		nameBytes = nameLength + 1;

	byte paramCount = record[nameBytes + 3];
	return READ_LE_INT32(record + nameBytes + 4 + paramCount);
}

void SComponent::getVariable(int32 index, int32 *type, int32 *value) const {
	const byte *record = getRecord(index);
	int16 nameLength = (int16)READ_LE_UINT16(record);
	int32 nameBytes = 0;

	if (nameLength != 0)
		nameBytes = nameLength + 1;

	*type = READ_LE_INT32(record + nameBytes + 2);
	*value = READ_LE_INT32(record + nameBytes + 6);
}

const char *SComponent::getVariableName(int32 index) const {
	const byte *record = getRecord(index);

	if (READ_LE_UINT16(record) != 0)
		return (const char *)(record + 2);

	return nullptr;
}

int32 SComponent::getFunctionCodeOffset(int32 index) const {
	return getFunctionRecordCodeOffset(getRecord(index));
}

int32 SComponent::getFunctionLength(int32 index, int32 codeSize) const {
	if (index == getDataCount() - 1)
		return codeSize - getFunctionCodeOffset(index);

	return getFunctionCodeOffset(index + 1) - getFunctionCodeOffset(index);
}

int32 SComponent::getFunctionLength(int32 index, const SComponent &code) const {
	return getFunctionLength(index, code.getDataSize());
}

int32 SComponent::findFunction(const char *name, uint32 length) const {
	if (length == 0xFFFFFFFF)
		length = strlen(name);

	int32 count = getDataCount();

	for (int32 i = 0; i < count; i++) {
		if (nameMatches(getRecord(i), name, length))
			return i;
	}

	return -1;
}

const byte *SComponent::getFunctionAtOffset(int32 codeOffset) const {
	int32 count = getDataCount();
	int32 index = 0;

	if (count <= 0) {
		warning("SComponent::getFunctionAtOffset(): the component has no functions");
		return nullptr;
	}

	if (count != 1) {
		int32 next = 1;

		while (next < count && codeOffset >= getFunctionCodeOffset(next))
			next++;

		index = next - 1;
	}

	return getRecord(index);
}

int32 SComponent::getLineForOffset(int32 codeOffset) const {
	int32 result = -1;
	int32 count = getDataCount();

	for (int32 i = 0; i < count; i++) {
		const byte *record = getRecord(i);

		if (READ_LE_INT32(record) == 0) {
			if (codeOffset < READ_LE_INT32(record + 4))
				return result;

			result = READ_LE_INT32(record + 8);
		}
	}

	return result;
}

} // End of namespace Gk3
