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

#include "common/memstream.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "graphics/surface.h"
#include "image/png.h"

#include "gk3/gk3.h"
#include "gk3/game/score_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_header.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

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

	composition.create(640, 480);
	composition.stretchBlit(g_engine->getSpriteObject(g_engine->getPrimarySprite()), nullptr, nullptr);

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
