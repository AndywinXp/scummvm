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

#include "common/config-manager.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/executable_journal.h"
#include "gk3/events/action_event.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor.h"
#include "gk3/interface/hide_cursor.h"
#include "gk3/interface/load_save_layer.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/game_saver.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_binary_writer.h"
#include "gk3/persist/persist_header.h"
#include "gk3/persist/persist_save_db.h"
#include "gk3/persist/persist_text_writer.h"
#include "gk3/persist/save_load_progress.h"
#include "gk3/resources/g_deflate_stream.h"
#include "gk3/resources/save_game_stream.h"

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
		Gk3Engine::sendEventToInterface(ActionEvent::create(1125));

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

		Gk3Engine::sendEventToInterface(ActionEvent::create(1126));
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

	if (Gk3Engine::hasApp() && g_engine->getApp()->getDebugMgr()->getFlag(7))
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

} // End of namespace Gk3
