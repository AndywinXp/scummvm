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
#include "common/endian.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "graphics/surface.h"
#include "image/tga.h"

#include "zerocomico/anim_set.h"
#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/interface.h"
#include "zerocomico/jfx_stream.h"
#include "zerocomico/lucifer.h"
#include "zerocomico/savegame.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

static const int kMainplaceCount = 6;
static const char *const kMainplaceNames[kMainplaceCount + 1] = { "Mp0", "Mp1", "Mp2", "Mp3", "Mp4", "Mp5", nullptr };
static const char *const kMainplaceTitles[kMainplaceCount] = {
	"Intro",
	"Tre uomini e un' astronave",
	"L' isola dei Bulgari",
	"Chiedimi se sono un pirata",
	"Tel chi l' alienun",
	"La piramide di Pdor..."
};

static const float kPausedTimeScale = 0.0f;
static const float kRunningTimeScale = 70.0f;
static const int kStatusMessageFrames = 140;
static const uint32 kMaxSaveTextSize = 64 * 1024 * 1024;
static const int32 kMaxEntityTableSize = 1 << 20;
static const uint32 kJfxHeaderSize = 12;
static const uint32 kTgaHeaderSize = 18;
static const int kTgaDescriptorTopLeft = 0x20;
static const int kLayerKindPixmap = 3;
static const int kLayerLookupPixmap = 9;
static const int kStateOperating = 29;
static const int16 kThumbnailWidth = 160;
static const int16 kThumbnailHeight = 120;
static const int kMatrixMode = 3;
static const int kFogProperty = 5;
static const int kLoopingAnimStatus = 4;

static const int kEntityKindCamera = 1;
static const int kEntityKindLight = 2;
static const int kEntityKindTarget = 4;

static const int kNttFlagMesh = 2;
static const int kNttFlagOverlay = 4;
static const int kNttFlagBody = 0x10;
static const int kNttFlagShown = 0x20;
static const int kCameraFlagQuery = 327680;

static const int kStateStanding = 2;
static const int kStateWalking = 10;
static const int kStateRunning = 11;
static const int kStatePathWalking = 88;

static bool isFiniteNumber(float value) {
	return value == value && value - value == 0.0f;
}

static void setStatusMessage(ZeroComicoEngine *game, const char *text) {
	Common::strlcpy(game->_statusMessage, text, sizeof(game->_statusMessage));
	game->_statusMessageFrames = kStatusMessageFrames;
}

static bool readSaveText(const char *fileName, Common::Array<byte> &text, uint32 *length) {
	Common::InSaveFile *file = g_system->getSavefileManager()->openForLoading(fileName);
	if (!file) {
		return false;
	}

	uint32 fileSize = (uint32)file->size();
	Common::Array<byte> raw;

	raw.resize(fileSize);

	if (fileSize && file->read(raw.data(), fileSize) != fileSize) {
		warning("readSaveText(): short read on '%s'", fileName);
		delete file;

		return false;
	}

	delete file;

	if (fileSize >= kJfxHeaderSize && memcmp(raw.data(), "JFX1", 4) == 0) {
		uint32 textSize = READ_LE_UINT32(raw.data() + 4);
		if (textSize > kMaxSaveTextSize) {
			warning("readSaveText(): '%s' announces %u bytes of text", fileName, textSize);

			return false;
		}

		text.resize(textSize + 1);

		JfxStream *decoder = new JfxStream();

		decoder->decode(raw.data() + kJfxHeaderSize, fileSize - kJfxHeaderSize, text.data(), textSize);
		delete decoder;
		text[textSize] = 0;
		*length = textSize;
		return true;
	}

	text.resize(fileSize + 1);

	if (fileSize) {
		memcpy(text.data(), raw.data(), fileSize);
	}

	text[fileSize] = 0;
	*length = fileSize;
	return true;
}

static bool readHeaderToken(TextStream *stream, char *destination) {
	int32 result = stream->getToken(destination);
	if (result < 0) {
		warning("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

static void copyHeaderField(char *destination, size_t size, const char *source, const char *fieldName) {
	if (strlen(source) >= size) {
		warning("SaveGame::readHeader(): the %s field of the save is longer than %u characters", fieldName, (uint32)(size - 1));
	}

	Common::strlcpy(destination, source, size);
}

static void refreshCharacterPositions(World *world) {
	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *character = static_cast<Character *>(node);
		if (character->_animSet && character->_entity) {
			Vec3 position;

			character->_entity->getVector(&position, 0);
			character->_position = position;
			character->_snapshotPosition = position;
			character->_lastGoodPosition = position;
			character->_tickStartPosition = position;
		}
	}
}

static Entity *findTableEntity(Entity **table, int32 count, int32 index) {
	if (!table || index < 0 || index >= count) {
		warning("SaveGame::load(): entity index %d is not in the entity table", index);

		return nullptr;
	}

	return table[index];
}

static void loadAndEnterRoom(ZeroComicoEngine *game, const char *fileName) {
	World *world = &game->_world;

	game->_saveGame->load(fileName, 0);

	if (!world->_mainCharacter || !world->_mainCharacter->_room) {
		warning("SaveManager::update(): the loaded game has no room for the main character");

		return;
	}

	world->_mainCharacter->setPlace(world->_mainCharacter->_room);
	world->enterRoom(world->_mainCharacter->_room, 0);
}

SaveHeader::SaveHeader() : _valid(0) {
	_mainPlace[0] = 0;
	_image[0] = 0;
	_date[0] = 0;
}

SaveGame::SaveGame(ZeroComicoEngine *owner) : _saveStream(nullptr), _ownContext(nullptr), _engine(owner) {
}

SaveGame::~SaveGame() {
	delete _saveStream;
	_saveStream = nullptr;
	delete _ownContext;
	_ownContext = nullptr;
}

Common::String SaveGame::makeFileName(const Common::String &target, const Common::String &name) {
	return target + "-" + name;
}

Common::String SaveGame::slotName(int slot) {
	return Common::String::format("Save%02d.sav", slot);
}

Common::String SaveGame::snapshotName(int slot) {
	return Common::String::format("SaveSnap%02d.tga", slot);
}

Graphics::Surface *SaveGame::loadSnapshotThumbnail(const Common::String &fileName) {
	Common::InSaveFile *file = g_system->getSavefileManager()->openForLoading(fileName);
	if (!file) {
		return nullptr;
	}

	Image::TGADecoder decoder;
	bool loaded = decoder.loadStream(*file);

	delete file;

	if (!loaded || !decoder.getSurface()) {
		return nullptr;
	}

	Graphics::Surface *converted = decoder.getSurface()->convertTo(Graphics::PixelFormat::createFormatRGBA32());
	Graphics::Surface *thumbnail = converted->scale(kThumbnailWidth, kThumbnailHeight, true);

	converted->free();
	delete converted;

	return thumbnail;
}

TextStreamContext *SaveGame::getTextContext() {
	if (_engine) {
		return _engine->_textContext;
	}

	if (!_ownContext) {
		_ownContext = new TextStreamContext(nullptr);
	}

	return _ownContext;
}

bool SaveGame::readToken(TextStream *stream, char *destination) {
	int32 result = stream->getToken(destination);
	if (result < 0) {
		_engine->_debugLog->logError("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

int SaveGame::openForWrite() {
	delete _saveStream;
	_saveStream = new Common::MemoryWriteStreamDynamic(DisposeAfterUse::YES);
	return 1;
}

int SaveGame::writeToken(const char *token) {
	_saveStream->writeString(token);
	return writeSpace();
}

int SaveGame::writeNewline() {
	_saveStream->writeByte('\n');
	return 1;
}

int SaveGame::writeSpace() {
	_saveStream->writeByte(' ');
	return 1;
}

int SaveGame::writeInts(const int32 *values, int count) {
	for (int i = 0; i < count; ++i) {
		_saveStream->writeString(Common::String::format("%d ", values[i]));
	}

	return count;
}

int SaveGame::writeFloats(const float *values, int count) {
	for (int i = 0; i < count; ++i) {
		float value = values[i];
		if (!isFiniteNumber(value)) {
			warning("SaveGame::writeFloats(): value %d is not a finite number", i);
			value = 0.0f;
		}

		_saveStream->writeString(Common::String::format("%f ", (double)value));
	}

	return count;
}

int SaveGame::writeThreads(ScriptInstruction **table, int tableFlag) {
	int result = 0;

	for (int i = 0; i < ScriptEngine::kMaxThreads; ++i) {
		ScriptInstruction *instr = table[i];
		if (instr) {
			ScriptCode *script = instr->_script;
			if (!script) {
				warning("SaveGame::writeThreads(): thread %d has no script", i);
			} else {
				int32 index = 0;
				ScriptInstruction *cursor = script->_first;
				while (cursor && cursor != instr) {
					cursor = cursor->_next;
					++index;
				}

				if (cursor) {
					int32 compileId = script->_compileId;

					writeToken("Thread:");
					writeInts(&tableFlag, 1);
					writeInts(&compileId, 1);
					writeInts(&index, 1);
					writeToken(instr->_command->_name);
				}
			}
		}

		result = i + 1;
	}

	return result;
}

void SaveGame::clearThreadTable(ScriptInstruction **table) {
	if (table[0]) {
		for (int i = 0; i < ScriptEngine::kMaxThreads; ++i) {
			table[i] = nullptr;
		}
	}
}

int SaveGame::compressFile(const char *fileName) {
	if (!_saveStream) {
		return 0;
	}

	int result = writeCompressed((uint32)_saveStream->size(), _saveStream->getData(), fileName);

	delete _saveStream;
	_saveStream = nullptr;
	return result;
}

int SaveGame::restoreThread(ScriptInstruction **table, int scriptId, int index, const char *commandName) {
	ScriptEngine *scriptEngine = _engine->_scriptEngine;
	if (scriptEngine->_compileId <= scriptId) {
		return 0;
	}

	if (scriptId < 0 || scriptId >= ScriptEngine::kMaxCompileIds) {
		warning("SaveGame::restoreThread(): script id %d is out of range", scriptId);

		return 0;
	}

	ScriptCode *script = scriptEngine->_compileIdTable[scriptId];
	if (!script) {
		return 0;
	}

	ScriptInstruction *instr = script->_first;

	for (int i = 0; i < index; ++i) {
		if (!instr) {
			return 0;
		}

		instr = instr->_next;
	}

	if (!instr) {
		return 0;
	}

	if (scumm_stricmp(commandName, instr->_command->_name) != 0) {
		return 0;
	}

	scriptEngine->forkThread(instr, table, script->_last);
	return 1;
}

int SaveGame::save(const char *fileName) {
	ZeroComicoEngine *game = _engine;
	World *world = &game->_world;
	Scene *scene = world->_scene;
	Room *currentRoom = world->_currentRoom;
	if (!scene || !currentRoom) {
		warning("SaveGame::save(): no scene or room is loaded");

		return 0;
	}

	game->_lucifer->setTimeScale(kPausedTimeScale);
	openForWrite();

	if (world->_pendingCameraBody) {
		currentRoom->_cameraEntity = world->_pendingCameraBody;
		world->_pendingCameraBody = nullptr;
	}

	bool complete = world->_currentCameraEntity && currentRoom->_spotCameraEntity;
	for (NamedNode *node = world->_rooms._first; node && complete; node = node->_next) {
		complete = static_cast<Room *>(node)->_cameraEntity != nullptr;
	}

	if (!complete) {
		warning("SaveGame::save(): the game has no camera to save");
		delete _saveStream;
		_saveStream = nullptr;
		game->_lucifer->setTimeScale(kRunningTimeScale);
		return 0;
	}

	writeToken("GmmeSaveGameFile");
	writeNewline();
	writeToken("Image: \"none\"");
	writeNewline();
	writeToken("MainPlace:");
	writeToken(game->_mainplaceName);

	TimeDate now;

	g_system->getTimeAndDate(now);

	Common::String dateText = Common::String::format("\"%02d/%02d/%02d %02d:%02d ", now.tm_mday, now.tm_mon + 1, (now.tm_year + 1900) % 100, now.tm_hour, now.tm_min);

	for (int i = 0; kMainplaceNames[i]; ++i) {
		if (scumm_stricmp(game->_mainplaceName, kMainplaceNames[i]) == 0) {
			dateText += kMainplaceTitles[i];
			break;
		}
	}

	dateText += "\"";
	writeToken("Date:");
	writeToken(dateText.c_str());
	writeNewline();

	EntitySet *entities = &scene->_entities;

	entities->beginIterate(0, nullptr);
	writeToken("NttTable:");

	int32 liveCount = entities->_liveCount;

	writeInts(&liveCount, 1);

	int32 entityIndex = 0;

	for (Entity *entity = entities->next(); entity; entity = entities->next()) {
		writeToken(entity->getName());
		entity->_saveIndex = entityIndex;
		++entityIndex;
	}

	writeNewline();

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *character = static_cast<Character *>(node);
		int32 flagsValue = (int32)character->_flags;

		writeToken("CharacterState:");
		writeToken(character->_name);

		if (character->_animSet && character->_entity) {
			writeToken(character->_animSet->_name);
		} else {
			writeToken("none");
		}

		if (character->_room) {
			writeToken(character->_room->_name);
		} else {
			writeToken("none");
		}

		writeFloats(&character->_energy, 1);
		writeInts(&character->_state, 1);
		writeInts(&flagsValue, 1);
		writeInts(&character->_specialStandbyIndex, 1);
		writeInts(&character->_sensorAnimIndex, 1);
		writeNewline();
	}

	for (NamedNode *characterNode = world->_characters._first; characterNode; characterNode = characterNode->_next) {
		Character *character = static_cast<Character *>(characterNode);
		for (NamedNode *objectNode = character->_objects._first; objectNode; objectNode = objectNode->_next) {
			GameObject *object = static_cast<GameObject *>(objectNode);
			int32 objectFlags = (int32)object->_flags;

			writeToken("Obj:");
			writeToken(character->_name);
			writeToken(object->_name);
			writeInts(&objectFlags, 1);
			writeInts(&object->_state, 1);
			writeNewline();
		}
	}

	for (NamedNode *characterNode = world->_characters._first; characterNode; characterNode = characterNode->_next) {
		Character *character = static_cast<Character *>(characterNode);
		for (NamedNode *dialogNode = character->_dialogs._first; dialogNode; dialogNode = dialogNode->_next) {
			Dialog *dialog = static_cast<Dialog *>(dialogNode);
			for (NamedNode *answerNode = dialog->_answers._first; answerNode; answerNode = answerNode->_next) {
				DialogAnswer *answer = static_cast<DialogAnswer *>(answerNode);

				writeToken("Dial:");
				writeToken(character->_name);
				writeToken(dialog->_name);
				writeToken(answer->_name);
				writeInts(&answer->_flags, 1);
				writeNewline();
			}
		}
	}

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *character = static_cast<Character *>(node);
		if (character->_interfaceObject) {
			for (int i = 0; i < character->_inventory._itemCount; ++i) {
				GameObject *item = character->_inventory._items[i];
				if (!item) {
					warning("SaveGame::save(): inventory slot %d of %s is empty", i, character->_name);
				} else {
					writeToken("ObjInInv:");
					writeToken(character->_name);
					writeToken(item->_name);
					writeNewline();
				}
			}
		}
	}

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *character = static_cast<Character *>(node);
		Interface *interfaceObject = character->_interfaceObject;
		if (interfaceObject) {
			writeToken("Interface:");
			writeToken(character->_name);
			writeInts(&interfaceObject->_state, 1);
			writeFloats(&interfaceObject->_angleStep, 1);
			writeFloats(&interfaceObject->_startAngle, 1);
			writeInts(&interfaceObject->_centerIndex, 1);
			writeInts(&character->_inventory._selectedCount, 1);
			writeNewline();
		}
	}

	for (NamedNode *node = world->_rooms._first; node; node = node->_next) {
		Room *room = static_cast<Room *>(node);
		if (room->_currentMap) {
			int32 mapIndex = (int32)(room->_currentMap - room->_maps);

			writeToken("SetMap:");
			writeToken(room->_name);
			writeInts(&mapIndex, 1);
			writeNewline();
		}
	}

	for (NamedNode *node = world->_rooms._first; node; node = node->_next) {
		Room *room = static_cast<Room *>(node);

		writeToken("BackgroundSet:");
		writeToken(room->_name);

		if (room->_backgroundSet) {
			EntitySet *set = room->_backgroundSet;
			int32 setCount = set->_liveCount;

			writeInts(&setCount, 1);
			set->beginIterate(0, nullptr);

			for (Entity *entity = set->next(); entity; entity = set->next()) {
				writeInts(&entity->_saveIndex, 1);
			}
		}

		writeToken(room->_cameraEntity->getName());
		writeNewline();
	}

	for (NamedNode *roomNode = world->_rooms._first; roomNode; roomNode = roomNode->_next) {
		Room *room = static_cast<Room *>(roomNode);
		for (NamedNode *portalNode = room->_portals._first; portalNode; portalNode = portalNode->_next) {
			Portal *portal = static_cast<Portal *>(portalNode);

			writeToken("PortalSet:");
			writeToken(room->_name);
			writeToken(portal->_name);
			writeInts(&portal->_crossed, 1);

			if (portal->_set) {
				EntitySet *set = portal->_set;
				int32 setCount = set->_liveCount;

				writeInts(&setCount, 1);
				set->beginIterate(0, nullptr);

				for (Entity *entity = set->next(); entity; entity = set->next()) {
					writeInts(&entity->_saveIndex, 1);
				}
			}

			writeNewline();
		}
	}

	writeToken("Disabled:");
	writeInts(&world->_disableChangeOfWeapon, 1);
	writeInts(&game->_interfaceDisabled, 1);
	writeToken("Disabled1:");
	writeInts(&game->_combatMusicDisabled, 1);
	writeNewline();
	writeToken("SetCurrentCameraMode:");
	writeInts(&world->_currentCameraMode, 1);
	writeInts(&world->_currentCameraModeArg, 1);
	writeToken(world->_currentCameraEntity->getName());

	Vec3 spotVector;

	currentRoom->_spotCameraEntity->getVector(&spotVector, 0);
	writeFloats(&spotVector._x, 3);
	currentRoom->_spotCameraEntity->getVector(&spotVector, 1);
	writeFloats(&spotVector._x, 3);
	writeNewline();

	for (NamedNode *node = world->_variables._first; node; node = node->_next) {
		const char *prefix = NamedNode::namePrefix(node->_name);
		if (scumm_stricmp(prefix, "if_") != 0) {
			writeToken("Var:");
			writeToken(node->_name);
			writeFloats(&static_cast<ScriptVariable *>(node)->_value, 1);
			writeNewline();
		}
	}

	for (NamedNode *node = world->_arrays._first; node; node = node->_next) {
		ScriptArray *array = static_cast<ScriptArray *>(node);
		int32 elementCount = array->_count;

		writeToken("Array:");
		writeToken(array->_name);
		writeInts(&elementCount, 1);

		for (int i = 0; i < elementCount; ++i) {
			writeFloats(&array->_elements[i]._value, 1);
		}

		writeNewline();
	}

	entities->beginIterate(0, nullptr);

	for (Entity *entity = entities->next(); entity; entity = entities->next()) {
		const char *prefix = NamedNode::namePrefix(entity->getName());
		if (scumm_stricmp(prefix, "len_") != 0 && scumm_stricmp(prefix, "dur_") != 0) {
			int32 animTime = 0;
			int32 animIndex = entity->getAnimPosition(&animTime);
			int32 nttFlags = 0;

			writeToken("Ntt:");
			writeInts(&entity->_saveIndex, 1);
			writeInts(&animIndex, 1);
			writeInts(&animTime, 1);

			if (entity->testFlag(kNttFlagShown)) {
				nttFlags |= kNttFlagShown;
			}

			if (entity->queryState((char)kNttFlagMesh)) {
				nttFlags |= kNttFlagMesh;
			}

			if (entity->queryState((char)kNttFlagOverlay)) {
				nttFlags |= kNttFlagOverlay;
			}

			if (entity->queryState((char)kNttFlagBody)) {
				nttFlags |= kNttFlagBody;
			}

			int32 animStatus = entity->getAnimStatus();

			writeInts(&nttFlags, 1);
			writeInts(&animStatus, 1);

			if (entity->queryState((char)kNttFlagBody) && entity->_kind != kEntityKindTarget) {
				if (entity->_kind == kEntityKindCamera || entity->_kind == kEntityKindLight) {
					Vec3 source;
					Vec3 target;

					entity->getVector(&source, 0);
					entity->getVector(&target, 1);
					writeFloats(&source._x, 3);
					writeFloats(&target._x, 3);
				} else {
					Vec3 position;
					Vec3 scale;
					Matrix3 matrix;

					entity->getVector(&position, 0);
					entity->getMatrix(&matrix);
					entity->getPosition(&scale);
					writeFloats(&position._x, 3);

					for (int row = 0; row < 3; ++row) {
						for (int column = 0; column < 3; ++column) {
							writeFloats(&matrix._m[3 * row + column], 1);
						}
					}

					writeFloats(&scale._x, 3);
				}

				if (entity->_kind == kEntityKindCamera) {
					int32 cameraFlag = entity->testFlag(kCameraFlagQuery);
					Vec3 fog;

					writeInts(&cameraFlag, 1);
					entity->getPositionInto(kFogProperty, &fog);
					writeFloats(&fog._x, 1);
					writeFloats(&fog._y, 1);
				}
			}

			writeNewline();
		}
	}

	writeNewline();
	writeToken("InithCharacters");
	writeNewline();

	for (NamedNode *node = world->_characters._first; node; node = node->_next) {
		Character *character = static_cast<Character *>(node);

		writeToken("CharacterY:");
		writeToken(character->_name);
		writeFloats(&character->_position._y, 1);
		writeFloats(&character->_combatVector._y, 1);
		writeNewline();
	}

	writeThreads(game->_scriptEngine->_normalThreads, 0);
	writeThreads(game->_scriptEngine->_renderThreads, 1);
	writeToken("Music: ");
	game->_audioManager->saveState(_saveStream);
	writeNewline();
	writeToken("End.");

	int result = compressFile(fileName);

	game->_lucifer->setTimeScale(kRunningTimeScale);
	return result;
}

int SaveGame::readHeader(const char *fileName, SaveHeader *header, int fromMemory) {
	Common::Array<byte> data;
	const char *text = fileName;
	int32 length = -1;

	if (!fromMemory) {
		uint32 size = 0;
		if (!readSaveText(fileName, data, &size)) {
			warning("e3d: Cant open %s file!", fileName);

			return 0;
		}

		text = (const char *)data.data();
		length = (int32)size;
	}

	TextStream stream(getTextContext());
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	bool finished = false;

	stream.openMemory(text, length);

	while (!finished && stream.getToken(token) >= 0) {
		if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "GmmeSaveGameFile") == 0) {
			header->_valid = 1;
		} else if (scumm_stricmp(token, "MainPlace:") == 0) {
			if (!readHeaderToken(&stream, value)) {
				return 0;
			}

			copyHeaderField(header->_mainPlace, sizeof(header->_mainPlace), value, "main place");
		} else if (scumm_stricmp(token, "Image:") == 0) {
			if (!readHeaderToken(&stream, value)) {
				return 0;
			}

			copyHeaderField(header->_image, sizeof(header->_image), value, "image");
		} else if (scumm_stricmp(token, "Date:") == 0) {
			if (!readHeaderToken(&stream, value)) {
				return 0;
			}

			copyHeaderField(header->_date, sizeof(header->_date), value, "date");
		}
	}

	stream.close();
	return 1;
}

int SaveGame::load(const char *fileName, int fromMemory) {
	ZeroComicoEngine *game = _engine;
	World *world = &game->_world;
	Scene *scene = world->_scene;
	Common::Array<byte> data;
	const char *text = fileName;
	int32 length = -1;

	game->_lucifer->setTimeScale(kPausedTimeScale);

	if (!fromMemory) {
		uint32 size = 0;
		if (!readSaveText(fileName, data, &size)) {
			game->_debugLog->logError("e3d: Cant open %s file!", fileName);
			game->_lucifer->setTimeScale(kRunningTimeScale);
			return 0;
		}

		text = (const char *)data.data();
		length = (int32)size;
	}

	TextStream stream(game->_textContext);
	char token[TextStream::kTokenBufferSize];
	char name[TextStream::kTokenBufferSize];
	Entity **entityTable = nullptr;
	int32 entityCount = 0;
	bool finished = false;
	bool failed = false;
	bool positionsRead = false;

	stream.openMemory(text, length);
	scene->resetTransient();
	clearThreadTable(game->_scriptEngine->_normalThreads);
	clearThreadTable(game->_scriptEngine->_renderThreads);

	while (!finished && !failed) {
		if (stream.getToken(token) < 0) {
			break;
		}

		if (scumm_stricmp(token, "Ntt:") == 0) {
			int32 tableIndex = 0;
			int32 animIndex = 0;
			int32 animTime = 0;
			int32 nttFlags = 0;
			int32 animStatus = 0;

			stream.readInt(&tableIndex, 0);

			Entity *entity = findTableEntity(entityTable, entityCount, tableIndex);

			stream.readInt(&animIndex, 0);
			stream.readInt(&animTime, 0);
			stream.readInt(&nttFlags, 0);
			stream.readInt(&animStatus, 0);

			if (entity && (nttFlags & kNttFlagShown)) {
				scene->show(entity, 1);
			}

			if (entity) {
				entity->setVisibility((char)kNttFlagBody, nttFlags & kNttFlagBody);
			}

			Vec3 position;
			Vec3 scale;
			Matrix3 matrix;

			if (entity && (nttFlags & kNttFlagBody) && entity->_kind != kEntityKindTarget) {
				if (entity->_kind == kEntityKindCamera || entity->_kind == kEntityKindLight) {
					Vec3 source;
					Vec3 target;

					stream.readFloat(&source._x, 0);
					stream.readFloat(&source._y, 0);
					stream.readFloat(&source._z, 0);
					stream.readFloat(&target._x, 0);
					stream.readFloat(&target._y, 0);
					stream.readFloat(&target._z, 0);
					entity->setVector(&source, 0);
					entity->setVector(&target, 1);

					if (entity->_kind == kEntityKindCamera) {
						int32 cameraFlag = 0;
						Vec3 fog;

						stream.readInt(&cameraFlag, 0);
						stream.readFloat(&fog._x, 0);
						stream.readFloat(&fog._y, 0);
						entity->setFlag(kCameraFlagQuery, cameraFlag);
						entity->setPropertyXY(kFogProperty, fog._x, fog._y);
					}
				} else {
					stream.readFloat(&position._x, 0);
					stream.readFloat(&position._y, 0);
					stream.readFloat(&position._z, 0);

					for (int i = 0; i < 9; ++i) {
						stream.readFloat(&matrix._m[i], 0);
					}

					stream.readFloat(&scale._x, 0);
					stream.readFloat(&scale._y, 0);
					stream.readFloat(&scale._z, 0);
					entity->setMatrix(kMatrixMode, &matrix);
				}
			}

			if (entity) {
				entity->playAnim(animIndex, animStatus == kLoopingAnimStatus ? 1 : 0);
				entity->advanceAnimation(animTime);
				entity->setVisibility((char)kNttFlagMesh, nttFlags & kNttFlagMesh);
				entity->setVisibility((char)kNttFlagOverlay, nttFlags & kNttFlagOverlay);
			}

			if (entity && (nttFlags & kNttFlagBody) && entity->_kind != kEntityKindTarget && entity->_kind != kEntityKindCamera && entity->_kind != kEntityKindLight) {
				entity->setVector(&position, 0);
				entity->setPosition(scale._x, scale._y, scale._z);
			}
		} else if (scumm_stricmp(token, "BackgroundSet:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->_rooms.find(name));
			if (!room) {
				game->_debugLog->logError("Non trovo la room %s per caricare gioco", name);
			} else {
				int32 setCount = 0;

				stream.readInt(&setCount, 0);

				if (room->_backgroundSet) {
					room->_backgroundSet->clear();
				} else {
					warning("SaveGame::load(): room %s has no background set", room->_name);
				}

				for (int i = 0; i < setCount; ++i) {
					int32 tableIndex = 0;

					stream.readInt(&tableIndex, 0);

					Entity *entity = findTableEntity(entityTable, entityCount, tableIndex);
					if (!entity) {
						game->_debugLog->logError("Non trovo l'entita' %s per inserirla nel background della room %s", name, room->_name);
					} else if (room->_backgroundSet) {
						room->_backgroundSet->add(entity);
					}
				}

				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				Entity *camera = scene->findEntity(name);
				if (camera) {
					room->_cameraEntity = camera;
				}
			}
		} else if (scumm_stricmp(token, "PortalSet:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->_rooms.find(name));
			if (!room) {
				game->_debugLog->logError("Non trovo la room %s per caricare gioco", name);
			}

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Portal *portal = nullptr;

			if (room) {
				portal = static_cast<Portal *>(room->_portals.find(name));
				if (!portal) {
					game->_debugLog->logError("Non trovo il portale %s nella room %s per caricare il gioco", name, room->_name);
				}
			}

			int32 crossed = 0;
			int32 setCount = 0;

			stream.readInt(&crossed, 0);
			stream.readInt(&setCount, 0);

			if (portal) {
				portal->_crossed = crossed;
				if (portal->_set) {
					portal->_set->clear();
				} else {
					warning("SaveGame::load(): portal %s has no visibility set", portal->_name);
				}
			} else {
				warning("SaveGame::load(): the portal of the PortalSet record is missing");
			}

			for (int i = 0; i < setCount; ++i) {
				int32 tableIndex = 0;

				stream.readInt(&tableIndex, 0);

				Entity *entity = findTableEntity(entityTable, entityCount, tableIndex);
				if (!entity) {
					game->_debugLog->logError("Non trovo l'entita' %s nel set di visibilita' del portale %s della room %s", name, portal ? portal->_name : "", room ? room->_name : "");
				} else if (portal && portal->_set) {
					portal->_set->add(entity);
				}
			}
		} else if (scumm_stricmp(token, "NttTable:") == 0) {
			int32 count = 0;

			stream.readInt(&count, 0);

			if (count < 0 || count > kMaxEntityTableSize) {
				warning("SaveGame::load(): the entity table announces %d entries", count);
				count = 0;
			}

			delete[] entityTable;
			entityTable = new Entity *[count];
			entityCount = count;

			for (int i = 0; i < count; ++i) {
				entityTable[i] = nullptr;
			}

			for (int i = 0; i < count; ++i) {
				if (!readToken(&stream, name)) {
					failed = true;
					break;
				}

				entityTable[i] = scene->findEntity(name);
				if (!entityTable[i]) {
					game->_debugLog->logError("Non trovo l'entita' %s ", name);
				}
			}
		} else if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "Disabled:") == 0) {
			stream.readInt(&world->_disableChangeOfWeapon, 0);
			stream.readInt(&game->_interfaceDisabled, 0);
		} else if (scumm_stricmp(token, "Disabled1:") == 0) {
			stream.readInt(&game->_combatMusicDisabled, 0);
		} else if (scumm_stricmp(token, "Music:") == 0) {
			game->_audioManager->loadState(&stream);
		} else if (scumm_stricmp(token, "GmmeSaveGameFile") == 0) {
			for (NamedNode *node = world->_characters._first; node; node = node->_next) {
				Character *character = static_cast<Character *>(node);
				if (character->_interfaceObject) {
					character->_inventory._itemCount = 0;
					character->_inventory._selectedCount = 0;
					character->_interfaceObject->_centerIndex = 0;
				}
			}
		} else if (scumm_stricmp(token, "StartPosition:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->_characters.find(name));

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->_rooms.find(name));
			Vec3 position;
			Matrix3 matrix;
			bool placed = character && room && character->_entity;
			if (placed) {
				character->_room = room;
				character->setPlace(room);
				world->enterRoom(room, 0);

				if (world->_currentRoom) {
					scene->setCamera(world->_currentRoom->_cameraEntity);
				}
			} else {
				warning("SaveGame::load(): the character or room of a StartPosition record is missing");
			}

			stream.readFloat(&position._x, 0);
			stream.readFloat(&position._y, 0);
			stream.readFloat(&position._z, 0);

			for (int i = 0; i < 9; ++i) {
				stream.readFloat(&matrix._m[i], 0);
			}

			if (placed) {
				character->_entity->setVector(&position, 0);
				character->_position = position;
				character->_snapshotPosition = position;
				character->_lastGoodPosition = position;
				character->_tickStartPosition = position;
				character->_entity->setMatrix(kMatrixMode, &matrix);
			}
		} else if (scumm_stricmp(token, "CharacterY:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->_characters.find(name));
			float value = 0.0f;

			stream.readFloat(&value, 0);

			if (character) {
				character->_position._y = value;
			}

			stream.readFloat(&value, 0);

			if (character) {
				character->_combatVector._y = value;
			}
		} else if (scumm_stricmp(token, "CharacterState:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->_characters.find(name));
			if (!character) {
				warning("SaveGame::load(): a CharacterState record names the missing character %s", name);
			}

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			if (character && scumm_stricmp(name, "none") != 0) {
				AnimSet *animSet = static_cast<AnimSet *>(character->_animSets.find(name));
				if (animSet && animSet != character->_animSet) {
					character->_lastStepKey = -1;
					character->_entity->setStateFlag(1, 1);

					if (!character->setAnimSet(animSet)) {
						game->_debugLog->logError("Can't set new animset %s for character %s", animSet->_name, character->_name);
					}

					character->_idleTicks = 0;
					character->_entity->getVector(&character->_tickStartPosition, 0);
					character->_entity->playAnim(character->_slots->_animIndex[0], 0);
					character->_state = 0;
				}
			}

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			if (scumm_stricmp(name, "none") != 0) {
				Room *room = static_cast<Room *>(world->_rooms.find(name));
				if (!room) {
					game->_debugLog->logError("Non trovo la stanza %s per caricare gioco", name);
				}

				if (character && room) {
					character->_room = room;
					character->setPlace(room);

					if (character == world->_mainCharacter) {
						world->enterRoom(room, 0);
					}

					if (game->_portalsEnabled) {
						game->_cameraSystem->updateVisibleZones();
					}
				}
			}

			float energyValue = 0.0f;
			int32 stateValue = 0;
			int32 flagsValue = 0;
			int32 standbyValue = 0;
			int32 sensorValue = 0;

			if (character) {
				energyValue = character->_energy;
				stateValue = character->_state;
				flagsValue = (int32)character->_flags;
				standbyValue = character->_specialStandbyIndex;
				sensorValue = character->_sensorAnimIndex;
			}

			stream.readFloat(&energyValue, 0);
			stream.readInt(&stateValue, 0);

			if (stateValue == kStatePathWalking) {
				stateValue = 0;
			}

			if (character && (stateValue == kStateWalking || stateValue == kStateRunning || stateValue == kStateStanding)) {
				character->_entity->playAnim(character->_slots->_animIndex[0], 0);
				stateValue = 0;
				character->_lastStepKey = -1;
			}

			stream.readInt(&flagsValue, 0);
			stream.readInt(&standbyValue, 0);
			stream.readInt(&sensorValue, 0);

			if (character) {
				character->_energy = energyValue;
				character->_state = stateValue;
				character->_flags = (uint32)flagsValue;
				character->_specialStandbyIndex = standbyValue;
				character->_sensorAnimIndex = sensorValue;
				character->_sayCount = 0;
				character->_sayTicks = 0;
			}
		} else if (scumm_stricmp(token, "Obj:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->_characters.find(name));
			if (!character) {
				game->_debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				GameObject *object = world->_mainCharacter->findObject(name);
				if (!object) {
					game->_debugLog->logError("Cant Find obj %s", name);
				} else {
					int32 value = 0;

					stream.readInt(&value, 0);
					object->_flags = (uint32)value;
					stream.readInt(&value, 0);
					object->_state = value;
				}
			}
		} else if (scumm_stricmp(token, "Interface:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->_characters.find(name));
			if (!character) {
				game->_debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				Interface *interfaceObject = character->_interfaceObject;
				int32 discarded = 0;
				int32 stateValue = 0;
				float angleStep = 0.0f;
				float startAngle = 0.0f;
				int32 centerIndex = 0;

				if (interfaceObject) {
					stateValue = interfaceObject->_state;
					angleStep = interfaceObject->_angleStep;
					startAngle = interfaceObject->_startAngle;
					centerIndex = interfaceObject->_centerIndex;
				} else {
					warning("SaveGame::load(): character %s has no interface", character->_name);
				}

				stream.readInt(&stateValue, 0);
				stream.readFloat(&angleStep, 0);
				stream.readFloat(&startAngle, 0);
				stream.readInt(&centerIndex, 0);
				stream.readInt(&discarded, 0);

				if (interfaceObject) {
					interfaceObject->_state = stateValue;
					interfaceObject->_angleStep = angleStep;
					interfaceObject->_startAngle = startAngle;
					interfaceObject->_centerIndex = centerIndex;
				}
			}
		} else if (scumm_stricmp(token, "SetCurrentCameraMode:") == 0) {
			int32 mode = 0;

			stream.readInt(&mode, 0);
			stream.readInt(&world->_currentCameraModeArg, 0);

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Entity *camera = scene->findEntity(name);
			if (camera) {
				world->_currentCameraEntity = camera;
			}

			Room *currentRoom = world->_currentRoom;
			Vec3 vector;

			if (currentRoom) {
				world->_pendingCameraBody = currentRoom->_cameraEntity;
			}

			stream.readFloat(&vector._x, 0);
			stream.readFloat(&vector._y, 0);
			stream.readFloat(&vector._z, 0);
			world->_cameraChangedFlag = 1;

			if (currentRoom && currentRoom->_spotCameraEntity) {
				currentRoom->_spotCameraEntity->setVector(&vector, 0);
			} else {
				warning("SaveGame::load(): the current room has no spot camera");
			}

			stream.readFloat(&vector._x, 0);
			stream.readFloat(&vector._y, 0);
			stream.readFloat(&vector._z, 0);

			if (currentRoom && currentRoom->_spotCameraEntity) {
				currentRoom->_spotCameraEntity->setVector(&vector, 1);
			}

			if (currentRoom) {
				world->updateCamera(world->_mainCharacter, mode);
			}
		} else if (scumm_stricmp(token, "Dial:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->_characters.find(name));
			if (!character) {
				game->_debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				Dialog *dialog = static_cast<Dialog *>(character->_dialogs.find(name));
				if (!dialog) {
					game->_debugLog->logError("Cant Find dialog %s", name);
				} else {
					if (!readToken(&stream, name)) {
						failed = true;
						continue;
					}

					DialogAnswer *answer = static_cast<DialogAnswer *>(dialog->_answers.find(name));
					if (!answer) {
						game->_debugLog->logError("Cant find choise %s in dialog %s in character %s", name, dialog->_name, character->_name);
					} else {
						int32 value = 0;

						stream.readInt(&value, 0);
						answer->_flags = value;
					}
				}
			}
		} else if (scumm_stricmp(token, "ObjInInv:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->_characters.find(name));
			if (!character) {
				game->_debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				GameObject *object = world->_mainCharacter->findObject(name);
				if (!object) {
					game->_debugLog->logError("Cant Find obj %s", name);
				} else {
					character->_inventory.insertItem(object, world->_mainCharacter->_inventory._itemCount);
				}
			}
		} else if (scumm_stricmp(token, "SetMap:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->_rooms.find(name));
			if (!room) {
				game->_debugLog->logError("Non trovo la room %s per caricare gioco", name);
			} else {
				int32 mapIndex = 0;

				stream.readInt(&mapIndex, 0);

				if (mapIndex < 0 || mapIndex >= Room::kMaxMaps) {
					warning("SaveGame::load(): map index %d of room %s is out of range", mapIndex, room->_name);
				} else {
					room->_currentMap = &room->_maps[mapIndex];
				}
			}
		} else if (scumm_stricmp(token, "Var:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			ScriptVariable *variable = static_cast<ScriptVariable *>(world->_variables.find(name));
			float value = 0.0f;

			stream.readFloat(&value, 0);

			const char *prefix = NamedNode::namePrefix(name);
			if (variable && scumm_stricmp(prefix, "if_") != 0) {
				variable->_value = value;
			}
		} else if (scumm_stricmp(token, "Array:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			ScriptArray *array = static_cast<ScriptArray *>(world->_arrays.find(name));
			int32 elementCount = 0;
			float value = 0.0f;

			stream.readInt(&elementCount, 0);

			for (int i = 0; i < elementCount; ++i) {
				stream.readFloat(&value, 0);

				if (array && i < array->_count) {
					array->_elements[i]._value = value;
				} else if (array && i == array->_count) {
					warning("SaveGame::load(): array %s holds %d values but the save has %d", array->_name, array->_count, elementCount);
				}
			}
		} else if (scumm_stricmp(token, "Thread:") == 0) {
			int32 tableFlag = 0;
			int32 scriptId = 0;
			int32 instructionIndex = 0;

			stream.readInt(&tableFlag, 0);
			stream.readInt(&scriptId, 0);
			stream.readInt(&instructionIndex, 0);

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			ScriptInstruction **table = game->_scriptEngine->_normalThreads;
			if (tableFlag) {
				table = game->_scriptEngine->_renderThreads;
			}

			if (!restoreThread(table, scriptId, instructionIndex, name)) {
				setStatusMessage(game, "Error restoring ge_Script code: you load an old version of saving file");
			}
		} else if (scumm_stricmp(token, "MainPlace:") == 0 || scumm_stricmp(token, "Image:") == 0 || scumm_stricmp(token, "Date:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}
		} else if (scumm_stricmp(token, "InithCharacters") == 0) {
			refreshCharacterPositions(world);
			positionsRead = true;
		}
	}

	stream.close();
	delete[] entityTable;
	entityTable = nullptr;

	if (failed) {
		game->_lucifer->setTimeScale(kRunningTimeScale);
		return 0;
	}

	if (!positionsRead) {
		refreshCharacterPositions(world);
	}

	if (world->_currentRoom) {
		for (NamedNode *node = world->_currentRoom->_portals._first; node; node = node->_next) {
			static_cast<Portal *>(node)->_crossed = 0;
		}
	}

	scene->runScript("Master_Color 0 0 0 255");
	scene->runScript("Master_Color_Fade_In 100");
	scene->resetParticles();
	game->_lucifer->setTimeScale(kRunningTimeScale);
	world->_beginTimeCode.run();

	if (scumm_stricmp(game->_mainplaceName, "mp9") == 0) {
		Character *mainCharacter = world->_mainCharacter;
		GameObject *sword = mainCharacter->findObject("obj_spada");
		if (mainCharacter->_inventory.containsItem(sword)) {
			mainCharacter->_entity->setChildFlags("ban_spada", 4, 0);
		}

		GameObject *head = mainCharacter->findObject("obj_testa");
		if (mainCharacter->_inventory.containsItem(head)) {
			Entity *headEntity = scene->findEntity("c921_cb00carc");
			if (headEntity) {
				headEntity->setVisibility(4, 1);
			} else {
				warning("SaveGame::load(): the entity c921_cb00carc does not exist");
			}
		}
	}

	return 1;
}

int SaveGame::writeCompressed(uint32 size, const void *buffer, const char *fileName) {
	Common::OutSaveFile *file = g_system->getSavefileManager()->openForSaving(fileName, false);
	if (!file) {
		warning("Can't open file to save game");

		return 0;
	}

	JfxStream *encoder = new JfxStream();
	uint32 written = encoder->writeFile(static_cast<const byte *>(buffer), size, size, file);

	delete encoder;
	file->finalize();

	bool failed = file->err() || written == 0;

	delete file;
	return failed ? 0 : 1;
}

bool SaveGame::saveSnapshot(Layer *layer, int slot) {
	if (!layer || layer->_kind != kLayerKindPixmap || !layer->_object) {
		return false;
	}

	E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->_object);
	if (!pixmap->_format) {
		warning("SaveGame::saveSnapshot(): the snapshot has no pixel format");

		return false;
	}

	E3d::PixelFormat *sourceFormat = &pixmap->_format->_format;
	int bits = (sourceFormat->_flags & 2) != 0 ? 32 : 24;
	E3d::PixelFormat outputFormat = bits == 32 ? _engine->_lucifer->_api->_pixelFormatArgb32 : _engine->_lucifer->_api->_pixelFormatRgb24;
	uint32 width = pixmap->_width;
	uint32 height = pixmap->_height;
	uint32 pitch = pixmap->_pitch ? pixmap->_pitch : width * sourceFormat->_bytesPerPixel;
	uint8 *pixels = static_cast<uint8 *>(pixmap->getBuffer(1, -1));
	if (!pixels) {
		warning("SaveGame::saveSnapshot(): the snapshot has no pixel storage");

		return false;
	}

	uint32 outputBytes = outputFormat._bytesPerPixel;
	Common::Array<byte> image;

	image.resize(kTgaHeaderSize + width * height * outputBytes);
	memset(image.data(), 0, kTgaHeaderSize);
	image[2] = 2;
	WRITE_LE_UINT16(image.data() + 12, (uint16)width);
	WRITE_LE_UINT16(image.data() + 14, (uint16)height);
	image[16] = (byte)bits;
	image[17] = kTgaDescriptorTopLeft;

	float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	uint8 *output = image.data() + kTgaHeaderSize;

	for (uint32 row = 0; row < height; ++row) {
		for (uint32 column = 0; column < width; ++column) {
			uint8 pixel[4] = { 0, 0, 0, 0 };
			const uint8 *source = pixels + row * pitch + column * sourceFormat->_bytesPerPixel;

			for (uint32 i = 0; i < sourceFormat->_bytesPerPixel && i < 4; ++i) {
				pixel[i] = source[i];
			}

			sourceFormat->unpackColor(color, pixel);
			outputFormat.packColor(output + (row * width + column) * outputBytes, color);
		}
	}

	pixmap->unlock(0, -1);

	Common::OutSaveFile *file = g_system->getSavefileManager()->openForSaving(_engine->getSaveFileName(snapshotName(slot).c_str()), false);
	if (!file) {
		warning("SaveGame::saveSnapshot(): cannot open the snapshot file of slot %d", slot);

		return false;
	}

	file->write(image.data(), image.size());
	file->finalize();

	bool failed = file->err();

	delete file;
	return !failed;
}

bool SaveGame::saveScreenSnapshot(int slot) {
	ScriptEngine *scriptEngine = _engine->_scriptEngine;
	Scene *scene = _engine->_world._scene;

	if (!scene) {
		return false;
	}

	if (!scriptEngine->_snapshotOverlayLayer) {
		scriptEngine->_snapshotOverlayLayer = scene->getLayer("overlay_snapshot", kLayerLookupPixmap, &scriptEngine->_snapshotOverlayLayer);
	}

	if (!scriptEngine->_screenOverlayLayer) {
		scriptEngine->_screenOverlayLayer = scene->getLayer("overlay_screen", kLayerLookupPixmap, &scriptEngine->_screenOverlayLayer);
	}

	if (!scriptEngine->_snapshotOverlayLayer || !scriptEngine->_screenOverlayLayer) {
		return false;
	}

	scriptEngine->_snapshotOverlayLayer->copyFrom(scriptEngine->_screenOverlayLayer);

	return saveSnapshot(scriptEngine->_snapshotOverlayLayer, slot);
}

bool SaveGame::loadSnapshot(Layer *layer, int slot) {
	if (!layer || layer->_kind != kLayerKindPixmap || !layer->_object) {
		return false;
	}

	E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->_object);
	if (!pixmap->_format || !pixmap->_width || !pixmap->_height) {
		return false;
	}

	Common::InSaveFile *file = g_system->getSavefileManager()->openForLoading(_engine->getSaveFileName(snapshotName(slot).c_str()));
	if (!file) {
		return false;
	}

	Image::TGADecoder decoder;
	bool loaded = decoder.loadStream(*file);

	delete file;

	if (!loaded || !decoder.getSurface() || !decoder.getSurface()->w || !decoder.getSurface()->h) {
		return false;
	}

	Graphics::Surface *converted = decoder.getSurface()->convertTo(Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24));
	uint8 *pixels = static_cast<uint8 *>(pixmap->getBuffer(0, -1));
	if (!pixels) {
		converted->free();
		delete converted;
		return false;
	}

	E3d::PixelFormat *destinationFormat = &pixmap->_format->_format;
	uint32 pitch = pixmap->_pitch ? pixmap->_pitch : pixmap->_width * destinationFormat->_bytesPerPixel;

	for (uint32 row = 0; row < pixmap->_height; ++row) {
		const uint32 *sourceRow = static_cast<const uint32 *>(converted->getBasePtr(0, (int)((uint64)row * converted->h / pixmap->_height)));
		for (uint32 column = 0; column < pixmap->_width; ++column) {
			uint8 alpha;
			uint8 red;
			uint8 green;
			uint8 blue;

			converted->format.colorToARGB(sourceRow[(uint64)column * converted->w / pixmap->_width], alpha, red, green, blue);

			float color[4] = { (float)((double)red / 255.0), (float)((double)green / 255.0), (float)((double)blue / 255.0), 1.0f };

			destinationFormat->packColor(pixels + row * pitch + column * destinationFormat->_bytesPerPixel, color);
		}
	}

	pixmap->unlock(0, -1);
	converted->free();
	delete converted;
	return true;
}

SaveManager::SaveManager(ZeroComicoEngine *owner) : _engine(owner) {
}

void SaveManager::update() {
	ZeroComicoEngine *game = _engine;
	SaveGame *saveGame = game->_saveGame;
	World *world = &game->_world;

	if (game->_loadState == 2) {
		SaveHeader header;

		game->_loadState = 3;

		Common::String fileName = game->getSaveFileName(game->_pendingSaveFileName);

		saveGame->readHeader(fileName.c_str(), &header, 0);

		if (!header._valid) {
			setStatusMessage(game, "Not a valid save file!");
		} else if (scumm_stricmp(header._mainPlace, game->_mainplaceName) != 0) {
			game->_mainplaceChangePending = 1;
			Common::strlcpy(game->_pendingMainplaceName, header._mainPlace, sizeof(game->_pendingMainplaceName));
			game->_loadState = 1;
		} else {
			loadAndEnterRoom(game, fileName.c_str());
		}
	}

	if (game->_namedSaveRequested) {
		Common::String fileName = game->getSaveFileName(game->_pendingSaveFileName);
		if (game->_busyThisTick) {
			setStatusMessage(game, "Can't save now!");
		} else {
			saveGame->save(fileName.c_str());
		}

		game->_namedSaveRequested = 0;
	}

	if (world->_menuInterface && !world->_menuInterface->_isOpen) {
		if (game->_loadSlotRequested) {
			SaveHeader header;
			Common::String fileName = game->getSaveStateName(game->_saveSlotIndex);

			saveGame->readHeader(fileName.c_str(), &header, 0);

			if (!header._valid) {
				setStatusMessage(game, "Not a valid save file!");
			} else if (scumm_stricmp(header._mainPlace, game->_mainplaceName) != 0) {
				game->_mainplaceChangePending = 1;
				Common::strlcpy(game->_pendingMainplaceName, header._mainPlace, sizeof(game->_pendingMainplaceName));
				game->_loadState = 1;
				Common::strlcpy(game->_pendingSaveFileName, SaveGame::slotName(game->_saveSlotIndex).c_str(), sizeof(game->_pendingSaveFileName));
			} else {
				loadAndEnterRoom(game, fileName.c_str());
			}

			game->_loadSlotRequested = 0;
		}

		if (game->_saveSlotRequested) {
			Common::String fileName = game->getSaveStateName(game->_saveSlotIndex);
			if (game->_busyThisTick) {
				setStatusMessage(game, "Can't to save now!");
			} else {
				saveGame->save(fileName.c_str());
			}

			game->_saveSlotRequested = 0;
		}
	}
}

int SaveManager::writeMainplaceIndex(const char *fileName, const char *mainplaceText) {
	int32 index = 0;
	const char *const *name = kMainplaceNames;
	while (*name && scumm_stricmp(mainplaceText, *name) != 0) {
		++index;
		++name;
	}

	if (!*name) {
		index = 1;
	}

	Common::OutSaveFile *file = g_system->getSavefileManager()->openForSaving(_engine->getSaveFileName(fileName), false);
	if (!file) {
		return 0;
	}

	file->writeSint32LE(index);
	file->finalize();

	bool failed = file->err();

	delete file;
	return failed ? 0 : 1;
}

const char *SaveManager::readMainplaceIndex(const char *fileName, int *index) {
	*index = 0;

	Common::InSaveFile *file = g_system->getSavefileManager()->openForLoading(_engine->getSaveFileName(fileName));
	if (!file) {
		return nullptr;
	}

	int32 value = file->readSint32LE();
	bool complete = !file->eos();

	delete file;

	if (complete) {
		*index = value;
	}

	if (*index < 0 || *index >= kMainplaceCount) {
		warning("SaveManager::readMainplaceIndex(): the main place index %d is out of range", *index);

		return nullptr;
	}

	return kMainplaceNames[*index];
}

bool SaveManager::isStateStable() const {
	const World *world = &_engine->_world;
	if (!world->_mainCharacter || !world->_currentRoom || !world->_scene) {
		return false;
	}

	if (_engine->_mainplaceChangePending || _engine->_loadState || _engine->_loadSlotRequested || _engine->_saveSlotRequested || _engine->_namedSaveRequested) {
		return false;
	}

	if (world->_menuInterface && (world->_menuInterface->_isOpen || world->_menuInterface->_disabled)) {
		return false;
	}

	if (world->_mainCharacter->_state == kStateOperating || world->_mainCharacter->_currentDialog) {
		return false;
	}

	if (_engine->_cutRunningPrevTick || _engine->_portalsEnabled != 1 || _engine->_combatMusicActive) {
		return false;
	}

	return !world->_mainCharacter->_interfaceObject || !world->_mainCharacter->_interfaceObject->_isOpen;
}

bool SaveManager::isResizeSafe() const {
	const World *world = &_engine->_world;

	if (_engine->_cutRunningPrevTick && world->_mainCharacter && world->_currentRoom && world->_scene && !_engine->_mainplaceChangePending && !_engine->_loadState && !_engine->_loadSlotRequested && !_engine->_saveSlotRequested && !_engine->_namedSaveRequested) {
		return true;
	}

	return isStateStable();
}

bool SaveManager::requestLoad(int slot) {
	if (slot < 0 || slot >= SaveGame::kSlotCount) {
		return false;
	}

	SaveHeader header;

	_engine->_saveGame->readHeader(_engine->getSaveStateName(slot).c_str(), &header, 0);

	if (!header._valid) {
		setStatusMessage(_engine, "Not a valid save file!");

		return false;
	}

	Common::strlcpy(_engine->_pendingSaveFileName, SaveGame::slotName(slot).c_str(), sizeof(_engine->_pendingSaveFileName));

	if (_engine->_world._mainCharacter) {
		_engine->_loadState = 2;
		return true;
	}

	_engine->_mainplaceChangePending = 1;
	Common::strlcpy(_engine->_pendingMainplaceName, header._mainPlace, sizeof(_engine->_pendingMainplaceName));
	_engine->_loadState = 1;
	return true;
}

} // End of namespace ZeroComico
