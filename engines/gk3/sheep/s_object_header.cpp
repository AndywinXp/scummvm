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
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/sheep/s_loader.h"
#include "gk3/sheep/s_object_header.h"
#include "gk3/sheep/z_reporter.h"

namespace Gk3 {

SObjectHeader::SObjectHeader() : _version((uint32)kSupportedVersionMinor | ((uint32)kSupportedVersionMajor << 16)), _checksum(0xFFFFFFFF), _text("Gabriel Knight 3 Sheep File\nCopyright 1998 Sierra Studios. All rights reserved.") {
	TimeDate now;

	g_system->getTimeAndDate(now);
	_compiled.year = (uint16)(now.tm_year + 1900);
	_compiled.month = (uint16)(now.tm_mon + 1);
	_compiled.dayOfWeek = (uint16)now.tm_wday;
	_compiled.day = (uint16)now.tm_mday;
	_compiled.hour = (uint16)now.tm_hour;
	_compiled.minute = (uint16)now.tm_min;
	_compiled.second = (uint16)now.tm_sec;
	_compiled.milliseconds = 0;
}

SObjectHeader::SObjectHeader(const byte *data, int32 size) : _version(0), _checksum(0) {
	_compiled.year = 0;
	_compiled.month = 0;
	_compiled.dayOfWeek = 0;
	_compiled.day = 0;
	_compiled.hour = 0;
	_compiled.minute = 0;
	_compiled.second = 0;
	_compiled.milliseconds = 0;

	if (size < 25) {
		warning("SObjectHeader::SObjectHeader(): header of %d bytes is too small", size);
		return;
	}

	_version = READ_LE_UINT32(data);
	_checksum = READ_LE_UINT32(data + 4);
	_compiled.year = READ_LE_UINT16(data + 8);
	_compiled.month = READ_LE_UINT16(data + 10);
	_compiled.dayOfWeek = READ_LE_UINT16(data + 12);
	_compiled.day = READ_LE_UINT16(data + 14);
	_compiled.hour = READ_LE_UINT16(data + 16);
	_compiled.minute = READ_LE_UINT16(data + 18);
	_compiled.second = READ_LE_UINT16(data + 20);
	_compiled.milliseconds = READ_LE_UINT16(data + 22);

	uint32 length = 0;

	while (length < (uint32)(size - 24) && data[24 + length] != 0)
		length++;

	_text = Common::String((const char *)(data + 24), length);
}

uint32 SObjectHeader::getSupportedVersion() {
	return (uint32)kSupportedVersionMinor | ((uint32)kSupportedVersionMajor << 16);
}

bool SObjectHeader::checkVersion(SLoadContext *context) const {
	uint32 supported = getSupportedVersion();

	if (_version == supported)
		return true;

	SMessage *message = context->getMessage()->applyManipulator(SMessage::kManipulatorBegin);

	message->setSeverity(SMessage::kSeverityError);
	message->appendText("file version of v");
	message->appendUShort((uint16)(_version >> 16));
	message->appendText(".");
	message->appendUShort((uint16)_version);
	message->appendText(" not supported by GK3 virtual machine ");
	message->appendText("v");
	message->appendUShort((uint16)(supported >> 16));
	message->appendText(".");
	message->appendUShort((uint16)supported);
	context->getReporter()->report(message);
	return false;
}

void SObjectHeader::write(Common::WriteStream *stream) const {
	stream->writeUint32LE(_version);
	stream->writeUint32LE(_checksum);
	stream->writeUint16LE(_compiled.year);
	stream->writeUint16LE(_compiled.month);
	stream->writeUint16LE(_compiled.dayOfWeek);
	stream->writeUint16LE(_compiled.day);
	stream->writeUint16LE(_compiled.hour);
	stream->writeUint16LE(_compiled.minute);
	stream->writeUint16LE(_compiled.second);
	stream->writeUint16LE(_compiled.milliseconds);
	stream->write(_text.c_str(), _text.size() + 1);
}

int32 SObjectHeader::getSize() const {
	return (int32)_text.size() + 25;
}

} // End of namespace Gk3
