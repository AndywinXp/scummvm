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

#include "gk3/gk3.h"
#include "gk3/persist/g_persist_header.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_binary_reader.h"
#include "gk3/persist/persist_text_reader.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const uint32 kSaveId = 0x65766153;
static const uint32 kSaveVersion = 4;
static const uint32 kHeaderSize = 232;

GPersistHeader::GPersistHeader(uint32 productId, uint32 productVersion, uint32 build, const char *copyright) : _productId(productId), _saveId(kSaveId), _saveVersion(kSaveVersion), _headerSize(kHeaderSize), _productVersion(productVersion), _executableBuild(build), _executableMode(Gk3Engine::getExecutableMode()), _sessionSerialId(0), _fileSize(0), _checksum(0) {
	_screenWidth = g_engine->getScreenRect()->right - g_engine->getScreenRect()->left;
	_screenHeight = g_engine->getScreenRect()->bottom - g_engine->getScreenRect()->top;

	for (int32 i = 0; i < 8; i++)
		_timestamp[i] = 0;

	for (int32 i = 0; i < 32; i++) {
		_machineName[i] = '\0';
		_userName[i] = '\0';
	}

	for (int32 i = 0; i < 100; i++)
		_copyrightText[i] = '\0';

	Gk3Engine::copyStringTruncating(_copyrightText, copyright, 100, -1);
}

GPersistHeader::~GPersistHeader() {
}

bool GPersistHeader::readFromStream(uint32 productId, GMemoryStream *memoryStream) {
	if (memoryStream->getSize() < getSaveFileMinimumSize())
		return false;

	int32 position = memoryStream->getPosition();
	uint32 marker = 0;

	memoryStream->seek(4, 0);
	memoryStream->read(&marker, 4, 1);
	memoryStream->seek(position, 0);

	if (READ_LE_UINT32(&marker) == kSaveId) {
		PersistBinaryReader reader(nullptr, memoryStream);

		persist(&reader, 0);

		if (reader.getStreamError() != -1)
			return false;
	} else {
		PersistTextReader reader(nullptr, memoryStream, Gk3Engine::getPersistHeaderDelimiterName());

		persist(&reader, 0);

		if (reader.getStreamError() != -1)
			return false;
	}

	return _productId == productId && _saveId == kSaveId;
}

bool GPersistHeader::persist(Persist *archive, int mode) {
	const uint32 defaultUnsigned = 0;
	const int32 defaultInt = 0;
	const int defaultMode = kExecutableModeProduction;
	bool textFormat = archive->isTextFormat();

	archive->enterState1("Header");
	Persist::persistFourCCValue(archive, "Product ID", &_productId, &defaultUnsigned);

	if (textFormat)
		Persist::persistFourCC(archive, "Save ID", &_saveId, &defaultUnsigned);
	else
		archive->persistBinaryDword("Save ID", &_saveId, &defaultUnsigned);

	if (_saveId != kSaveId) {
		archive->setStreamError(kPersistUnrecognizedFormat);
		return false;
	}

	if (textFormat)
		archive->persistTextValue("Save Version", &_saveVersion, &defaultUnsigned);
	else
		archive->persistBinaryDword("Save Version", &_saveVersion, &defaultUnsigned);

	if (textFormat)
		archive->persistTextValue("Save Header Size", &_headerSize, &defaultUnsigned);
	else
		archive->persistBinaryDword("Save Header Size", &_headerSize, &defaultUnsigned);

	if (_saveVersion != kSaveVersion || _headerSize != kHeaderSize) {
		if (!textFormat) {
			archive->setStreamError(kPersistClientVersion);
			return false;
		}

		if ((byte)mode)
			archive->reportLoadError(5, "Save header version of %d and size of %d out of date (expecting %d and %d), chaos may ensue", _saveVersion, _headerSize, kSaveVersion, kHeaderSize);
	}

	if (textFormat)
		archive->persistTextValue("Product Version", &_productVersion, &defaultUnsigned);
	else
		archive->persistBinaryDword("Product Version", &_productVersion, &defaultUnsigned);

	if (textFormat)
		archive->persistTextValue("Executable Build", &_executableBuild, &defaultUnsigned);
	else
		archive->persistBinaryDword("Executable Build", &_executableBuild, &defaultUnsigned);

	archive->persistExecutableMode("Executable Mode", &_executableMode, &defaultMode);

	if (_executableMode != Gk3Engine::getExecutableMode()) {
		archive->setStreamError(kPersistCoreVersion);
		return false;
	}

	if (textFormat)
		archive->persistTextValue("Screen Width", &_screenWidth, &defaultInt);
	else
		archive->persistBinaryInt("Screen Width", &_screenWidth, &defaultInt);

	if (textFormat)
		archive->persistTextValue("Screen Height", &_screenHeight, &defaultInt);
	else
		archive->persistBinaryInt("Screen Height", &_screenHeight, &defaultInt);

	if (textFormat)
		archive->persistTextValue("Session Serial ID", &_sessionSerialId, &defaultUnsigned);
	else
		archive->persistBinaryDword("Session Serial ID", &_sessionSerialId, &defaultUnsigned);

	if (!textFormat) {
		archive->persistBinaryDword("File Size", &_fileSize, &defaultUnsigned);
		Persist::persistHexValue(archive, "Checksum", &_checksum, &defaultUnsigned);
	}

	Persist::persistSystemTime(archive, "Timestamp", _timestamp);

	if (textFormat)
		archive->persistCharBuffer("Windows Machine Name", _machineName, 32, false);
	else
		archive->persistBinary("Windows Machine Name", _machineName, 32);

	if (textFormat)
		archive->persistCharBuffer("Windows User Name", _userName, 32, false);
	else
		archive->persistBinary("Windows User Name", _userName, 32);

	if (textFormat)
		archive->persistCharBuffer("Copyright Text", _copyrightText, 100, false);
	else
		archive->persistBinary("Copyright Text", _copyrightText, 100);

	archive->leaveState1();

	return true;
}

int32 GPersistHeader::getSaveFileMinimumSize() {
	return 20;
}

bool GPersistHeader::writeSaveHeader(Persist *archive, GPersistHeader *header) {
	TimeDate now;

	header->_sessionSerialId = g_engine->nextPersistSessionSerial();
	g_system->getTimeAndDate(now);
	header->_timestamp[0] = now.tm_year + 1900;
	header->_timestamp[1] = now.tm_mon + 1;
	header->_timestamp[2] = now.tm_wday;
	header->_timestamp[3] = now.tm_mday;
	header->_timestamp[4] = now.tm_hour;
	header->_timestamp[5] = now.tm_min;
	header->_timestamp[6] = now.tm_sec;
	header->_timestamp[7] = 0;

	return header->persist(archive, 1);
}

bool GPersistHeader::rewriteSaveHeader(Persist *archive, GPersistHeader *header, uint32 fileSize, uint32 checksum) {
	if (archive->isTextFormat())
		return true;

	header->_fileSize = fileSize;
	header->_checksum = checksum;
	archive->rewind();

	return header->persist(archive, 1);
}

} // End of namespace Gk3
