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

namespace {

const int kMainplaceCount = 6;
const char *const kMainplaceNames[kMainplaceCount + 1] = { "Mp0", "Mp1", "Mp2", "Mp3", "Mp4", "Mp5", nullptr };
const char *const kMainplaceTitles[kMainplaceCount] = {
	"Intro",
	"Tre uomini e un' astronave",
	"L' isola dei Bulgari",
	"Chiedimi se sono un pirata",
	"Tel chi l' alienun",
	"La piramide di Pdor..."
};

const float kPausedTimeScale = 0.0f;
const float kRunningTimeScale = 70.0f;
const int kStatusMessageFrames = 140;
const uint32 kMaxSaveTextSize = 64 * 1024 * 1024;
const int32 kMaxEntityTableSize = 1 << 20;
const uint32 kJfxHeaderSize = 12;
const uint32 kTgaHeaderSize = 18;
const int kTgaDescriptorTopLeft = 0x20;
const int kLayerKindPixmap = 3;
const int kLayerLookupPixmap = 9;
const int kStateOperating = 29;
const int16 kThumbnailWidth = 160;
const int16 kThumbnailHeight = 120;
const int kCameraFieldOfView = 1111490560;
const int kMatrixMode = 3;
const int kFogProperty = 5;
const int kLoopingAnimStatus = 4;

const int kEntityKindCamera = 1;
const int kEntityKindLight = 2;
const int kEntityKindTarget = 4;

const int kNttFlagMesh = 2;
const int kNttFlagOverlay = 4;
const int kNttFlagBody = 0x10;
const int kNttFlagShown = 0x20;
const int kCameraFlagQuery = 327680;

const int kStateStanding = 2;
const int kStateWalking = 10;
const int kStateRunning = 11;
const int kStatePathWalking = 88;

bool isFiniteNumber(float value) {
	return value == value && value - value == 0.0f;
}

void setStatusMessage(ZeroComicoEngine *game, const char *text) {
	Common::strlcpy(game->statusMessage, text, sizeof(game->statusMessage));
	game->statusMessageFrames = kStatusMessageFrames;
}

bool readSaveText(const char *fileName, Common::Array<byte> &text, uint32 *length) {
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

bool readHeaderToken(TextStream *stream, char *destination) {
	int32 result = stream->getToken(destination);
	if (result < 0) {
		warning("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

void copyHeaderField(char *destination, size_t size, const char *source, const char *fieldName) {
	if (strlen(source) >= size) {
		warning("SaveGame::readHeader(): the %s field of the save is longer than %u characters", fieldName, (uint32)(size - 1));
	}

	Common::strlcpy(destination, source, size);
}

void refreshCharacterPositions(World *world) {
	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *character = static_cast<Character *>(node);
		if (character->animSet && character->entity) {
			Vec3 position;

			character->entity->getVector(&position, 0);
			character->position = position;
			character->snapshotPosition = position;
			character->lastGoodPosition = position;
			character->tickStartPosition = position;
		}
	}
}

Entity *findTableEntity(Entity **table, int32 count, int32 index) {
	if (!table || index < 0 || index >= count) {
		warning("SaveGame::load(): entity index %d is not in the entity table", index);

		return nullptr;
	}

	return table[index];
}

void loadAndEnterRoom(ZeroComicoEngine *game, const char *fileName) {
	World *world = &game->world;

	game->saveGame->load(fileName, 0);

	if (!world->mainCharacter || !world->mainCharacter->room) {
		warning("SaveManager::update(): the loaded game has no room for the main character");

		return;
	}

	world->mainCharacter->setPlace(world->mainCharacter->room);
	world->enterRoom(world->mainCharacter->room, 0);
}

} // End of anonymous namespace

SaveHeader::SaveHeader() : valid(0) {
	mainPlace[0] = 0;
	image[0] = 0;
	date[0] = 0;
}

SaveGame::SaveGame(ZeroComicoEngine *owner) : engine(owner), saveStream(nullptr), _ownContext(nullptr) {
}

SaveGame::~SaveGame() {
	delete saveStream;
	saveStream = nullptr;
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
	if (engine) {
		return engine->textContext;
	}

	if (!_ownContext) {
		_ownContext = new TextStreamContext(nullptr);
	}

	return _ownContext;
}

bool SaveGame::readToken(TextStream *stream, char *destination) {
	int32 result = stream->getToken(destination);
	if (result < 0) {
		engine->debugLog->logError("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

int SaveGame::openForWrite(const char *) {
	delete saveStream;
	saveStream = new Common::MemoryWriteStreamDynamic(DisposeAfterUse::YES);
	return 1;
}

int SaveGame::writeToken(const char *token) {
	saveStream->writeString(token);
	return writeSpace();
}

int SaveGame::writeNewline() {
	saveStream->writeByte('\n');
	return 1;
}

int SaveGame::writeSpace() {
	saveStream->writeByte(' ');
	return 1;
}

int SaveGame::writeInts(const int32 *values, int count) {
	for (int i = 0; i < count; ++i) {
		saveStream->writeString(Common::String::format("%d ", values[i]));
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

		saveStream->writeString(Common::String::format("%f ", (double)value));
	}

	return count;
}

int SaveGame::writeThreads(ScriptInstruction **table, int tableFlag) {
	int result = 0;

	for (int i = 0; i < ScriptEngine::kMaxThreads; ++i) {
		ScriptInstruction *instr = table[i];
		if (instr) {
			ScriptCode *script = instr->script;
			if (!script) {
				warning("SaveGame::writeThreads(): thread %d has no script", i);
			} else {
				int32 index = 0;
				ScriptInstruction *cursor = script->first;
				while (cursor && cursor != instr) {
					cursor = cursor->next;
					++index;
				}

				if (cursor) {
					int32 compileId = script->compileId;

					writeToken("Thread:");
					writeInts(&tableFlag, 1);
					writeInts(&compileId, 1);
					writeInts(&index, 1);
					writeToken(instr->command->name);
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
	if (!saveStream) {
		return 0;
	}

	int result = writeCompressed((uint32)saveStream->size(), saveStream->getData(), fileName);

	delete saveStream;
	saveStream = nullptr;
	return result;
}

int SaveGame::restoreThread(ScriptInstruction **table, int scriptId, int index, const char *commandName) {
	ScriptEngine *scriptEngine = engine->scriptEngine;
	if (scriptEngine->compileId <= scriptId) {
		return 0;
	}

	if (scriptId < 0 || scriptId >= ScriptEngine::kMaxCompileIds) {
		warning("SaveGame::restoreThread(): script id %d is out of range", scriptId);

		return 0;
	}

	ScriptCode *script = scriptEngine->compileIdTable[scriptId];
	if (!script) {
		return 0;
	}

	ScriptInstruction *instr = script->first;

	for (int i = 0; i < index; ++i) {
		if (!instr) {
			return 0;
		}

		instr = instr->next;
	}

	if (!instr) {
		return 0;
	}

	if (scumm_stricmp(commandName, instr->command->name) != 0) {
		return 0;
	}

	scriptEngine->forkThread(instr, table, script->last);
	return 1;
}

int SaveGame::save(const char *fileName) {
	ZeroComicoEngine *game = engine;
	World *world = &game->world;
	Scene *scene = world->scene;
	Room *currentRoom = world->currentRoom;
	if (!scene || !currentRoom) {
		warning("SaveGame::save(): no scene or room is loaded");

		return 0;
	}

	game->lucifer->setTimeScale(kPausedTimeScale);
	openForWrite(fileName);

	if (world->pendingCameraBody) {
		currentRoom->cameraEntity = world->pendingCameraBody;
		world->pendingCameraBody = nullptr;
	}

	bool complete = world->currentCameraEntity && currentRoom->spotCameraEntity;
	for (NamedNode *node = world->rooms.first; node && complete; node = node->next) {
		complete = static_cast<Room *>(node)->cameraEntity != nullptr;
	}

	if (!complete) {
		warning("SaveGame::save(): the game has no camera to save");
		delete saveStream;
		saveStream = nullptr;
		game->lucifer->setTimeScale(kRunningTimeScale);
		return 0;
	}

	writeToken("GmmeSaveGameFile");
	writeNewline();
	writeToken("Image: \"none\"");
	writeNewline();
	writeToken("MainPlace:");
	writeToken(game->mainplaceName);

	TimeDate now;

	g_system->getTimeAndDate(now);

	Common::String dateText = Common::String::format("\"%02d/%02d/%02d %02d:%02d ", now.tm_mday, now.tm_mon + 1, (now.tm_year + 1900) % 100, now.tm_hour, now.tm_min);

	for (int i = 0; kMainplaceNames[i]; ++i) {
		if (scumm_stricmp(game->mainplaceName, kMainplaceNames[i]) == 0) {
			dateText += kMainplaceTitles[i];
			break;
		}
	}

	dateText += "\"";
	writeToken("Date:");
	writeToken(dateText.c_str());
	writeNewline();

	EntitySet *entities = &scene->entities;

	entities->beginIterate(0, nullptr);
	writeToken("NttTable:");

	int32 liveCount = entities->liveCount;

	writeInts(&liveCount, 1);

	int32 entityIndex = 0;

	for (Entity *entity = entities->next(); entity; entity = entities->next()) {
		writeToken(entity->getName());
		entity->saveIndex = entityIndex;
		++entityIndex;
	}

	writeNewline();

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *character = static_cast<Character *>(node);
		int32 flagsValue = (int32)character->flags;

		writeToken("CharacterState:");
		writeToken(character->name);

		if (character->animSet && character->entity) {
			writeToken(character->animSet->name);
		} else {
			writeToken("none");
		}

		if (character->room) {
			writeToken(character->room->name);
		} else {
			writeToken("none");
		}

		writeFloats(&character->energy, 1);
		writeInts(&character->state, 1);
		writeInts(&flagsValue, 1);
		writeInts(&character->specialStandbyIndex, 1);
		writeInts(&character->sensorAnimIndex, 1);
		writeNewline();
	}

	for (NamedNode *characterNode = world->characters.first; characterNode; characterNode = characterNode->next) {
		Character *character = static_cast<Character *>(characterNode);
		for (NamedNode *objectNode = character->objects.first; objectNode; objectNode = objectNode->next) {
			GameObject *object = static_cast<GameObject *>(objectNode);
			int32 objectFlags = (int32)object->flags;

			writeToken("Obj:");
			writeToken(character->name);
			writeToken(object->name);
			writeInts(&objectFlags, 1);
			writeInts(&object->state, 1);
			writeNewline();
		}
	}

	for (NamedNode *characterNode = world->characters.first; characterNode; characterNode = characterNode->next) {
		Character *character = static_cast<Character *>(characterNode);
		for (NamedNode *dialogNode = character->dialogs.first; dialogNode; dialogNode = dialogNode->next) {
			Dialog *dialog = static_cast<Dialog *>(dialogNode);
			for (NamedNode *answerNode = dialog->answers.first; answerNode; answerNode = answerNode->next) {
				DialogAnswer *answer = static_cast<DialogAnswer *>(answerNode);

				writeToken("Dial:");
				writeToken(character->name);
				writeToken(dialog->name);
				writeToken(answer->name);
				writeInts(&answer->flags, 1);
				writeNewline();
			}
		}
	}

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *character = static_cast<Character *>(node);
		if (character->interfaceObject) {
			for (int i = 0; i < character->inventory.itemCount; ++i) {
				GameObject *item = character->inventory.items[i];
				if (!item) {
					warning("SaveGame::save(): inventory slot %d of %s is empty", i, character->name);
				} else {
					writeToken("ObjInInv:");
					writeToken(character->name);
					writeToken(item->name);
					writeNewline();
				}
			}
		}
	}

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *character = static_cast<Character *>(node);
		Interface *interfaceObject = character->interfaceObject;
		if (interfaceObject) {
			writeToken("Interface:");
			writeToken(character->name);
			writeInts(&interfaceObject->state, 1);
			writeFloats(&interfaceObject->angleStep, 1);
			writeFloats(&interfaceObject->startAngle, 1);
			writeInts(&interfaceObject->centerIndex, 1);
			writeInts(&character->inventory.selectedCount, 1);
			writeNewline();
		}
	}

	for (NamedNode *node = world->rooms.first; node; node = node->next) {
		Room *room = static_cast<Room *>(node);
		if (room->currentMap) {
			int32 mapIndex = (int32)(room->currentMap - room->maps);

			writeToken("SetMap:");
			writeToken(room->name);
			writeInts(&mapIndex, 1);
			writeNewline();
		}
	}

	for (NamedNode *node = world->rooms.first; node; node = node->next) {
		Room *room = static_cast<Room *>(node);

		writeToken("BackgroundSet:");
		writeToken(room->name);

		if (room->backgroundSet) {
			EntitySet *set = room->backgroundSet;
			int32 setCount = set->liveCount;

			writeInts(&setCount, 1);
			set->beginIterate(0, nullptr);

			for (Entity *entity = set->next(); entity; entity = set->next()) {
				writeInts(&entity->saveIndex, 1);
			}
		}

		writeToken(room->cameraEntity->getName());
		writeNewline();
	}

	for (NamedNode *roomNode = world->rooms.first; roomNode; roomNode = roomNode->next) {
		Room *room = static_cast<Room *>(roomNode);
		for (NamedNode *portalNode = room->portals.first; portalNode; portalNode = portalNode->next) {
			Portal *portal = static_cast<Portal *>(portalNode);

			writeToken("PortalSet:");
			writeToken(room->name);
			writeToken(portal->name);
			writeInts(&portal->crossed, 1);

			if (portal->set) {
				EntitySet *set = portal->set;
				int32 setCount = set->liveCount;

				writeInts(&setCount, 1);
				set->beginIterate(0, nullptr);

				for (Entity *entity = set->next(); entity; entity = set->next()) {
					writeInts(&entity->saveIndex, 1);
				}
			}

			writeNewline();
		}
	}

	writeToken("Disabled:");
	writeInts(&world->disableChangeOfWeapon, 1);
	writeInts(&game->interfaceDisabled, 1);
	writeToken("Disabled1:");
	writeInts(&game->combatMusicDisabled, 1);
	writeNewline();
	writeToken("SetCurrentCameraMode:");
	writeInts(&world->currentCameraMode, 1);
	writeInts(&world->currentCameraModeArg, 1);
	writeToken(world->currentCameraEntity->getName());

	Vec3 spotVector;

	currentRoom->spotCameraEntity->getVector(&spotVector, 0);
	writeFloats(&spotVector.x, 3);
	currentRoom->spotCameraEntity->getVector(&spotVector, 1);
	writeFloats(&spotVector.x, 3);
	writeNewline();

	for (NamedNode *node = world->variables.first; node; node = node->next) {
		const char *prefix = NamedNode::namePrefix(node->name);
		if (scumm_stricmp(prefix, "if_") != 0) {
			writeToken("Var:");
			writeToken(node->name);
			writeFloats(&static_cast<ScriptVariable *>(node)->value, 1);
			writeNewline();
		}
	}

	for (NamedNode *node = world->arrays.first; node; node = node->next) {
		ScriptArray *array = static_cast<ScriptArray *>(node);
		int32 elementCount = array->count;

		writeToken("Array:");
		writeToken(array->name);
		writeInts(&elementCount, 1);

		for (int i = 0; i < elementCount; ++i) {
			writeFloats(&array->elements[i].value, 1);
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
			writeInts(&entity->saveIndex, 1);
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

			if (entity->queryState((char)kNttFlagBody) && entity->kind != kEntityKindTarget) {
				if (entity->kind == kEntityKindCamera || entity->kind == kEntityKindLight) {
					Vec3 source;
					Vec3 target;

					entity->getVector(&source, 0);
					entity->getVector(&target, 1);
					writeFloats(&source.x, 3);
					writeFloats(&target.x, 3);
				} else {
					Vec3 position;
					Vec3 scale;
					Matrix3 matrix;

					entity->getVector(&position, 0);
					entity->getMatrix(&matrix);
					entity->getPosition(&scale);
					writeFloats(&position.x, 3);

					for (int row = 0; row < 3; ++row) {
						for (int column = 0; column < 3; ++column) {
							writeFloats(&matrix.m[3 * row + column], 1);
						}
					}

					writeFloats(&scale.x, 3);
				}

				if (entity->kind == kEntityKindCamera) {
					int32 cameraFlag = entity->testFlag(kCameraFlagQuery);
					Vec3 fog;

					writeInts(&cameraFlag, 1);
					entity->getPositionInto(kFogProperty, &fog);
					writeFloats(&fog.x, 1);
					writeFloats(&fog.y, 1);
				}
			}

			writeNewline();
		}
	}

	writeNewline();
	writeToken("InithCharacters");
	writeNewline();

	for (NamedNode *node = world->characters.first; node; node = node->next) {
		Character *character = static_cast<Character *>(node);

		writeToken("CharacterY:");
		writeToken(character->name);
		writeFloats(&character->position.y, 1);
		writeFloats(&character->combatVector.y, 1);
		writeNewline();
	}

	writeThreads(game->scriptEngine->normalThreads, 0);
	writeThreads(game->scriptEngine->renderThreads, 1);
	writeToken("Music: ");
	game->audioManager->saveState(saveStream);
	writeNewline();
	writeToken("End.");

	int result = compressFile(fileName);

	game->lucifer->setTimeScale(kRunningTimeScale);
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
			header->valid = 1;
		} else if (scumm_stricmp(token, "MainPlace:") == 0) {
			if (!readHeaderToken(&stream, value)) {
				return 0;
			}

			copyHeaderField(header->mainPlace, sizeof(header->mainPlace), value, "main place");
		} else if (scumm_stricmp(token, "Image:") == 0) {
			if (!readHeaderToken(&stream, value)) {
				return 0;
			}

			copyHeaderField(header->image, sizeof(header->image), value, "image");
		} else if (scumm_stricmp(token, "Date:") == 0) {
			if (!readHeaderToken(&stream, value)) {
				return 0;
			}

			copyHeaderField(header->date, sizeof(header->date), value, "date");
		}
	}

	stream.close();
	return 1;
}

int SaveGame::load(const char *fileName, int fromMemory) {
	ZeroComicoEngine *game = engine;
	World *world = &game->world;
	Scene *scene = world->scene;
	Common::Array<byte> data;
	const char *text = fileName;
	int32 length = -1;

	game->lucifer->setTimeScale(kPausedTimeScale);

	if (!fromMemory) {
		uint32 size = 0;
		if (!readSaveText(fileName, data, &size)) {
			game->debugLog->logError("e3d: Cant open %s file!", fileName);
			game->lucifer->setTimeScale(kRunningTimeScale);
			return 0;
		}

		text = (const char *)data.data();
		length = (int32)size;
	}

	TextStream stream(game->textContext);
	char token[TextStream::kTokenBufferSize];
	char name[TextStream::kTokenBufferSize];
	Entity **entityTable = nullptr;
	int32 entityCount = 0;
	bool finished = false;
	bool failed = false;
	bool positionsRead = false;

	stream.openMemory(text, length);
	scene->resetTransient();
	clearThreadTable(game->scriptEngine->normalThreads);
	clearThreadTable(game->scriptEngine->renderThreads);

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

			if (entity && (nttFlags & kNttFlagBody) && entity->kind != kEntityKindTarget) {
				if (entity->kind == kEntityKindCamera || entity->kind == kEntityKindLight) {
					Vec3 source;
					Vec3 target;

					stream.readFloat(&source.x, 0);
					stream.readFloat(&source.y, 0);
					stream.readFloat(&source.z, 0);
					stream.readFloat(&target.x, 0);
					stream.readFloat(&target.y, 0);
					stream.readFloat(&target.z, 0);
					entity->setVector(&source, 0);
					entity->setVector(&target, 1);

					if (entity->kind == kEntityKindCamera) {
						int32 cameraFlag = 0;
						Vec3 fog;

						stream.readInt(&cameraFlag, 0);
						stream.readFloat(&fog.x, 0);
						stream.readFloat(&fog.y, 0);
						entity->setFlag(kCameraFlagQuery, cameraFlag);
						entity->setPropertyXY(kFogProperty, fog.x, fog.y);
					}
				} else {
					stream.readFloat(&position.x, 0);
					stream.readFloat(&position.y, 0);
					stream.readFloat(&position.z, 0);

					for (int i = 0; i < 9; ++i) {
						stream.readFloat(&matrix.m[i], 0);
					}

					stream.readFloat(&scale.x, 0);
					stream.readFloat(&scale.y, 0);
					stream.readFloat(&scale.z, 0);
					entity->setMatrix(kMatrixMode, &matrix);
				}
			}

			if (entity) {
				entity->playAnim(animIndex, animStatus == kLoopingAnimStatus ? 1 : 0);
				entity->advanceAnimation(animTime);
				entity->setVisibility((char)kNttFlagMesh, nttFlags & kNttFlagMesh);
				entity->setVisibility((char)kNttFlagOverlay, nttFlags & kNttFlagOverlay);
			}

			if (entity && (nttFlags & kNttFlagBody) && entity->kind != kEntityKindTarget && entity->kind != kEntityKindCamera && entity->kind != kEntityKindLight) {
				entity->setVector(&position, 0);
				entity->setPosition(scale.x, scale.y, scale.z, 0);
			}
		} else if (scumm_stricmp(token, "BackgroundSet:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->rooms.find(name));
			if (!room) {
				game->debugLog->logError("Non trovo la room %s per caricare gioco", name);
			} else {
				int32 setCount = 0;

				stream.readInt(&setCount, 0);

				if (room->backgroundSet) {
					room->backgroundSet->clear();
				} else {
					warning("SaveGame::load(): room %s has no background set", room->name);
				}

				for (int i = 0; i < setCount; ++i) {
					int32 tableIndex = 0;

					stream.readInt(&tableIndex, 0);

					Entity *entity = findTableEntity(entityTable, entityCount, tableIndex);
					if (!entity) {
						game->debugLog->logError("Non trovo l'entita' %s per inserirla nel background della room %s", name, room->name);
					} else if (room->backgroundSet) {
						room->backgroundSet->add(entity);
					}
				}

				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				Entity *camera = scene->findEntity(name);
				if (camera) {
					room->cameraEntity = camera;
				}
			}
		} else if (scumm_stricmp(token, "PortalSet:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->rooms.find(name));
			if (!room) {
				game->debugLog->logError("Non trovo la room %s per caricare gioco", name);
			}

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Portal *portal = nullptr;

			if (room) {
				portal = static_cast<Portal *>(room->portals.find(name));
				if (!portal) {
					game->debugLog->logError("Non trovo il portale %s nella room %s per caricare il gioco", name, room->name);
				}
			}

			int32 crossed = 0;
			int32 setCount = 0;

			stream.readInt(&crossed, 0);
			stream.readInt(&setCount, 0);

			if (portal) {
				portal->crossed = crossed;
				if (portal->set) {
					portal->set->clear();
				} else {
					warning("SaveGame::load(): portal %s has no visibility set", portal->name);
				}
			} else {
				warning("SaveGame::load(): the portal of the PortalSet record is missing");
			}

			for (int i = 0; i < setCount; ++i) {
				int32 tableIndex = 0;

				stream.readInt(&tableIndex, 0);

				Entity *entity = findTableEntity(entityTable, entityCount, tableIndex);
				if (!entity) {
					game->debugLog->logError("Non trovo l'entita' %s nel set di visibilita' del portale %s della room %s", name, portal ? portal->name : "", room ? room->name : "");
				} else if (portal && portal->set) {
					portal->set->add(entity);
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
					game->debugLog->logError("Non trovo l'entita' %s ", name);
				}
			}
		} else if (scumm_stricmp(token, "End.") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "Disabled:") == 0) {
			stream.readInt(&world->disableChangeOfWeapon, 0);
			stream.readInt(&game->interfaceDisabled, 0);
		} else if (scumm_stricmp(token, "Disabled1:") == 0) {
			stream.readInt(&game->combatMusicDisabled, 0);
		} else if (scumm_stricmp(token, "Music:") == 0) {
			game->audioManager->loadState(&stream);
		} else if (scumm_stricmp(token, "GmmeSaveGameFile") == 0) {
			for (NamedNode *node = world->characters.first; node; node = node->next) {
				Character *character = static_cast<Character *>(node);
				if (character->interfaceObject) {
					character->inventory.itemCount = 0;
					character->inventory.selectedCount = 0;
					character->interfaceObject->centerIndex = 0;
				}
			}
		} else if (scumm_stricmp(token, "StartPosition:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->characters.find(name));

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->rooms.find(name));
			Vec3 position;
			Matrix3 matrix;
			bool placed = character && room && character->entity;
			if (placed) {
				character->room = room;
				character->setPlace(room);
				world->enterRoom(room, 0);

				if (world->currentRoom) {
					scene->setCamera(world->currentRoom->cameraEntity, kCameraFieldOfView);
				}
			} else {
				warning("SaveGame::load(): the character or room of a StartPosition record is missing");
			}

			stream.readFloat(&position.x, 0);
			stream.readFloat(&position.y, 0);
			stream.readFloat(&position.z, 0);

			for (int i = 0; i < 9; ++i) {
				stream.readFloat(&matrix.m[i], 0);
			}

			if (placed) {
				character->entity->setVector(&position, 0);
				character->position = position;
				character->snapshotPosition = position;
				character->lastGoodPosition = position;
				character->tickStartPosition = position;
				character->entity->setMatrix(kMatrixMode, &matrix);
			}
		} else if (scumm_stricmp(token, "CharacterY:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->characters.find(name));
			float value = 0.0f;

			stream.readFloat(&value, 0);

			if (character) {
				character->position.y = value;
			}

			stream.readFloat(&value, 0);

			if (character) {
				character->combatVector.y = value;
			}
		} else if (scumm_stricmp(token, "CharacterState:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->characters.find(name));
			if (!character) {
				warning("SaveGame::load(): a CharacterState record names the missing character %s", name);
			}

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			if (character && scumm_stricmp(name, "none") != 0) {
				AnimSet *animSet = static_cast<AnimSet *>(character->animSets.find(name));
				if (animSet && animSet != character->animSet) {
					character->lastStepKey = -1;
					character->entity->setStateFlag(1, 1);

					if (!character->setAnimSet(animSet)) {
						game->debugLog->logError("Can't set new animset %s for character %s", animSet->name, character->name);
					}

					character->idleTicks = 0;
					character->entity->getVector(&character->tickStartPosition, 0);
					character->entity->playAnim(character->slots->animIndex[0], 0);
					character->state = 0;
				}
			}

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			if (scumm_stricmp(name, "none") != 0) {
				Room *room = static_cast<Room *>(world->rooms.find(name));
				if (!room) {
					game->debugLog->logError("Non trovo la stanza %s per caricare gioco", name);
				}

				if (character && room) {
					character->room = room;
					character->setPlace(room);

					if (character == world->mainCharacter) {
						world->enterRoom(room, 0);
					}

					if (game->portalsEnabled) {
						game->cameraSystem->updateVisibleZones();
					}
				}
			}

			float energyValue = 0.0f;
			int32 stateValue = 0;
			int32 flagsValue = 0;
			int32 standbyValue = 0;
			int32 sensorValue = 0;

			if (character) {
				energyValue = character->energy;
				stateValue = character->state;
				flagsValue = (int32)character->flags;
				standbyValue = character->specialStandbyIndex;
				sensorValue = character->sensorAnimIndex;
			}

			stream.readFloat(&energyValue, 0);
			stream.readInt(&stateValue, 0);

			if (stateValue == kStatePathWalking) {
				stateValue = 0;
			}

			if (character && (stateValue == kStateWalking || stateValue == kStateRunning || stateValue == kStateStanding)) {
				character->entity->playAnim(character->slots->animIndex[0], 0);
				stateValue = 0;
				character->lastStepKey = -1;
			}

			stream.readInt(&flagsValue, 0);
			stream.readInt(&standbyValue, 0);
			stream.readInt(&sensorValue, 0);

			if (character) {
				character->energy = energyValue;
				character->state = stateValue;
				character->flags = (uint32)flagsValue;
				character->specialStandbyIndex = standbyValue;
				character->sensorAnimIndex = sensorValue;
				character->sayCount = 0;
				character->sayTicks = 0;
			}
		} else if (scumm_stricmp(token, "Obj:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->characters.find(name));
			if (!character) {
				game->debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				GameObject *object = world->mainCharacter->findObject(name);
				if (!object) {
					game->debugLog->logError("Cant Find obj %s", name);
				} else {
					int32 value = 0;

					stream.readInt(&value, 0);
					object->flags = (uint32)value;
					stream.readInt(&value, 0);
					object->state = value;
				}
			}
		} else if (scumm_stricmp(token, "Interface:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->characters.find(name));
			if (!character) {
				game->debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				Interface *interfaceObject = character->interfaceObject;
				int32 discarded = 0;
				int32 stateValue = 0;
				float angleStep = 0.0f;
				float startAngle = 0.0f;
				int32 centerIndex = 0;

				if (interfaceObject) {
					stateValue = interfaceObject->state;
					angleStep = interfaceObject->angleStep;
					startAngle = interfaceObject->startAngle;
					centerIndex = interfaceObject->centerIndex;
				} else {
					warning("SaveGame::load(): character %s has no interface", character->name);
				}

				stream.readInt(&stateValue, 0);
				stream.readFloat(&angleStep, 0);
				stream.readFloat(&startAngle, 0);
				stream.readInt(&centerIndex, 0);
				stream.readInt(&discarded, 0);

				if (interfaceObject) {
					interfaceObject->state = stateValue;
					interfaceObject->angleStep = angleStep;
					interfaceObject->startAngle = startAngle;
					interfaceObject->centerIndex = centerIndex;
				}
			}
		} else if (scumm_stricmp(token, "SetCurrentCameraMode:") == 0) {
			int32 mode = 0;

			stream.readInt(&mode, 0);
			stream.readInt(&world->currentCameraModeArg, 0);

			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Entity *camera = scene->findEntity(name);
			if (camera) {
				world->currentCameraEntity = camera;
			}

			Room *currentRoom = world->currentRoom;
			Vec3 vector;

			if (currentRoom) {
				world->pendingCameraBody = currentRoom->cameraEntity;
			}

			stream.readFloat(&vector.x, 0);
			stream.readFloat(&vector.y, 0);
			stream.readFloat(&vector.z, 0);
			world->cameraChangedFlag = 1;

			if (currentRoom && currentRoom->spotCameraEntity) {
				currentRoom->spotCameraEntity->setVector(&vector, 0);
			} else {
				warning("SaveGame::load(): the current room has no spot camera");
			}

			stream.readFloat(&vector.x, 0);
			stream.readFloat(&vector.y, 0);
			stream.readFloat(&vector.z, 0);

			if (currentRoom && currentRoom->spotCameraEntity) {
				currentRoom->spotCameraEntity->setVector(&vector, 1);
			}

			if (currentRoom) {
				world->updateCamera(world->mainCharacter, mode);
			}
		} else if (scumm_stricmp(token, "Dial:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->characters.find(name));
			if (!character) {
				game->debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				Dialog *dialog = static_cast<Dialog *>(character->dialogs.find(name));
				if (!dialog) {
					game->debugLog->logError("Cant Find dialog %s", name);
				} else {
					if (!readToken(&stream, name)) {
						failed = true;
						continue;
					}

					DialogAnswer *answer = static_cast<DialogAnswer *>(dialog->answers.find(name));
					if (!answer) {
						game->debugLog->logError("Cant find choise %s in dialog %s in character %s", name, dialog->name, character->name);
					} else {
						int32 value = 0;

						stream.readInt(&value, 0);
						answer->flags = value;
					}
				}
			}
		} else if (scumm_stricmp(token, "ObjInInv:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Character *character = static_cast<Character *>(world->characters.find(name));
			if (!character) {
				game->debugLog->logError("Non trovo il character %s per caricare gioco", name);
			} else {
				if (!readToken(&stream, name)) {
					failed = true;
					continue;
				}

				GameObject *object = world->mainCharacter->findObject(name);
				if (!object) {
					game->debugLog->logError("Cant Find obj %s", name);
				} else {
					character->inventory.insertItem(object, world->mainCharacter->inventory.itemCount);
				}
			}
		} else if (scumm_stricmp(token, "SetMap:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			Room *room = static_cast<Room *>(world->rooms.find(name));
			if (!room) {
				game->debugLog->logError("Non trovo la room %s per caricare gioco", name);
			} else {
				int32 mapIndex = 0;

				stream.readInt(&mapIndex, 0);

				if (mapIndex < 0 || mapIndex >= Room::kMaxMaps) {
					warning("SaveGame::load(): map index %d of room %s is out of range", mapIndex, room->name);
				} else {
					room->currentMap = &room->maps[mapIndex];
				}
			}
		} else if (scumm_stricmp(token, "Var:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			ScriptVariable *variable = static_cast<ScriptVariable *>(world->variables.find(name));
			float value = 0.0f;

			stream.readFloat(&value, 0);

			const char *prefix = NamedNode::namePrefix(name);
			if (variable && scumm_stricmp(prefix, "if_") != 0) {
				variable->value = value;
			}
		} else if (scumm_stricmp(token, "Array:") == 0) {
			if (!readToken(&stream, name)) {
				failed = true;
				continue;
			}

			ScriptArray *array = static_cast<ScriptArray *>(world->arrays.find(name));
			int32 elementCount = 0;
			float value = 0.0f;

			stream.readInt(&elementCount, 0);

			for (int i = 0; i < elementCount; ++i) {
				stream.readFloat(&value, 0);

				if (array && i < array->count) {
					array->elements[i].value = value;
				} else if (array && i == array->count) {
					warning("SaveGame::load(): array %s holds %d values but the save has %d", array->name, array->count, elementCount);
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

			ScriptInstruction **table = game->scriptEngine->normalThreads;
			if (tableFlag) {
				table = game->scriptEngine->renderThreads;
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
		game->lucifer->setTimeScale(kRunningTimeScale);
		return 0;
	}

	if (!positionsRead) {
		refreshCharacterPositions(world);
	}

	if (world->currentRoom) {
		for (NamedNode *node = world->currentRoom->portals.first; node; node = node->next) {
			static_cast<Portal *>(node)->crossed = 0;
		}
	}

	scene->runScript("Master_Color 0 0 0 255", 0);
	scene->runScript("Master_Color_Fade_In 100", 0);
	scene->resetParticles();
	game->lucifer->setTimeScale(kRunningTimeScale);
	world->beginTimeCode.run();

	if (scumm_stricmp(game->mainplaceName, "mp9") == 0) {
		Character *mainCharacter = world->mainCharacter;
		GameObject *sword = mainCharacter->findObject("obj_spada");
		if (mainCharacter->inventory.containsItem(sword)) {
			mainCharacter->entity->setChildFlags("ban_spada", 4, 0);
		}

		GameObject *head = mainCharacter->findObject("obj_testa");
		if (mainCharacter->inventory.containsItem(head)) {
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
	if (!layer || layer->kind != kLayerKindPixmap || !layer->object) {
		return false;
	}

	E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->object);
	if (!pixmap->format) {
		warning("SaveGame::saveSnapshot(): the snapshot has no pixel format");

		return false;
	}

	E3d::PixelFormat *sourceFormat = &pixmap->format->format;
	int bits = (sourceFormat->flags & 2) != 0 ? 32 : 24;
	E3d::PixelFormat outputFormat = bits == 32 ? engine->lucifer->api->pixelFormatArgb32 : engine->lucifer->api->pixelFormatRgb24;
	uint32 width = pixmap->width;
	uint32 height = pixmap->height;
	uint32 pitch = pixmap->pitch ? pixmap->pitch : width * sourceFormat->bytesPerPixel;
	uint8 *pixels = static_cast<uint8 *>(pixmap->getBuffer(1, -1));
	if (!pixels) {
		warning("SaveGame::saveSnapshot(): the snapshot has no pixel storage");

		return false;
	}

	uint32 outputBytes = outputFormat.bytesPerPixel;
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
			const uint8 *source = pixels + row * pitch + column * sourceFormat->bytesPerPixel;

			for (uint32 i = 0; i < sourceFormat->bytesPerPixel && i < 4; ++i) {
				pixel[i] = source[i];
			}

			sourceFormat->unpackColor(color, pixel);
			outputFormat.packColor(output + (row * width + column) * outputBytes, color);
		}
	}

	pixmap->unlock(0, -1);

	Common::OutSaveFile *file = g_system->getSavefileManager()->openForSaving(engine->getSaveFileName(snapshotName(slot).c_str()), false);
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
	ScriptEngine *scriptEngine = engine->scriptEngine;
	Scene *scene = engine->world.scene;

	if (!scene) {
		return false;
	}

	if (!scriptEngine->snapshotOverlayLayer) {
		scriptEngine->snapshotOverlayLayer = scene->getLayer("overlay_snapshot", kLayerLookupPixmap, &scriptEngine->snapshotOverlayLayer);
	}

	if (!scriptEngine->screenOverlayLayer) {
		scriptEngine->screenOverlayLayer = scene->getLayer("overlay_screen", kLayerLookupPixmap, &scriptEngine->screenOverlayLayer);
	}

	if (!scriptEngine->snapshotOverlayLayer || !scriptEngine->screenOverlayLayer) {
		return false;
	}

	scriptEngine->snapshotOverlayLayer->copyFrom(scriptEngine->screenOverlayLayer);

	return saveSnapshot(scriptEngine->snapshotOverlayLayer, slot);
}

bool SaveGame::loadSnapshot(Layer *layer, int slot) {
	if (!layer || layer->kind != kLayerKindPixmap || !layer->object) {
		return false;
	}

	E3d::Pixmap *pixmap = static_cast<E3d::Pixmap *>(layer->object);
	if (!pixmap->format || !pixmap->width || !pixmap->height) {
		return false;
	}

	Common::InSaveFile *file = g_system->getSavefileManager()->openForLoading(engine->getSaveFileName(snapshotName(slot).c_str()));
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

	E3d::PixelFormat *destinationFormat = &pixmap->format->format;
	uint32 pitch = pixmap->pitch ? pixmap->pitch : pixmap->width * destinationFormat->bytesPerPixel;

	for (uint32 row = 0; row < pixmap->height; ++row) {
		const uint32 *sourceRow = static_cast<const uint32 *>(converted->getBasePtr(0, (int)((uint64)row * converted->h / pixmap->height)));
		for (uint32 column = 0; column < pixmap->width; ++column) {
			uint8 alpha;
			uint8 red;
			uint8 green;
			uint8 blue;

			converted->format.colorToARGB(sourceRow[(uint64)column * converted->w / pixmap->width], alpha, red, green, blue);

			float color[4] = { (float)((double)red / 255.0), (float)((double)green / 255.0), (float)((double)blue / 255.0), 1.0f };

			destinationFormat->packColor(pixels + row * pitch + column * destinationFormat->bytesPerPixel, color);
		}
	}

	pixmap->unlock(0, -1);
	converted->free();
	delete converted;
	return true;
}

SaveManager::SaveManager(ZeroComicoEngine *owner) : engine(owner) {
}

void SaveManager::update() {
	ZeroComicoEngine *game = engine;
	SaveGame *saveGame = game->saveGame;
	World *world = &game->world;

	if (game->loadState == 2) {
		SaveHeader header;

		game->loadState = 3;

		Common::String fileName = game->getSaveFileName(game->pendingSaveFileName);

		saveGame->readHeader(fileName.c_str(), &header, 0);

		if (!header.valid) {
			setStatusMessage(game, "Not a valid save file!");
		} else if (scumm_stricmp(header.mainPlace, game->mainplaceName) != 0) {
			game->mainplaceChangePending = 1;
			Common::strlcpy(game->pendingMainplaceName, header.mainPlace, sizeof(game->pendingMainplaceName));
			game->loadState = 1;
		} else {
			loadAndEnterRoom(game, fileName.c_str());
		}
	}

	if (game->namedSaveRequested) {
		Common::String fileName = game->getSaveFileName(game->pendingSaveFileName);
		if (game->busyThisTick) {
			setStatusMessage(game, "Can't save now!");
		} else {
			saveGame->save(fileName.c_str());
		}

		game->namedSaveRequested = 0;
	}

	if (world->menuInterface && !world->menuInterface->isOpen) {
		if (game->loadSlotRequested) {
			SaveHeader header;
			Common::String fileName = game->getSaveStateName(game->saveSlotIndex);

			saveGame->readHeader(fileName.c_str(), &header, 0);

			if (!header.valid) {
				setStatusMessage(game, "Not a valid save file!");
			} else if (scumm_stricmp(header.mainPlace, game->mainplaceName) != 0) {
				game->mainplaceChangePending = 1;
				Common::strlcpy(game->pendingMainplaceName, header.mainPlace, sizeof(game->pendingMainplaceName));
				game->loadState = 1;
				Common::strlcpy(game->pendingSaveFileName, SaveGame::slotName(game->saveSlotIndex).c_str(), sizeof(game->pendingSaveFileName));
			} else {
				loadAndEnterRoom(game, fileName.c_str());
			}

			game->loadSlotRequested = 0;
		}

		if (game->saveSlotRequested) {
			Common::String fileName = game->getSaveStateName(game->saveSlotIndex);
			if (game->busyThisTick) {
				setStatusMessage(game, "Can't to save now!");
			} else {
				saveGame->save(fileName.c_str());
			}

			game->saveSlotRequested = 0;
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

	Common::OutSaveFile *file = g_system->getSavefileManager()->openForSaving(engine->getSaveFileName(fileName), false);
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

	Common::InSaveFile *file = g_system->getSavefileManager()->openForLoading(engine->getSaveFileName(fileName));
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
	const World *world = &engine->world;
	if (!world->mainCharacter || !world->currentRoom || !world->scene) {
		return false;
	}

	if (engine->mainplaceChangePending || engine->loadState || engine->loadSlotRequested || engine->saveSlotRequested || engine->namedSaveRequested) {
		return false;
	}

	if (world->menuInterface && (world->menuInterface->isOpen || world->menuInterface->disabled)) {
		return false;
	}

	if (world->mainCharacter->state == kStateOperating || world->mainCharacter->currentDialog) {
		return false;
	}

	if (engine->cutRunningPrevTick || engine->portalsEnabled != 1 || engine->combatMusicActive) {
		return false;
	}

	return !world->mainCharacter->interfaceObject || !world->mainCharacter->interfaceObject->isOpen;
}

bool SaveManager::isResizeSafe() const {
	const World *world = &engine->world;

	if (engine->cutRunningPrevTick && world->mainCharacter && world->currentRoom && world->scene && !engine->mainplaceChangePending && !engine->loadState && !engine->loadSlotRequested && !engine->saveSlotRequested && !engine->namedSaveRequested) {
		return true;
	}

	return isStateStable();
}

bool SaveManager::requestLoad(int slot) {
	if (slot < 0 || slot >= SaveGame::kSlotCount) {
		return false;
	}

	SaveHeader header;

	engine->saveGame->readHeader(engine->getSaveStateName(slot).c_str(), &header, 0);

	if (!header.valid) {
		setStatusMessage(engine, "Not a valid save file!");

		return false;
	}

	Common::strlcpy(engine->pendingSaveFileName, SaveGame::slotName(slot).c_str(), sizeof(engine->pendingSaveFileName));

	if (engine->world.mainCharacter) {
		engine->loadState = 2;
		return true;
	}

	engine->mainplaceChangePending = 1;
	Common::strlcpy(engine->pendingMainplaceName, header.mainPlace, sizeof(engine->pendingMainplaceName));
	engine->loadState = 1;
	return true;
}

} // End of namespace ZeroComico
