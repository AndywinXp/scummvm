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

#include "common/array.h"
#include "common/config-manager.h"
#include "common/endian.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/executable_journal.h"
#include "gk3/dev/report_mgr.h"
#include "gk3/dev/report_stream.h"
#include "gk3/events/interface_event.h"
#include "gk3/events/screen_size_changed_event.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/load_save_layer.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/game_loader.h"
#include "gk3/persist/game_saver.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_binary_reader.h"
#include "gk3/persist/persist_binary_writer.h"
#include "gk3/persist/persist_header.h"
#include "gk3/persist/persist_load_db.h"
#include "gk3/persist/persist_save_db.h"
#include "gk3/persist/persist_text_reader.h"
#include "gk3/persist/persist_text_writer.h"
#include "gk3/persist/save_load_progress.h"
#include "gk3/resources/g_deflate_stream.h"
#include "gk3/resources/g_inflate_stream.h"
#include "gk3/resources/g_stream.h"
#include "gk3/resources/save_game_stream.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

GameSaver::GameSaver() {
}

GameSaver::~GameSaver() {
}

Common::String GameSaver::makeSaveFilePath(const Common::String &name) {
	Common::String path = name;
	if (path.empty())
		return path;

	if (path.find('.') == Common::String::npos)
		path += ".gk3";

	if (path.findFirstOf("\\:") == Common::String::npos)
		path = ConfMan.getActiveDomainName() + "-" + path;

	return path;
}

bool GameSaver::saveGame(ExecutableJournal *journal, const char *fileName, const char *description, bool binary, int timeBlockOverride) {
	VerbChooser::closeCurrent();

	if (RCBarPopper::hasInstance())
		RCBarPopper::getInstance()->destroyRCBar();

	if (g_engine->getSuspendCount() <= 0) {
		g_engine->onPause();
		g_engine->onResume();
	}

	HideCursor hideCursor(true);
	InstanceRecord *hideRecord = ClassInfo::findByName("HideCursor")->findInstanceRecord(&hideCursor);
	if (hideRecord)
		hideRecord->kind = kInstanceKindTransient;

	WaitCursor waitCursor;
	bool success = true;
	int32 errorCode = kPersistUnknownError;
	Common::String path = makeSaveFilePath(fileName);
	SaveGameStream file;

	do {
		Gk3Engine::copyStringToBuffer(journal->name, path, 260);
		Gk3Engine::sendEventToInterface(InterfaceEvent::create(1125));

		{
			PersistHeader header;

			header.captureGameState();
			header.setUserDescription(description);

			if (timeBlockOverride)
				header.setTimeBlock(timeBlockOverride);

			journal->executableBuild = header.getExecutableBuild();
			journal->executableMode = header.getExecutableMode();

			for (int32 i = 0; i < 8; i++)
				journal->timestamp[i] = header.getTimestamp()[i];

			PersistSaveDb saveDb;
			GDeflateStream stream(&file);
			SaveLoadProgress progress(true);

			progress.reportSaveStageProgress(0, 0.0f);

			Common::ScopedPtr<Persist> writer;

			if (binary)
				writer.reset(new PersistBinaryWriter(&saveDb, &stream));
			else
				writer.reset(new PersistTextWriter(&saveDb, &stream));

			writer->setReporter(&progress);
			writeBody(&progress, writer.get(), &saveDb, &header, &stream, binary);

			if (writer->getStreamError() != -1) {
				success = false;
				errorCode = writer->getStreamError();
				break;
			}

			progress.reportSaveStageProgress(4, 0.0f);
			GPersistHeader::rewriteSaveHeader(writer.get(), &header, stream.getPosition(), 0);

			if (writer->getStreamError() != -1) {
				success = false;
				errorCode = writer->getStreamError();
				break;
			}

			progress.reportWarnings(fileName, binary);
			progress.reportSaveStageProgress(5, 0.0f);
			journal->warningsEncountered = progress.getWarningCount();
			g_system->delayMillis(250);
		}

		if (!file.commit(path)) {
			warning("GameSaver::saveGame(): cannot create '%s' (incoming request was '%s')", path.c_str(), fileName);
			success = false;
			errorCode = kPersistCannotCreate;
			break;
		}

		Gk3Engine::sendEventToInterface(InterfaceEvent::create(1126));
	} while (false);

	if (!success)
		LoadSaveLayer::showSaveLoadError(errorCode, true);

	journal->finalSuccess = success;
	return success;
}

void GameSaver::writeBody(SaveLoadReporter *reporter, Persist *persist, PersistSaveDb *saveDb, PersistHeader *header, GDeflateStream *stream, bool binary) {
	reporter->reportSaveStageProgress(1, 0.0f);
	saveDb->build(persist);
	reporter->reportSaveStageProgress(2, 0.0f);
	GPersistHeader::writeSaveHeader(persist, header);
	header->setDataOffset(stream->getPosition());

	if (persist->getStreamError() != -1)
		return;

	if (!binary) {
		Common::String delimiter = Common::String::format("\r\n\r\n[%s]\r\n\r\n", Gk3Engine::getPersistHeaderDelimiterName());

		stream->write(delimiter.c_str(), delimiter.size(), 1);
	}

	reporter->reportSaveStageProgress(3, 0.0f);

	bool compress = binary && header->isCompressedData();

	if (g_engine->getDebugManagerFlag(7))
		compress = false;

	if (compress && !stream->beginCompression()) {
		persist->setStreamError(kPersistWriteError);
		return;
	}

	saveDb->write(persist);

	if (persist->getStreamError() != -1)
		return;

	if (compress && !stream->endCompression())
		persist->setStreamError(kPersistWriteError);
}

GameLoader::GameLoader() {
}

GameLoader::~GameLoader() {
}

bool GameLoader::loadGame(ExecutableJournal *journal, const char *fileName) {
	VerbChooser::closeCurrent();

	if (RCBarPopper::hasInstance())
		RCBarPopper::getInstance()->destroyRCBar();

	if (g_engine->getSuspendCount() <= 0) {
		g_engine->onPause();
		g_engine->onResume();
	}

	Common::ScopedPtr<HideCursor> hideCursor(new HideCursor(true));

	ClassInfo::findByName("HideCursor")->registerHeapInstance(hideCursor.get(), kInstanceKindHeap);

	WaitCursor waitCursor;
	bool success = true;
	bool stateDestroyed = false;
	int32 errorCode = kPersistUnknownError;

	Gk3Engine::sendEventToInterface(InterfaceEvent::create(1127));

	do {
		Common::ScopedPtr<SaveLoadProgress> progress(new SaveLoadProgress(false));

		progress->reportLoadStageProgress(0, 0.0f);

		Common::String path = GameSaver::makeSaveFilePath(fileName);

		Gk3Engine::copyStringToBuffer(journal->name, path, 260);
		progress->reportLoadStageProgress(1, 0.0f);

		Common::InSaveFile *file = g_system->getSavefileManager()->openRawFile(path);
		if (!file) {
			success = false;
			errorCode = kPersistFileNotFound;
			break;
		}

		int32 size = file->size();
		if (size < GPersistHeader::getSaveFileMinimumSize()) {
			delete file;
			success = false;
			errorCode = kPersistUnrecognizedFormat;
			break;
		}

		Common::Array<byte> data(size);
		if (file->read(data.data(), size) != (uint32)size) {
			delete file;
			success = false;
			errorCode = kPersistReadError;
			break;
		}

		delete file;

		PersistLoadDb loadDb;
		GMemoryStream memoryStream((const char *)data.data(), size);
		GInflateStream stream(&memoryStream);
		bool binary = READ_LE_UINT32(data.data() + 4) == 0x65766153;
		Common::ScopedPtr<Persist> reader;

		if (binary)
			reader.reset(new PersistBinaryReader(&loadDb, &stream));
		else
			reader.reset(new PersistTextReader(&loadDb, &stream, nullptr));

		reader->setReporter(progress.get());
		progress->reportLoadStageProgress(2, 0.0f);

		PersistHeader header;

		header.persist(reader.get(), 1);

		if (reader->getStreamError() != -1) {
			success = false;
			errorCode = reader->getStreamError();
			break;
		}

		journal->executableBuild = header.getExecutableBuild();
		journal->executableMode = header.getExecutableMode();

		for (int32 i = 0; i < 8; i++)
			journal->timestamp[i] = header.getTimestamp()[i];

		if (!restoreCurrentDisc(header.getLastCd()))
			error("GameLoader::loadGame(): the disc of the saved game could not be restored");

		if (binary && header.isCompressedData() && !stream.beginDecompression()) {
			success = false;
			errorCode = kPersistWriteError;
			break;
		}

		bool interpolation = Generics::isInterpolationEnabled();

		stateDestroyed = true;
		g_engine->setStartupComplete(false);
		readBody(progress.get(), reader.get(), &loadDb);

		if (reader->getStreamError() != -1) {
			if (g_engine->getApp() && g_engine->getApp()->getGenerics())
				g_engine->getApp()->getGenerics()->setInterpolationEnabled(interpolation);
			else
				warning("GameLoader::loadGame(): the game state was not restored by the failed load");

			if (g_engine->getCurrentScene())
				g_engine->getCurrentScene()->applyConfiguredAspectRatio();

			success = false;
			errorCode = reader->getStreamError();
			break;
		}

		g_engine->setStartupComplete(true);

		if (g_engine->getScreenRect()->right - g_engine->getScreenRect()->left != header.getScreenWidth() || g_engine->getScreenRect()->bottom - g_engine->getScreenRect()->top != header.getScreenHeight())
			Gk3Engine::sendEventToInterface(ScreenSizeChangedEvent::create(header.getScreenWidth(), header.getScreenHeight()));

		progress->reportLoadStageProgress(6, 0.0f);
		g_engine->getApp()->getGenerics()->setInterpolationEnabled(interpolation);

		if (g_engine->getCurrentScene())
			g_engine->getCurrentScene()->applyConfiguredAspectRatio();

		Point mousePosition;

		g_engine->getMousePosition(&mousePosition);
		g_engine->onMouseMove(&mousePosition);
		g_engine->getApp()->getSheepEngine()->restartBackgroundSheep();
		progress->reportWarnings(fileName, binary);
		progress->reportLoadStageProgress(7, 0.0f);
		journal->warningsEncountered = progress->getWarningCount();
		Gk3Engine::sendEventToInterface(InterfaceEvent::create(1128));

		if (Gk3Engine::isDeveloperMode()) {
			ReportStream *dumpStream = g_engine->getApp()->getReportMgr()->getStream(7);
			uint32 savedContent = dumpStream->getContent();

			dumpStream->setContent(2);
			g_engine->getApp()->getGenerics()->dumpBuildInfo();
			g_engine->getApp()->getGenerics()->dumpDriverInfo();
			dumpStream->setContent(savedContent);
			g_system->delayMillis(250);
		}
	} while (false);

	if (!success) {
		LoadSaveLayer::showSaveLoadError(errorCode, false);

		if (stateDestroyed)
			error("GameLoader::loadGame(): the game state was destroyed by a failed load");
	}

	journal->finalSuccess = success;
	return success;
}

bool GameLoader::readBody(SaveLoadReporter *reporter, Persist *persist, PersistLoadDb *loadDb) {
	reporter->reportLoadStageProgress(3, 0.0f);
	g_engine->shutdown();
	reporter->reportLoadStageProgress(4, 0.0f);
	loadDb->readMaps(persist);

	if (persist->getStreamError() != -1)
		return false;

	reporter->reportLoadStageProgress(5, 0.0f);
	return loadDb->readObjects(persist);
}

bool GameLoader::restoreCurrentDisc(int disc) {
	g_engine->setCurrentDisc(disc, 0);
	return true;
}

} // End of namespace Gk3
