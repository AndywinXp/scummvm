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
#include "common/memstream.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "graphics/surface.h"
#include "image/png.h"

#include "gk3/gk3.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/persist/g_persist_header.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_binary_reader.h"
#include "gk3/persist/persist_header.h"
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

const char PersistHeader::kCopyrightText[] = "Copyright \xA9 1999 Sierra Studios. All rights reserved.";

PersistHeader::PersistHeader() : GPersistHeader(0x21334B47, 0x10000, Gk3Engine::getExecutableBuildNumber(), kCopyrightText), _gk3SaveVersion(1), _compressedData(true), _dataOffset(0), _location(0), _timeBlock(0), _score(0), _maxScore(0), _lastCd(0) {
	_thumbnail = new GSprite("PersistHeader");
	_thumbnail->create(160, 120);
}

PersistHeader::~PersistHeader() {
	delete _thumbnail;
}

void PersistHeader::captureGameState() {
	if (Gk3Engine::hasStageMgr()) {
		_location = g_engine->getApp()->getStageMgr()->getCurrentLocation();
		_timeBlock = g_engine->getApp()->getStageMgr()->getCurrentTime();
	}

	if (Gk3Engine::hasFlagMgr())
		_lastCd = g_engine->getCurrentDisc();

	if (Gk3Engine::hasScoreMgr()) {
		_score = g_engine->getApp()->getScoreMgr()->getGameScore();
		_maxScore = g_engine->getApp()->getScoreMgr()->getMaxGameScore();
	}

	GSprite composition("CompositionBuffer");
	GAutoSprite capture;

	composition.create(640, 480);
	composition.stretchBlit(g_engine->getSpriteObject(g_engine->acquireScreenCapture(&capture, false)), nullptr, nullptr);
	capture.release();

	uint16 *thumbnailBits = (uint16 *)_thumbnail->lockBits();
	uint16 *compositionBits = (uint16 *)composition.lockBits();
	int32 width = composition.getSurface()->getWidth();
	int32 height = composition.getSurface()->getHeight();
	Point halfSize(width / 2, height / 2);
	Point fullSize(width, height);
	Point quarterSize(halfSize.x / 2, halfSize.y / 2);

	Gk3Engine::halveImage16(compositionBits, &halfSize, composition.getSurface()->getPitch(), compositionBits, &fullSize, composition.getSurface()->getPitch(), 0);
	Gk3Engine::halveImage16(thumbnailBits, &quarterSize, _thumbnail->getSurface()->getPitch(), compositionBits, &halfSize, composition.getSurface()->getPitch(), 0);
	composition.unlockBits();
	_thumbnail->unlockBits();
}

bool PersistHeader::loadFromFile(const char *fileName) {
	Common::InSaveFile *file = g_system->getSavefileManager()->openRawFile(fileName);
	if (!file)
		return false;

	int32 size = file->size();
	Common::Array<byte> data(size);
	if (size > 0 && file->read(data.data(), size) != (uint32)size) {
		delete file;
		return false;
	}

	delete file;

	GMemoryStream stream((const char *)data.data(), size);
	return readFromStream(0x21334B47, &stream);
}

bool PersistHeader::persist(Persist *archive, int mode) {
	const uint32 defaultUnsigned = 0;
	const bool defaultFalse = false;
	const int defaultLocation = 0;
	const int defaultTimeBlock = 0;

	if (!GPersistHeader::persist(archive, mode))
		return false;

	archive->enterState2("PersistHeader");
	archive->enterState3(0);
	Persist::persistValue(archive, "GK3 Save Version", &_gk3SaveVersion, &defaultUnsigned);
	if (_gk3SaveVersion == 1) {
		if (!archive->isTextFormat()) {
			Persist::persistBool(archive, "Compressed Data", &_compressedData, &defaultFalse);
			Persist::persistValue(archive, "Data Offset", &_dataOffset, &defaultUnsigned);
		}
	} else if (!archive->isTextFormat()) {
		archive->setStreamError(kPersistClientVersion);
		return false;
	}

	Persist::persistString(archive, "User Description", &_userDescription);
	archive->persistLocationName("Location", &_location, &defaultLocation);
	archive->persistTimeBlockText("TimeBlock", &_timeBlock, &defaultTimeBlock);
	Persist::persistValue(archive, "Score", &_score);
	Persist::persistValue(archive, "Max Score", &_maxScore);
	Persist::persistValue(archive, "Last CD", &_lastCd);

	Common::Array<byte> blob;

	if (archive->isSaving()) {
		Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);
		Graphics::Surface surface;

		surface.init(_thumbnail->getSurface()->getWidth(), _thumbnail->getSurface()->getHeight(), _thumbnail->getSurface()->getPitch(), _thumbnail->lockBits(), Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0));
		Image::writePNG(out, surface);
		_thumbnail->unlockBits();
		blob.resize(out.size());

		if (out.size() > 0)
			memcpy(blob.data(), out.getData(), out.size());

		Persist::persistBlob(archive, "Thumbnail", &blob);
	} else {
		const byte pngSignature[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };

		Persist::persistBlob(archive, "Thumbnail", &blob);
		if (blob.size() >= 8 && memcmp(blob.data(), pngSignature, 8) == 0) {
			Common::MemoryReadStream in(blob.data(), blob.size());
			Image::PNGDecoder decoder;

			if (decoder.loadStream(in)) {
				Graphics::Surface *converted = decoder.getSurface()->convertTo(Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0));
				uint16 *bits = (uint16 *)_thumbnail->lockBits();
				int32 rows = MIN<int32>(converted->h, _thumbnail->getSurface()->getHeight());
				int32 rowBytes = MIN<int32>(converted->w, _thumbnail->getSurface()->getWidth()) * 2;

				for (int32 y = 0; y < rows; y++)
					memcpy((byte *)bits + y * _thumbnail->getSurface()->getPitch(), converted->getBasePtr(0, y), rowBytes);

				_thumbnail->unlockBits();
				converted->free();
				delete converted;
			} else {
				warning("PersistHeader::persist(): the thumbnail of the save file cannot be decoded");
				_thumbnail->fillRect(0, nullptr, nullptr);
			}
		} else {
			_thumbnail->fillRect(0, nullptr, nullptr);
		}
	}

	archive->leaveState3();
	archive->leaveState2();
	return true;
}

} // End of namespace Gk3
