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
#include "common/path.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "graphics/cursorman.h"
#include "graphics/font.h"
#include "graphics/fonts/ttf.h"
#include "image/bmp.h"

#include "zerocomico/anim_set.h"
#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/cutscene.h"
#include "zerocomico/e3d/api.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/jfx_stream.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/token_reader.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

const int kKeyDownMask = 0x80;
const int kKeyEscape = 1;
const int kKeyBackspace = 14;
const int kKeyTab = 15;
const int kKeyEnter = 28;
const int kKeyRightShift = 54;
const int kKeyHome = 199;
const int kKeyUp = 200;
const int kKeyLeft = 203;
const int kKeyRight = 205;
const int kKeyEnd = 207;
const int kKeyDown = 208;
const int kKeyInsert = 210;
const int kKeyDelete = 211;
const int kActionOperate = 1;
const int kActionSkip = 36;
const int kCameraFieldOfView = 1111490560;
const int kSlotColor = 0xFFE84C;
const int kSelectedSlotColor = 0xEB7400;
const int kSoundPlayMode = 8;
const int kSelectBlockTicks = 14;
const int kSelectResetTicks = 11000;
const int kSelectResetStep = 1000;
const int kSelectIdleTicks = 10000;
const int kCharacterCollisionFlag = 2;
const int kEntityHiddenFlag = 32;
const int kEntityFlagBodyHidden = 0x2000000;
const int kAnimStatusPlaying = 2;
const int kDisplayLockBack = 0;
const int kDisplayLockPrimary = 2;
const int kPercentLimit = 100;
const int kOverlayLayerKind = 10;
const int kMaterialLayerKind = 8;
const int kPixmapLayerKind = 9;
const int kKeepPosition = -8369672;
const uint32 kColorSpaceHigh = 0x8080;
const int kBitmapFailure = -2147467259;
const float kPercentScale = 0.0099999998f;
const char kEmptyImageName[] = "._._Empty";

int parseErrorCode(int32 tokenResult) {
	double converted = (double)(float)tokenResult;
	uint64 bits;

	memcpy(&bits, &converted, sizeof(bits));
	return (int)(uint32)bits;
}

bool readToken(TextStream *stream, char *buffer) {
	int32 result = stream->getToken(buffer);
	if (result < 0) {
		g_engine->debugLog->logError("Errore nel parsing %d", parseErrorCode(result));

		return false;
	}

	return true;
}

void copyBounded(char *destination, uint32 size, const char *source, const char *what) {
	if (strlen(source) >= size) {
		warning("%s '%s' does not fit in %u bytes", what, source, size);
	}

	Common::strlcpy(destination, source, size);
}

bool readBoundedToken(TextStream *stream, char *destination, uint32 size, const char *what) {
	char buffer[TextStream::kTokenBufferSize];

	if (!readToken(stream, buffer)) {
		return false;
	}

	copyBounded(destination, size, buffer, what);
	return true;
}

float computeAngleStep(int32 slotCount) {
	if (slotCount == 0) {
		warning("Interface: the carousel has no slots");

		return 0.0f;
	}

	float step = (float)(360.0 / (double)slotCount);

	step = (float)(step * 3.141592653589793);

	return (float)(step / 180.0);
}

void setSlotColor(Interface *carousel, int index, int color) {
	if (!carousel->slotLayers || index < 0 || index >= carousel->slotCount || !carousel->slotLayers[index]) {
		warning("Interface: slot %d has no layer", index);

		return;
	}

	carousel->slotLayers[index]->setColor(color, 0);
}

Graphics::PixelFormat toGraphicsFormat(const E3d::PixelFormat &format) {
	return Graphics::PixelFormat(format.bytesPerPixel, (uint8)format.bitCount[0], (uint8)format.bitCount[1], (uint8)format.bitCount[2], (uint8)format.bitCount[3], (uint8)format.shift[0], (uint8)format.shift[1], (uint8)format.shift[2], (uint8)format.shift[3]);
}

bool lockDisplayBuffer(Graphics::Surface *surface, bool primary) {
	E3d::DisplayBase *displayObject = g_engine->lucifer->displayObject;
	if (!displayObject) {
		return false;
	}

	uint8 *pixels = displayObject->lock(primary ? kDisplayLockPrimary : kDisplayLockBack);
	if (!pixels) {
		return false;
	}

	surface->init((int16)displayObject->width, (int16)displayObject->height, (int16)displayObject->pitch, pixels, toGraphicsFormat(displayObject->format));
	return true;
}

void unlockDisplayBuffer() {
	g_engine->lucifer->displayObject->unlock(0);
}

bool initTextOverlay(TextOverlay *overlay) {
	E3d::DisplayBase *displayObject = overlay->engine->lucifer->displayObject;

	if (overlay->textOverlayReady) {
		return true;
	}

	overlay->textOverlayPrimary = 0;

	float fontScale = (float)((double)displayObject->height * 4.5);
	int height = (int)(int64)(float)(fontScale * 0.01);

	if (!overlay->defaultTextStyle.create("times", height)) {
		overlay->textOverlayFailed = 1;

		return false;
	}

	if (!overlay->textOverlayFont) {
		overlay->textOverlayFont = &overlay->defaultTextStyle;
	}

	overlay->textOverlayWidth = displayObject->width;
	overlay->textOverlayReady = 1;
	return true;
}

} // End of anonymous namespace

TextTable::TextTable(const char *tableName) : lineCount(0), cursor(0) {
	memset(lines, 0, sizeof(lines));

	if (tableName) {
		setName(tableName);
	}
}

TextTable::TextTable() : lineCount(0), cursor(0) {
	memset(lines, 0, sizeof(lines));
}

TextTable::~TextTable() {
	freeLines();
}

void TextTable::freeLines() {
	for (int i = 0; i < kMaxLines; ++i) {
		if (lines[i]) {
			delete[] lines[i];
		}
	}

	memset(lines, 0, sizeof(lines));
	lineCount = 0;
}

const char *TextTable::getLine(uint32 index) {
	if (index >= (uint32)kMaxLines) {
		return "not available";
	}

	return lines[index];
}

void TextTable::rewind() {
	cursor = 0;
}

char *TextTable::next() {
	if (++cursor > lineCount) {
		cursor = 1;
	}

	char *line = lines[cursor - 1];
	if (!line || *line != '+') {
		return line;
	}

	TextTable *redirect = static_cast<TextTable *>(g_engine->textTableList.find(line + 1));
	if (redirect) {
		return redirect->next();
	}

	return next();
}

void TextTable::reset() {
	lineCount = 0;
	cursor = 0;
}

int TextTable::addLine(const char *line) {
	if (strlen(line) < (size_t)kMaxLineLength) {
		if (!lines[lineCount]) {
			lines[lineCount] = new char[kLineBufferSize];
		}

		Common::strlcpy(lines[lineCount], line, kLineBufferSize);

		if (++lineCount >= kMaxLines) {
			lineCount = 0;
		}
	}

	return 1;
}

int TextTable::load(TextStream *stream, char *speaker) {
	ZeroComicoEngine *engine = g_engine;
	char line[TextStream::kTokenBufferSize];
	int32 previousLimit = stream->setTokenLimit(kMaxLineLength);

	if (!speaker) {
		speaker = engine->world.defaultTextTableSpeaker;
	}

	bool noSpeaker = scumm_stricmp(speaker, "none") == 0;

	if (!engine->speechTracingOnlyCutScene) {
		engine->speech->trace("\n// TextTable %s for speaker: %s\n", name, speaker);
	}

	while (stream->getToken(line) >= 0 && strcmp(line, "NULL") != 0) {
		if (!noSpeaker && !engine->speechTracingOnlyCutScene && line[0] != '+') {
			engine->speech->registerText(speaker, line);
		}

		addLine(line);
	}

	stream->setTokenLimit(previousLimit);
	return 1;
}

Inventory::Inventory() : itemCount(0), selectedCount(0), unk08(0), selectedIndex(-1) {
	memset(items, 0, sizeof(items));
}

Inventory::~Inventory() {
}

int Inventory::isSelectedItem(GameObject *item) {
	return selectedCount > 0 && items[selectedIndex] == item;
}

int Inventory::isSelectedIndex(int index) {
	return selectedCount > 0 && selectedIndex == index;
}

GameObject *Inventory::getSelectedItemIfNamed(const char *itemName) {
	if (selectedCount <= 0 || !items[selectedIndex] || scumm_stricmp(items[selectedIndex]->name, itemName) != 0) {
		return nullptr;
	}

	return items[selectedIndex];
}

GameObject *Inventory::getItem(int index) {
	if (index < 0 || index >= itemCount) {
		return nullptr;
	}

	return items[index];
}

int Inventory::indexOfItem(GameObject *item) {
	for (int i = 0; i < itemCount; ++i) {
		if (items[i] == item) {
			return i;
		}
	}

	return -1;
}

int Inventory::indexOfName(const char *itemName) {
	for (int i = 0; i < itemCount; ++i) {
		if (scumm_stricmp(items[i]->name, itemName) == 0) {
			return i;
		}
	}

	return -1;
}

int Inventory::insertItem(GameObject *item, int index) {
	if (itemCount + 1 >= kMaxItems) {
		return 0;
	}

	if (index < 0 || index >= kMaxItems) {
		warning("Inventory::insertItem(): index %d is out of range", index);

		return 0;
	}

	for (int i = itemCount; i >= index; --i) {
		items[i + 1] = items[i];
	}

	if (selectedCount > 0 && selectedIndex >= index) {
		++selectedIndex;
	}

	items[index] = item;
	++itemCount;
	return 1;
}

int Inventory::removeItem(int index) {
	if (itemCount <= 0) {
		return 0;
	}

	if (index < 0) {
		warning("Inventory::removeItem(): index %d is out of range", index);

		return 0;
	}

	getItem(index);
	deselect(index);
	--itemCount;

	for (int i = index; i < itemCount; ++i) {
		items[i] = items[i + 1];
	}

	if (selectedCount > 0 && selectedIndex >= index) {
		--selectedIndex;
	}

	return 1;
}

int Inventory::select(int index, int) {
	if (index >= kMaxItems) {
		return 0;
	}

	if (index < 0) {
		warning("Inventory::select(): index %d is out of range", index);

		return 0;
	}

	if (selectedCount >= 1) {
		warning("Inventory::select(): an item is already selected");

		return 1;
	}

	selectedIndex = index;
	++selectedCount;
	return 1;
}

int Inventory::deselect(int index) {
	if (selectedCount <= 0 || index >= kMaxItems) {
		return 0;
	}

	if (selectedIndex != index) {
		return 0;
	}

	selectedIndex = -1;
	--selectedCount;
	return 1;
}

int Inventory::getSelectedIndex() {
	if (selectedCount) {
		return selectedIndex;
	}

	return -2;
}

int Inventory::containsItem(GameObject *item) {
	for (int i = 0; i < itemCount; ++i) {
		if (items[i] == item) {
			return 1;
		}
	}

	return 0;
}

DialogSentence::DialogSentence(World *world, char *nick, char *sentence) : speaker(nullptr), text(nullptr), textLength(0) {
	text = Dialog::collapseWhitespace(sentence);
	textLength = (int32)strlen(text);

	for (Character *character = static_cast<Character *>(world->characters.first); character; character = static_cast<Character *>(character->next)) {
		if (scumm_stricmp(nick, character->nickname) == 0) {
			speaker = character;

			return;
		}
	}

	g_engine->debugLog->logError("Error searching the nick name %s", nick);
}

DialogSentence::~DialogSentence() {
	delete[] text;
	text = nullptr;
}

DialogAnswer::DialogAnswer(char *sentence) : flags(0), text(nullptr) {
	memset(tag, 0, sizeof(tag));

	text = Dialog::collapseWhitespace(sentence);
}

DialogAnswer::~DialogAnswer() {
	delete[] text;
	text = nullptr;
}

Dialog::Dialog() : otherSpeaker(nullptr), lastAnswer(nullptr) {
}

Dialog::~Dialog() {
}

void Dialog::freeLists() {
	NamedNode *following;

	for (NamedNode *node = sentences.first; node; node = following) {
		following = node->next;

		delete static_cast<DialogSentence *>(node);
	}

	sentences.clear();

	for (NamedNode *node = answers.first; node; node = following) {
		following = node->next;

		delete static_cast<DialogAnswer *>(node);
	}

	answers.clear();
}

char *Dialog::collapseWhitespace(char *text) {
	char *result = new char[strlen(text) + 48];
	char *source = text;
	char *destination = result;
	int previousWasSpace = 0;

	while (*source) {
		if (*source == 10 || *source == 13 || *source == 9 || *source == 32) {
			*destination = 32;

			if (previousWasSpace) {
				--destination;
			} else {
				previousWasSpace = 1;
			}
		} else {
			*destination = *source;
			previousWasSpace = 0;
		}

		++source;
		++destination;
	}

	*destination = 0;

	if (g_engine->verboseParsing) {
		g_engine->debugLog->logError("t: %s", result);
	}

	return result;
}

int Dialog::parse(World *world, Character *character, TextStream *stream) {
	ZeroComicoEngine *engine = g_engine;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	DialogSentence *sentence = nullptr;
	DialogAnswer *answer = nullptr;
	int32 answerCount = 0;
	bool finished = false;

	stream->setFlags(stream->getFlags() & ~kTextMacros);

	if (!engine->speechTracingOnlyCutScene) {
		engine->speech->trace("\n\n// Dialog %s\n", name);
	}

	while (true) {
		if (finished || stream->getToken(token) < 0) {
			stream->setFlags(stream->getFlags() | kTextMacros);

			return 1;
		}

		engine->progressCounter += 2;

		if (scumm_stricmp(token, "}") == 0) {
			if (!engine->speechTracingOnlyCutScene) {
				engine->speech->trace("// --------\n");
			}

			finished = true;

			continue;
		}

		if (scumm_stricmp(token, "{") == 0 || scumm_stricmp(token, "#exit") == 0) {
			continue;
		}

		if (scumm_stricmp(token, "Begin") == 0) {
			bool answersEnded = false;

			if (!engine->speechTracingOnlyCutScene) {
				engine->speech->trace("// --Dialog %s , Answares List:\n", name);
			}

			answerCount = 0;

			while (stream->getToken(value) >= 0) {
				if (scumm_stricmp(value, "end") == 0) {
					answersEnded = true;

					break;
				}

				if (scumm_stricmp(value, "afterchoice") == 0 || scumm_stricmp(value, "after") == 0) {
					afterCode.compile(stream, world, character, "end", 3);
				} else if (scumm_stricmp(value, "beforechoice") == 0 || scumm_stricmp(value, "before") == 0) {
					beforeCode.compile(stream, world, character, "end", 3);
				} else if (value[0] == '#') {
					if (answer) {
						if (scumm_stricmp(value + 1, "off") == 0) {
							answer->flags |= DialogAnswer::kFlagHidden;
						}

						if (scumm_stricmp(value + 1, "fix") == 0) {
							answer->flags |= DialogAnswer::kFlagFixed;
						}

						if (scumm_stricmp(value + 1, "exit") == 0) {
							answer->flags |= DialogAnswer::kFlagExit;
						}
					}
				} else if (value[0] == '@') {
					if (answer) {
						copyBounded(answer->tag, sizeof(answer->tag), value + 1, "Dialog::parse(): the dialog tag");
					}
				} else {
					char number[16];

					answer = new DialogAnswer(value);
					snprintf(number, sizeof(number), "%d", answerCount);
					answer->setName(number);
					answers.append(answer, nullptr);
					++answerCount;

					if (!engine->speechTracingOnlyCutScene) {
						engine->speech->registerText(character->name, answer->text);
					}
				}
			}

			if (!answersEnded) {
				return engine->debugLog->logError("Error reading dialog %s sentence!", name);
			}

			continue;
		}

		if (scumm_stricmp(token, "do") != 0) {
			if (stream->getToken(value) < 0) {
				return engine->debugLog->logError("Error reading dialog %s sentence!", name);
			}

			sentence = new DialogSentence(world, token, value);
			sentences.append(sentence, nullptr);

			if (!engine->speechTracingOnlyCutScene) {
				if (sentence->speaker) {
					engine->speech->registerText(sentence->speaker->name, sentence->text);
				} else {
					warning("Dialog::parse(): the sentence of dialog %s has no speaker", name);
				}
			}
		} else if (sentence) {
			sentence->code.compile(stream, world, character, "end", 3);
		} else {
			engine->debugLog->logError("Error reanding do before a sentence declaration in dialog %s", name);
		}
	}
}

Interface::Interface(char *interfaceName) : isOpen(0), closeRequested(0), unk34(0), slotHolder(nullptr), camera(nullptr), entity(nullptr), savedCameraEntity(nullptr), savedCameraMode(0), hiddenEntities(nullptr),
	animTable(nullptr), dataSet(nullptr), slotLayers(nullptr), state(0), rotation(0), ticksSinceSelect(kSelectIdleTicks), selectKeyWasDown(0), angleStep(0.0f), startAngle(0.0f), angleSpeed(0.0f), slotCount(0),
	centerIndex(0), turnSpeed(0.0f), unk17C(0), animOpen(0), animClose(0), animInventoryToMenu(0), animMenuToInventory(0), animInventoryToExamine(0), animExamineToInventory(0), carouselDirty(0), unk19C(0),
	selectedItem(nullptr), combineFlag(0) {
	setName(interfaceName);
	memset(samples, 0, sizeof(samples));
	linkedTo[0] = 0;
	slotNameA[0] = 0;
	slotNameB[0] = 0;
}

Interface::~Interface() {
	delete dataSet;
	dataSet = nullptr;
	delete hiddenEntities;
	hiddenEntities = nullptr;
	delete[] slotLayers;
	slotLayers = nullptr;
}

int Interface::parse(World *world, Character *character, TextStream *stream) {
	ZeroComicoEngine *engine = g_engine;
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	int32 result;
	bool finished = false;
	while (!finished) {
		result = stream->getToken(token);
		if (result < 0) {
			break;
		}

		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") == 0) {
			continue;
		} else if (scumm_stricmp(token, "Interface:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			entity = world->scene->findEntity(value);
			if (!entity) {
				return engine->debugLog->logError("Cant find iface object %s", value);
			}
		} else if (scumm_stricmp(token, "linked_to:") == 0) {
			if (!readBoundedToken(stream, linkedTo, sizeof(linkedTo), "Interface::parse(): the link name")) {
				return 0;
			}
		} else if (scumm_stricmp(token, "Camera:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			camera = world->scene->findEntity(value);
			if (!camera) {
				return engine->debugLog->logError("Cant find iface camera %s", value);
			}
		} else if (scumm_stricmp(token, "SlotHolder:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			slotHolder = world->scene->findEntity(value);
			if (!slotHolder) {
				return engine->debugLog->logError("Cant find iface holder %s", value);
			}
		} else if (scumm_stricmp(token, "Data:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			dataSet = world->scene->newEntitySet(1, value, "createdset", 0, 0);
		} else if (scumm_stricmp(token, "inventory_to_menu:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			if (entity) {
				animInventoryToMenu = entity->findAnimIndex(value);
				if (animInventoryToMenu < 0) {
					return engine->debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "menu_to_inventory:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			if (entity) {
				animMenuToInventory = entity->findAnimIndex(value);
				if (animMenuToInventory < 0) {
					return engine->debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "inventory_to_examine:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			if (entity) {
				animInventoryToExamine = entity->findAnimIndex(value);
				if (animInventoryToExamine < 0) {
					return engine->debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "examine_to_inventory:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			if (entity) {
				animExamineToInventory = entity->findAnimIndex(value);
				if (animExamineToInventory < 0) {
					return engine->debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "open:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			if (entity) {
				animOpen = entity->findAnimIndex(value);
				if (animOpen < 0) {
					return engine->debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "close:") == 0) {
			if (!readToken(stream, value)) {
				return 0;
			}

			if (entity) {
				animClose = entity->findAnimIndex(value);
				if (animClose < 0) {
					return engine->debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "turn_speed:") == 0) {
			stream->readFloat(&turnSpeed, 0);
		} else if (scumm_stricmp(token, "slot_name:") == 0) {
			stream->readInt(&slotCount, 0);

			if (!readBoundedToken(stream, slotNameA, sizeof(slotNameA), "Interface::parse(): the slot name")) {
				return 0;
			}

			if (!readBoundedToken(stream, slotNameB, sizeof(slotNameB), "Interface::parse(): the slot name")) {
				return 0;
			}

			angleStep = computeAngleStep(slotCount);

			if (turnSpeed == 0.0f) {
				warning("Interface::parse(): turn_speed is zero in interface %s", name);

				angleSpeed = 3.4028235e+38f;
			} else {
				angleSpeed = (float)((double)angleStep / (double)turnSpeed);
			}
		} else if (scumm_stricmp(token, "start_angle:") == 0) {
			int32 angleIndex;

			stream->readInt(&angleIndex, 0);

			startAngle = (float)((double)angleIndex * (double)angleStep);
		} else if (scumm_stricmp(token, "samples:") == 0) {
			for (int i = 0; i < kSampleCount && stream->getToken(1, value) > 0; ++i) {
				samples[i] = engine->audioManager->findSample(value, 0);

				if (!samples[i]) {
					engine->debugLog->logError("Can't find sample %s in scene", value);
				}
			}
		} else if (scumm_stricmp(token, "combineobj:") == 0) {
			combineCode.clear();

			if (!combineCode.compile(stream, world, character, "end", 3)) {
				return engine->debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "HidingCode:") == 0) {
			hidingCode.clear();

			if (!hidingCode.compile(stream, world, character, "end", 3)) {
				return engine->debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "Menu:") == 0) {
			menuCode.clear();

			if (!menuCode.compile(stream, world, character, "end", 3)) {
				return engine->debugLog->logError("Error Compiling Code");
			}
		}
	}

	if (entity) {
		animTable = entity->buildAnimTable(nullptr, nullptr, 0);
		if (animTable) {
			entity->setVector(&animTable[0].startPosition, 0);
			entity->setMatrix(3, &animTable[0].startMatrix);
		}
	}

	if (slotHolder) {
		slotHolder->setVectorRaw(0.0f, 0.0f, 0.0f, 0);
		slotHolder->rotate(3, 0.0f, 0.0f, 0.0f, 0.0f);
		slotHolder->playAnim(0, 1);

		if (linkedTo[0] != '0') {
			if (entity) {
				entity->linkBody(slotHolder, linkedTo);
			} else {
				warning("Interface::parse(): interface %s links the slot holder but has no body", name);
			}
		}

		char *holderName = slotHolder->getName();

		slotHolder->setChildHook(holderName, CameraSystem::spotCameraStep, this);
	}

	if (slotCount > 0) {
		slotLayers = new Layer *[slotCount];

		for (int i = 0; i < slotCount; ++i) {
			Common::String slotName = Common::String::format("%s%02d", slotNameB, i + 1);

			slotLayers[i] = world->scene->getLayer(slotName.c_str(), kMaterialLayerKind, nullptr);
		}

		refreshSlots(-1, nullptr, centerIndex, 0);
	} else if (slotCount < 0) {
		warning("Interface::parse(): slot count %d is negative", slotCount);
	}

	return 1;
}

int Interface::refreshSlots(int index, Inventory *inventory, int, int keepSelection) {
	int result = 0;

	if (inventory && inventory->itemCount > 0) {
		result = inventory->isSelectedIndex(index);
		if (result) {
			if (keepSelection) {
				return result;
			}

			if (samples[kSampleDeselect]) {
				samples[kSampleDeselect]->play(0, kSoundPlayMode);
			}

			inventory->deselect(index);
		} else if (inventory->selectedCount) {
			Interface *mainInterface = g_engine->world.mainCharacter->interfaceObject;

			selectedItem = inventory->getItem(index);
			combineFlag = 0;

			if (mainInterface->combineCode.first) {
				while (mainInterface->combineCode.run()) {
				}
			}

			if (combineFlag) {
				if (samples[kSampleCombineDone]) {
					samples[kSampleCombineDone]->play(0, kSoundPlayMode);
				}
			} else if (samples[kSampleCombineFailed]) {
				samples[kSampleCombineFailed]->play(0, kSoundPlayMode);
			}

			selectedItem = nullptr;
		} else {
			if (samples[kSampleSelect]) {
				samples[kSampleSelect]->play(0, kSoundPlayMode);
			}

			inventory->select(index, 0);
		}
	}

	for (int i = 0; i < kVisibleSlots; ++i) {
		setSlotColor(this, i, kSlotColor);
	}

	for (int i = index - kCarouselReach; i < index + kCarouselReach; ++i) {
		if (i >= 0 && inventory && i < inventory->itemCount) {
			if (inventory->isSelectedIndex(i)) {
				setSlotColor(this, i % kVisibleSlots, kSelectedSlotColor);
			}
		}
	}

	return index + kCarouselReach;
}

int Interface::open(World *world, Character *character, int skipCarousel) {
	ZeroComicoEngine *engine = g_engine;

	if (hiddenEntities) {
		hiddenEntities->clear();
	} else {
		hiddenEntities = new EntitySet("HidedNtts");
	}

	savedCameraEntity = world->currentCameraEntity;
	savedCameraMode = world->currentCameraMode;

	if (world->scene->entities.liveCount) {
		world->scene->entities.beginIterate(0, nullptr);

		for (Entity *hidden = world->scene->entities.next(); hidden; hidden = world->scene->entities.next()) {
			if (hidden->testFlag(kEntityHiddenFlag)) {
				hiddenEntities->add(hidden);
			}
		}
	}

	engine->lucifer->prepareView(world->scene);
	engine->lucifer->renderFrame();

	if (skipCarousel) {
		world->scene->resetTransient();
	} else {
		engine->display->captureFrame();
		buildCarousel(&character->inventory);
	}

	return 1;
}

int Interface::close(World *world) {
	if (hidingCode.first) {
		while (hidingCode.run()) {
		}
	}

	if (hiddenEntities) {
		world->scene->resetTransient();
		world->scene->showSet(hiddenEntities);
		hiddenEntities->clear();
		world->currentCameraMode = savedCameraMode;
		world->currentCameraEntity = savedCameraEntity;
		world->scene->setCamera(savedCameraEntity, kCameraFieldOfView);
		world->updateCamera(world->mainCharacter, savedCameraMode);
	}

	return 1;
}

int Interface::rotate(Inventory *inventory) {
	KeyInput *keys = g_engine->keyInput;
	if ((rotation == kRotateLeft || ((keys->keyState[kKeyLeft] & kKeyDownMask) && !rotation)) && centerIndex > 0) {
		if (!rotation && samples[kSampleRotateLeft]) {
			samples[kSampleRotateLeft]->play(0, kSoundPlayMode);
		}

		rotation = kRotateLeft;
		angleStep = (float)((double)angleStep - (double)angleSpeed);
		if (angleStep < 0.0f) {
			rotation = kRotateNone;
			angleStep = computeAngleStep(slotCount);
			--centerIndex;
			buildCarousel(inventory);
		} else {
			startAngle = (float)((double)startAngle - (double)angleSpeed);
		}

		return 1;
	}

	if ((rotation == kRotateRight || ((keys->keyState[kKeyRight] & kKeyDownMask) && !rotation)) && centerIndex < inventory->itemCount - 1) {
		if (!rotation && samples[kSampleRotateRight]) {
			samples[kSampleRotateRight]->play(0, kSoundPlayMode);
		}

		rotation = kRotateRight;
		angleStep = (float)((double)angleStep - (double)angleSpeed);
		if (angleStep < 0.0f) {
			rotation = kRotateNone;
			angleStep = computeAngleStep(slotCount);
			++centerIndex;
			buildCarousel(inventory);
		} else {
			startAngle = (float)((double)startAngle + (double)angleSpeed);
		}

		return 1;
	}

	return 1;
}

int Interface::handleSelectKey(Inventory *inventory, Character *character) {
	KeyInput *keys = g_engine->keyInput;
	uint8 operateScanCode = keys->actions[kActionOperate].scanCode;
	if ((keys->keyState[operateScanCode] & kKeyDownMask) && !selectKeyWasDown) {
		if (ticksSinceSelect > kSelectResetTicks) {
			ticksSinceSelect -= kSelectResetStep;
		}

		if (ticksSinceSelect <= kSelectBlockTicks) {
			refreshSlots(centerIndex, inventory, centerIndex, 1);
			closeRequested = 1;
		} else {
			GameObject *item = inventory->getItem(centerIndex);
			if (item && !inventory->isSelectedItem(item)) {
				char *line = item->examineText.next();
				if (line) {
					character->say(line, 0, 1, 1);
				} else if (item->examineCode.first) {
					item->examineCode.run();
				}
			}

			refreshSlots(centerIndex, inventory, centerIndex, 0);
			selectKeyWasDown = keys->keyState[operateScanCode] & kKeyDownMask;
			ticksSinceSelect = 0;
		}
	}

	selectKeyWasDown = keys->keyState[operateScanCode] & kKeyDownMask;
	return 1;
}

int Interface::update(World *world, Character *character, int inventoryKeyDown, Inventory *inventory) {
	ZeroComicoEngine *engine = g_engine;
	KeyInput *keys = engine->keyInput;

	if (!slotHolder || !entity || !animTable) {
		warning("Interface::update(): interface %s is not complete", name);

		return 1;
	}

	slotHolder->setVectorRaw(0.0f, 0.0f, 0.0f, 0);
	slotHolder->rotate(3, 0.0f, 0.0f, 0.0f, 0.0f);

	if (!isOpen) {
		if (inventoryKeyDown) {
			if (!engine->interfaceDisabled) {
				for (Character *other = static_cast<Character *>(world->characters.first); other; other = static_cast<Character *>(other->next)) {
					other->clearSayQueue(0);
				}

				isOpen = 1;
				closeRequested = 0;
				open(world, character, 0);

				AnimTableEntry *openEntry = &animTable[animOpen];

				entity->setVector(&openEntry->startPosition, 0);
				entity->setMatrix(3, &openEntry->startMatrix);
				entity->playAnim(animOpen, 0);
				state = kStateOpening;
				ticksSinceSelect = kSelectIdleTicks;

				if (samples[kSampleOpen]) {
					samples[kSampleOpen]->play(0, kSoundPlayMode);
				}
			}
		}
	}

	if (!isOpen) {
		return 1;
	}

	if (carouselDirty) {
		buildCarousel(inventory);
		carouselDirty = 0;
	}

	++ticksSinceSelect;

	if (entity->getAnimStatus() == kAnimStatusPlaying) {
		return 1;
	}

	if (state != kStateOpening && state != kStateClosing && !closeRequested && inventoryKeyDown) {
		closeRequested = 1;

		if (state == kStateIdle) {
			entity->playAnim(animMenuToInventory, 0);

			if (samples[kSampleSwitch]) {
				samples[kSampleSwitch]->play(0, kSoundPlayMode);
			}

			return 1;
		}
	}

	if (state == kStateClosing || !closeRequested) {
		switch (state) {
		case kStateOpening:
			state = kStateRotating;

			break;

		case kStateIdle:
			if (keys->keyState[kKeyUp] & kKeyDownMask) {
				if (samples[kSampleSwitch]) {
					samples[kSampleSwitch]->play(0, kSoundPlayMode);
				}

				entity->playAnim(animMenuToInventory, 0);
				state = kStateRotating;
				buildCarousel(inventory);
			} else if (keys->keyState[kKeyEscape] & kKeyDownMask) {
				state = kStateOpening;
				engine->fatalExit();
			}

			break;

		case kStateRotating:
			rotate(inventory);

			if (!rotation) {
				handleSelectKey(inventory, character);
			}

			break;

		case kStateExamine:
			if (keys->keyState[kKeyDown] & kKeyDownMask) {
				if (samples[kSampleSwitch]) {
					samples[kSampleSwitch]->play(0, kSoundPlayMode);
				}

				entity->playAnim(animExamineToInventory, 0);
				state = kStateRotating;
				buildCarousel(inventory);
			}

			break;

		case kStateClosing:
			while (rotation) {
				rotate(inventory);
			}

			close(world);
			isOpen = 0;
			state = kStateOpening;

			break;

		default:
			break;
		}

		return 1;
	}

	entity->playAnim(animClose, 0);
	state = kStateClosing;

	if (samples[kSampleSwitch]) {
		samples[kSampleSwitch]->play(0, kSoundPlayMode);
	}

	return 1;
}

int Interface::buildCarousel(Inventory *inventory) {
	ZeroComicoEngine *engine = g_engine;
	Scene *scene = engine->world.scene;

	if (!dataSet || !camera || !slotHolder) {
		warning("Interface::buildCarousel(): interface %s is not complete", name);

		return 1;
	}

	scene->resetTransient();
	scene->showSet(dataSet);
	engine->interfaceSpan->showPanelSprites(1);
	engine->interfaceSpan->showIconSprites(1);

	for (int i = centerIndex - kCarouselReach; i < centerIndex + kCarouselReach; ++i) {
		if (i < inventory->itemCount && i >= 0) {
			GameObject *item = inventory->getItem(i);
			if (item) {
				Common::String slotName = Common::String::format("%s%02d", slotNameA, i % kVisibleSlots + 1);
				Entity *itemEntity = item->entity;

				scene->show(itemEntity, 1);

				char *itemName = itemEntity->getName();

				itemEntity->setChildHook(itemName, CameraSystem::orbitCameraStep, item);
				itemEntity->getVector(&item->unk128, 0);
				itemEntity->setVectorRaw(0.0f, 0.0f, 0.0f, 0);
				itemEntity->setFlag(kEntityFlagBodyHidden, 0);
				slotHolder->linkBody(itemEntity, slotName.c_str());
				itemEntity->playAnim(0, 1);
			}
		}
	}

	engine->world.currentCameraEntity = camera;
	scene->setCamera(camera, kCameraFieldOfView);

	for (int i = centerIndex - kCarouselReach; i < centerIndex + kCarouselReach; ++i) {
		if (i >= 0) {
			setSlotColor(this, i % kVisibleSlots, kSlotColor);

			if (inventory) {
				if (i < inventory->itemCount) {
					setSlotColor(this, i % kVisibleSlots, kSlotColor);

					if (inventory->isSelectedIndex(i)) {
						setSlotColor(this, i % kVisibleSlots, kSelectedSlotColor);
					}
				}
			}
		}
	}

	return 1;
}

MenuInterface::MenuInterface(char *menuName) : unk2C(0), unk30(0), isOpen(0), closeDelay(0), savedCameraEntity(nullptr), savedCameraMode(0), hiddenEntities(nullptr), unk98(0), unk9C(0), disabled(0) {
	setName(menuName);
}

MenuInterface::~MenuInterface() {
	if (hiddenEntities) {
		hiddenEntities->clear();

		delete hiddenEntities;
		hiddenEntities = nullptr;
	}
}

int MenuInterface::bindSnapshotOverlays() {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	Scene *scene = g_engine->world.scene;

	if (!scriptEngine->snapshotOverlayLayer) {
		scriptEngine->snapshotOverlayLayer = scene->getLayer("overlay_snapshot", kPixmapLayerKind, &scriptEngine->snapshotOverlayLayer);
	}

	if (!scriptEngine->screenOverlayLayer) {
		scriptEngine->screenOverlayLayer = scene->getLayer("overlay_screen", kPixmapLayerKind, &scriptEngine->screenOverlayLayer);
	}

	if (scriptEngine->snapshotOverlayLayer && scriptEngine->screenOverlayLayer) {
		scriptEngine->snapshotOverlayLayer->copyFrom(scriptEngine->screenOverlayLayer);
	}

	return 1;
}

int MenuInterface::parse(World *world, Character *character, TextStream *stream) {
	char token[TextStream::kTokenBufferSize];
	bool finished = false;
	while (!finished && stream->getToken(token) >= 0) {
		if (scumm_stricmp(token, "}") == 0) {
			finished = true;
		} else if (scumm_stricmp(token, "{") == 0) {
			continue;
		} else if (scumm_stricmp(token, "Menu:") == 0) {
			menuCode.clear();

			if (!menuCode.compile(stream, world, character, "end", 3)) {
				return g_engine->debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "StartUp:") == 0) {
			startUpCode.clear();

			if (!startUpCode.compile(stream, world, character, "end", 3)) {
				return g_engine->debugLog->logError("Error Compiling Code");
			}

			startUpCode.run();
		}
	}

	return 1;
}

int MenuInterface::open(World *world) {
	ZeroComicoEngine *engine = g_engine;

	engine->lucifer->setTimeScale(0.0f);

	if (hiddenEntities) {
		hiddenEntities->clear();
	} else {
		hiddenEntities = new EntitySet("HidedNtts");
	}

	savedCameraEntity = world->currentCameraEntity;
	savedCameraMode = world->currentCameraMode;

	if (world->scene->entities.liveCount) {
		world->scene->entities.beginIterate(0, nullptr);

		for (Entity *hidden = world->scene->entities.next(); hidden; hidden = world->scene->entities.next()) {
			if (hidden->testFlag(kEntityHiddenFlag)) {
				hiddenEntities->add(hidden);
			}
		}
	}

	engine->lucifer->prepareView(world->scene);
	engine->lucifer->renderFrame();
	world->scene->resetTransient();
	engine->lucifer->setTimeScale(70.0f);
	return 1;
}

int MenuInterface::close(World *world) {
	ZeroComicoEngine *engine = g_engine;

	engine->lucifer->setTimeScale(0.0f);

	if (hiddenEntities) {
		world->scene->resetTransient();
		world->scene->showSet(hiddenEntities);
		hiddenEntities->clear();
		world->currentCameraMode = savedCameraMode;
		world->currentCameraEntity = savedCameraEntity;
		world->scene->setCamera(savedCameraEntity, kCameraFieldOfView);
		world->updateCamera(world->mainCharacter, savedCameraMode);
	}

	engine->lucifer->setTimeScale(70.0f);
	engine->world.setShadowType(engine->shadowsType, engine->shadowsQuality);
	return 1;
}

Layer *MenuInterface::createOptionsLayer() {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	if (!scriptEngine->optionsOverlayLayer) {
		scriptEngine->optionsOverlayLayer = g_engine->world.scene->getLayer("overlay_options", kOverlayLayerKind, &scriptEngine->optionsOverlayLayer);
		if (scriptEngine->optionsOverlayLayer) {
			scriptEngine->optionsOverlayLayer->setRect(1, 27.0f, 16.5f, 72.0f, 61.5f);
		}
	}

	if (!scriptEngine->optionsOverlayLayer) {
		g_engine->debugLog->fatalError("Error Initializing Menu/Interface layer");
	}

	return scriptEngine->optionsOverlayLayer;
}

void SpeechPanel::setVisible(int visible) {
	if (entity) {
		entity->setVisibility(2, visible == 0);
	}
}

void SpeechPanel::setRect(float x0, float y0, float x1, float y1) {
	if (entity) {
		entity->setBodyParams(10, x0, y0, x1, y1, 0, 0, 0);
	}
}

void SpeechIcon::setVisible(int visible) {
	if (entity) {
		entity->setVisibility(2, visible == 0);
	}
}

void SpeechIcon::setRect(float x0, float y0, float x1, float y1) {
	if (entity) {
		entity->setBodyParams(10, x0, y0, x1, y1, 0, 0, 0);
	}
}

InterfaceSpan::InterfaceSpan(ZeroComicoEngine *owner) : engine(owner), panelSpanCount(0), iconSpanCount(0) {
	memset(panelSpans, 0, sizeof(panelSpans));
	memset(iconSpans, 0, sizeof(iconSpans));
}

int InterfaceSpan::parsePanel(TextStream *stream) {
	SpeechPanel scratch;
	SpeechPanel *panel;
	char token[TextStream::kTokenBufferSize];

	if (panelSpanCount < kMaxPanels) {
		panel = &panelSpans[panelSpanCount++];
	} else {
		warning("InterfaceSpan::parsePanel(): more than %d speech panels", kMaxPanels);

		panel = &scratch;
	}

	token[0] = 0;
	stream->getToken(token);
	copyBounded(panel->characterName, sizeof(panel->characterName), token, "InterfaceSpan::parsePanel(): the character name");
	token[0] = 0;
	stream->getToken(token);
	copyBounded(panel->animSetName, sizeof(panel->animSetName), token, "InterfaceSpan::parsePanel(): the animation set name");
	stream->readFloat(&panel->rect[0], 0);
	stream->readFloat(&panel->rect[1], 0);
	stream->readFloat(&panel->rect[2], 0);
	stream->readFloat(&panel->rect[3], 0);
	token[0] = 0;
	stream->getToken(token);
	copyBounded(panel->text, kMaterialTextOffset, token, "InterfaceSpan::parsePanel(): the directory");
	token[0] = 0;

	int result = stream->getToken(token);

	copyBounded(&panel->text[kMaterialTextOffset], sizeof(panel->text) - kMaterialTextOffset, token, "InterfaceSpan::parsePanel(): the material text");
	return result;
}

int InterfaceSpan::createPanelSprites() {
	Scene *scene = engine->world.scene;

	for (int i = 0; i < panelSpanCount; ++i) {
		SpeechPanel *panel = &panelSpans[i];

		if (!engine->allInRoot) {
			Common::String root = Common::String::format("%s/%s/%s", engine->gamePath, engine->mainplaceName, panel->text);

			engine->lucifer->setDataRoot(root.c_str());
		}

		scene->runScript("bodies_are_absolute bodies_are_locked", 0);

		Common::String script = Common::String::format("material spanmat_panel%d {  none diffuse 1 1 1 transparency { additive } no_zwrite no_ztest transgroup_sorting %s } ", i, &panel->text[kMaterialTextOffset]);

		scene->runScript(script.c_str(), 0);
		script = Common::String::format("sprite spanspr_panel%d { locked material spanmat_panel%d size 50 50 1 rect %f %f %f %f } ", i, i, (double)panel->rect[0], (double)panel->rect[1], (double)panel->rect[2], (double)panel->rect[3]);
		scene->runScript(script.c_str(), 0);
		script = Common::String::format("body spanspr_panel%d { position 0 0 100 object mesh spanspr_panel%d NULL } ", i, i);
		scene->runScript(script.c_str(), 0);
	}

	return panelSpanCount;
}

void InterfaceSpan::bindPanelSprites() {
	World *world = &engine->world;
	SpeechPanel *defaultPanel = nullptr;

	for (int i = 0; i < panelSpanCount; ++i) {
		SpeechPanel *panel = &panelSpans[i];
		Common::String entityName = Common::String::format("spanspr_panel%d", i);

		panel->entity = world->scene->findEntity(entityName.c_str());
		panel->setVisible(0);

		if (scumm_stricmp(panel->characterName, "Default") != 0) {
			Character *character = static_cast<Character *>(world->characters.find(panel->characterName));
			if (character) {
				AnimSet *animSet = static_cast<AnimSet *>(character->animSets.find(panel->animSetName));
				if (animSet) {
					animSet->speechPanel = panel;
				}
			}
		} else {
			defaultPanel = panel;
		}
	}

	if (defaultPanel) {
		for (Character *character = static_cast<Character *>(world->characters.first); character; character = static_cast<Character *>(character->next)) {
			for (NamedNode *node = character->animSets.first; node; node = node->next) {
				AnimSet *animSet = static_cast<AnimSet *>(node);
				if (!animSet->speechPanel) {
					animSet->speechPanel = defaultPanel;
				}
			}

			character->speechPanel = defaultPanel;
		}
	}
}

int InterfaceSpan::showPanelSprites(int visible) {
	for (int i = 0; i < panelSpanCount; ++i) {
		if (panelSpans[i].entity) {
			engine->world.scene->show(panelSpans[i].entity, 1);

			if (!visible) {
				panelSpans[i].setVisible(0);
			}
		}
	}

	return panelSpanCount;
}

int InterfaceSpan::parseIcon(TextStream *stream) {
	SpeechIcon scratch;
	SpeechIcon *icon;
	char token[TextStream::kTokenBufferSize];

	if (iconSpanCount < kMaxIcons) {
		icon = &iconSpans[iconSpanCount++];
	} else {
		warning("InterfaceSpan::parseIcon(): more than %d speech icons", kMaxIcons);

		icon = &scratch;
	}

	token[0] = 0;
	stream->getToken(token);
	copyBounded(icon->characterName, sizeof(icon->characterName), token, "InterfaceSpan::parseIcon(): the character name");
	token[0] = 0;
	stream->getToken(token);
	copyBounded(icon->animSetName, sizeof(icon->animSetName), token, "InterfaceSpan::parseIcon(): the animation set name");
	stream->readFloat(&icon->rect[0], 0);
	stream->readFloat(&icon->rect[1], 0);
	stream->readFloat(&icon->rect[2], 0);
	stream->readFloat(&icon->rect[3], 0);
	token[0] = 0;
	stream->getToken(token);
	copyBounded(icon->text, kMaterialTextOffset, token, "InterfaceSpan::parseIcon(): the directory");
	token[0] = 0;

	int result = stream->getToken(token);

	copyBounded(&icon->text[kMaterialTextOffset], sizeof(icon->text) - kMaterialTextOffset, token, "InterfaceSpan::parseIcon(): the material text");
	return result;
}

int InterfaceSpan::createIconSprites() {
	Scene *scene = engine->world.scene;

	for (int i = 0; i < iconSpanCount; ++i) {
		SpeechIcon *icon = &iconSpans[i];

		if (!engine->allInRoot) {
			Common::String root = Common::String::format("%s/%s/%s", engine->gamePath, engine->mainplaceName, icon->text);

			engine->lucifer->setDataRoot(root.c_str());
		}

		scene->runScript("bodies_are_absolute bodies_are_locked", 0);

		Common::String script = Common::String::format("material spanmat_Icon%d {  none diffuse 1 1 1 transparency { additive } no_zwrite no_ztest transgroup_sorting %s } ", i, &icon->text[kMaterialTextOffset]);

		scene->runScript(script.c_str(), 0);
		script = Common::String::format("sprite spanspr_Icon%d { locked material spanmat_Icon%d size 50 50 1 rect %f %f %f %f } ", i, i, (double)icon->rect[0], (double)icon->rect[1], (double)icon->rect[2], (double)icon->rect[3]);
		scene->runScript(script.c_str(), 0);
		script = Common::String::format("body spanspr_Icon%d { position 0 0 100 object mesh spanspr_Icon%d NULL } ", i, i);
		scene->runScript(script.c_str(), 0);
	}

	return iconSpanCount;
}

void InterfaceSpan::bindIconSprites() {
	World *world = &engine->world;
	SpeechIcon *defaultIcon = nullptr;

	for (int i = 0; i < iconSpanCount; ++i) {
		SpeechIcon *icon = &iconSpans[i];
		Common::String entityName = Common::String::format("spanspr_Icon%d", i);

		icon->entity = world->scene->findEntity(entityName.c_str());
		icon->setVisible(0);

		if (scumm_stricmp(icon->characterName, "Default") != 0) {
			if (scumm_stricmp(icon->animSetName, "Default") != 0) {
				Character *character = static_cast<Character *>(world->characters.find(icon->characterName));
				if (character) {
					AnimSet *animSet = static_cast<AnimSet *>(character->animSets.find(icon->animSetName));
					if (animSet) {
						animSet->speechIcon = icon;
					}
				}
			} else {
				Character *character = static_cast<Character *>(world->characters.find(icon->characterName));
				if (character) {
					character->speechIcon = icon;
				}
			}
		} else {
			defaultIcon = icon;
		}
	}

	if (defaultIcon) {
		for (Character *character = static_cast<Character *>(world->characters.first); character; character = static_cast<Character *>(character->next)) {
			for (NamedNode *node = character->animSets.first; node; node = node->next) {
				AnimSet *animSet = static_cast<AnimSet *>(node);
				if (!animSet->speechIcon) {
					animSet->speechIcon = defaultIcon;
				}
			}

			if (!character->speechIcon) {
				character->speechIcon = defaultIcon;
			}
		}
	}
}

int InterfaceSpan::showIconSprites(int visible) {
	for (int i = 0; i < iconSpanCount; ++i) {
		if (iconSpans[i].entity) {
			engine->world.scene->show(iconSpans[i].entity, 1);

			if (!visible) {
				iconSpans[i].setVisible(0);
			}
		}
	}

	return iconSpanCount;
}

int InterfaceSpan::updateIconSprites() {
	for (int i = 0; i < iconSpanCount; ++i) {
		if (iconSpans[i].entity) {
			iconSpans[i].setVisible(0);
		}
	}

	return iconSpanCount;
}

TextFont::TextFont() : backColor(0), textColor(0xFFFFFF), backMode(1), font(nullptr) {
}

TextFont::~TextFont() {
	delete font;
	font = nullptr;
}

bool TextFont::create(const char *faceName, int height) {
	delete font;
	font = nullptr;

#ifdef USE_FREETYPE2
	font = Graphics::loadTTFFontFromArchive("LiberationSerif-Regular.ttf", height, Graphics::kTTFSizeModeCell, 0, 0, Graphics::kTTFRenderModeNormal);
#else
	warning("TextFont::create(): FreeType is not available, the font '%s' cannot be created", faceName);
#endif

	return font != nullptr;
}

int TextFont::drawWrapped(Graphics::Surface *surface, int x, int y, int width, char *text, int draw) {
	if (!font) {
		warning("TextFont::drawWrapped(): the font was not created");

		return y;
	}

	int spaceWidth = font->getCharWidth(' ');
	int lineHeight = font->getFontHeight();

	if (draw && !surface) {
		warning("TextFont::drawWrapped(): no surface to draw on");

		return y + lineHeight;
	}

	uint32 color = 0;

	if (surface) {
		color = surface->format.RGBToColor((uint8)(textColor & 0xFF), (uint8)((textColor >> 8) & 0xFF), (uint8)((textColor >> 16) & 0xFF));
	}

	int cursorX = x;
	uint32 length = (uint32)strlen(text);
	uint32 position = 0;
	while (position < length) {
		while (position < length && text[position] == ' ') {
			++position;
		}

		if (position >= length) {
			break;
		}

		uint32 start = position;

		while (position < length && text[position] != ' ') {
			++position;
		}

		Common::String word(text + start, position - start);
		int wordWidth = font->getStringWidth(word);
		if (wordWidth + cursorX > width) {
			cursorX = x;
			y += lineHeight;
		}

		if (draw) {
			font->drawString(surface, word, cursorX, y, wordWidth, color, Graphics::kTextAlignLeft, 0, false);
		}

		cursorX += spaceWidth + wordWidth;
	}

	return y + lineHeight;
}

TextOverlay::TextOverlay(ZeroComicoEngine *owner) : engine(owner), textOverlayWidth(0), textOverlayReady(0), textOverlayFailed(0), textOverlayPrimary(0), textDrawX(0), textDrawY(0),
	logLineSeconds(0.8f), logCountdownEnabled(1), textOverlayFont(nullptr), logRingHead(0), logRingCount(0), logRingAge(0) {
	memset(logRing, 0, sizeof(logRing));
	initState();
}

int TextOverlay::initState() {
	delete defaultTextStyle.font;
	defaultTextStyle.font = nullptr;
	defaultTextStyle.backMode = 1;
	defaultTextStyle.backColor = 0;
	defaultTextStyle.textColor = 0xFFFFFF;
	return 0;
}

TextFont *TextOverlay::createFont(const char *faceName, float sizePercent) {
	E3d::DisplayBase *displayObject = engine->lucifer->displayObject;
	TextFont *created = new TextFont();
	int height;

	if (displayObject) {
		height = (int)(int64)((float)displayObject->height * sizePercent * kPercentScale);
	} else {
		height = kDefaultFontHeight;
	}

	if (!created->create(faceName, height)) {
		delete created;

		return nullptr;
	}

	return created;
}

int TextOverlay::setFont(TextFont *font) {
	textOverlayFont = font;

	if (!font) {
		textOverlayFont = &defaultTextStyle;
	}

	return 0;
}

int TextOverlay::setupDraw(int primary, int width) {
	int result = textOverlayReady;

	if (textOverlayReady) {
		if (width >= 0) {
			if (width) {
				textOverlayWidth = width;
			} else {
				textOverlayWidth = engine->lucifer->displayObject->width;
			}
		}

		if (primary) {
			textOverlayPrimary = 1;
		} else {
			textOverlayPrimary = 0;
		}

		result = textOverlayPrimary;
	}

	return result;
}

double TextOverlay::drawText(float x, float y, int color, const char *format, ...) {
	E3d::DisplayBase *displayObject = engine->lucifer->displayObject;
	char buffer[kBufferSize];
	va_list arguments;

	if (textOverlayFailed || !displayObject) {
		return 0.0;
	}

	if (!initTextOverlay(this)) {
		return 0.0;
	}

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);

	if (text.size() >= (uint32)kBufferSize) {
		warning("TextOverlay::drawText(): the text is longer than %d characters", kBufferSize - 1);
	}

	Common::strlcpy(buffer, text.c_str(), sizeof(buffer));
	textOverlayFont->textColor = color;

	int drawX = textDrawX;

	if (textDrawX != kKeepPosition && textDrawY != kKeepPosition) {
		drawX = (int)(int64)((float)displayObject->width * x * kPercentScale);
		textDrawX = drawX;
		textDrawY = (int)(int64)((float)displayObject->height * y * kPercentScale);
	}

	Graphics::Surface surface;
	bool locked = lockDisplayBuffer(&surface, textOverlayPrimary != 0);

	textDrawY = textOverlayFont->drawWrapped(locked ? &surface : nullptr, drawX, textDrawY, textOverlayWidth, buffer, 1);

	if (locked) {
		unlockDisplayBuffer();
	}

	if (textDrawY > displayObject->height) {
		textDrawY = 0;
	}

	if (displayObject->height == 0) {
		warning("TextOverlay::drawText(): the display height is zero");

		return 0.0;
	}

	float percent = (float)((double)textDrawY / (double)displayObject->height);

	return (float)(percent * 100.0);
}

int TextOverlay::measureText(uint32 *width, float *height, const char *format, ...) {
	E3d::DisplayBase *displayObject = engine->lucifer->displayObject;
	char buffer[kBufferSize];
	va_list arguments;

	if (textOverlayFailed || !displayObject) {
		return textOverlayFailed;
	}

	if (!initTextOverlay(this)) {
		return textOverlayFailed;
	}

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);

	if (text.size() >= (uint32)kBufferSize) {
		warning("TextOverlay::measureText(): the text is longer than %d characters", kBufferSize - 1);
	}

	Common::strlcpy(buffer, text.c_str(), sizeof(buffer));

	double measured = (double)textOverlayFont->drawWrapped(nullptr, 0, 0, textOverlayWidth, buffer, 0);

	if (displayObject->height == 0) {
		warning("TextOverlay::measureText(): the display height is zero");

		return textOverlayFailed;
	}

	float percent = (float)(measured / (double)displayObject->height);

	*height = (float)(percent * 100.0);

	float fullWidth = 100.0f;

	memcpy(width, &fullWidth, sizeof(*width));
	return textOverlayFailed;
}

int TextOverlay::advanceLogRing(int force) {
	if (logRingAge <= 0 || force) {
		int head;

		logRingAge = (int)(int64)(engine->lucifer->lastRunningTimeScale * logLineSeconds);

		if (--logRingCount >= 0) {
			head = logRingHead;
		} else {
			logRingCount = 0;
			head = 0;
		}

		logRingHead = head + 1;
		if (logRingHead >= kLogLineCount) {
			logRingHead = 0;
		}

		return logRingHead;
	}

	if (logCountdownEnabled) {
		--logRingAge;
	}

	return logCountdownEnabled;
}

int TextOverlay::drawLogLines() {
	int result = logRingCount;
	float lineY = 0.0f;

	if (logRingCount > 0) {
		for (int i = 0; i < logRingCount; ++i) {
			uint32 measuredWidth;
			float measuredHeight = 0.0f;
			int slot = logRingHead + i;
			if (slot >= kLogLineCount) {
				slot -= kLogLineCount;
			}

			TextOverlayLine *line = &logRing[slot];

			drawText(30.0f, lineY, line->color, line->text);
			measureText(&measuredWidth, &measuredHeight, line->text);

			float sum = measuredHeight + lineY;

			lineY = sum;

			if (sum > (float)kPercentLimit) {
				return advanceLogRing(1);
			}

			result = logRingCount;
		}
	}

	return result;
}

GameImage::GameImage() : surface(nullptr), width(0), height(0), displaySized(false) {
	sourceFile[0] = 0;
	Common::strlcpy(name, kEmptyImageName, sizeof(name));
	destRect[0] = 0;
	destRect[1] = 0;
	destRect[2] = g_engine->lucifer->displayWidth;
	destRect[3] = g_engine->lucifer->displayHeight;
	sourceRect[0] = 0;
	sourceRect[1] = 0;
	sourceRect[2] = width;
	sourceRect[3] = height;
}

GameImage::~GameImage() {
	release();
}

void GameImage::resizeToDisplay(int oldWidth, int oldHeight) {
	Lucifer *lucifer = g_engine->lucifer;
	bool fullDestination = destRect[0] == 0 && destRect[1] == 0 && destRect[2] == oldWidth && destRect[3] == oldHeight;
	bool fullSource = sourceRect[0] == 0 && sourceRect[1] == 0 && sourceRect[2] == width && sourceRect[3] == height;

	if (surface && displaySized) {
		char fileName[256];

		Common::strlcpy(fileName, sourceFile, sizeof(fileName));
		release();
		surface = loadFile(fileName, &width, &height);
		displaySized = surface != nullptr;

		if (surface && fullSource) {
			setRect(0, 0, width, height, 1);
		}
	}

	if (fullDestination) {
		setRect(0, 0, lucifer->displayWidth, lucifer->displayHeight, 0);
	}
}

int GameImage::loadNamedImage(char *imageName) {
	GameImage *image = static_cast<GameImage *>(g_engine->imageList.find(imageName));
	if (image) {
		image->release();

		return image->load(imageName);
	}

	image = new GameImage();

	g_engine->imageList.append(image, nullptr);
	return image->load(imageName);
}

int GameImage::drawNamedImage(char *imageName) {
	GameImage *image = static_cast<GameImage *>(g_engine->imageList.find(imageName));
	if (!image) {
		return 0;
	}

	image->blit(0);
	return 1;
}

void GameImage::loadPointerBitmap(const char *bitmapName) {
	Display *display = g_engine->display;

	if (g_engine->lucifer->displayObject) {
		display->cursorSurface = loadBitmap(bitmapName, &display->cursorWidth, &display->cursorHeight);
	}
}

Graphics::Surface *GameImage::loadBitmap(const char *bitmapName, int *bitmapWidth, int *bitmapHeight) {
	Common::SeekableReadStream *stream = JfxStream::loadFile(Common::Path(bitmapName, '/').normalize());
	if (!stream) {
		return nullptr;
	}

	Image::BitmapDecoder decoder;
	bool decoded = decoder.loadStream(*stream);

	delete stream;

	if (!decoded) {
		return nullptr;
	}

	const Graphics::Surface *bitmap = decoder.getSurface();
	E3d::DisplayBase *displayObject = g_engine->lucifer->displayObject;

	*bitmapWidth = bitmap->w;
	*bitmapHeight = bitmap->h;

	if (!displayObject) {
		warning("GameImage::loadBitmap(): no display to create the surface for '%s'", bitmapName);

		return nullptr;
	}

	Graphics::Surface *created = new Graphics::Surface();

	created->create((int16)bitmap->w, (int16)bitmap->h, toGraphicsFormat(displayObject->format));
	drawBitmap(created, bitmap, 0, 0, 0, 0);
	return created;
}

int GameImage::drawBitmap(Graphics::Surface *destination, const Graphics::Surface *bitmap, int xSource, int ySource, int widthSource, int heightSource) {
	if (!bitmap || !destination) {
		return kBitmapFailure;
	}

	if (bitmap->format.bytesPerPixel < 2) {
		warning("GameImage::drawBitmap(): palettised bitmaps are not supported");

		return kBitmapFailure;
	}

	int sourceWidth = widthSource ? widthSource : bitmap->w;
	int sourceHeight = heightSource ? heightSource : bitmap->h;
	if (xSource < 0 || ySource < 0 || sourceWidth <= 0 || sourceHeight <= 0 || xSource + sourceWidth > bitmap->w || ySource + sourceHeight > bitmap->h) {
		warning("GameImage::drawBitmap(): the source rectangle is outside the bitmap");

		return kBitmapFailure;
	}

	Graphics::Surface *converted = bitmap->convertTo(destination->format);
	int bytes = destination->format.bytesPerPixel;

	for (int y = 0; y < destination->h; ++y) {
		int sourceY = ySource + (int)((int64)y * sourceHeight / destination->h);
		const byte *sourceRow = static_cast<const byte *>(converted->getBasePtr(0, sourceY));
		byte *destinationRow = static_cast<byte *>(destination->getBasePtr(0, y));

		for (int x = 0; x < destination->w; ++x) {
			int sourceX = xSource + (int)((int64)x * sourceWidth / destination->w);

			memcpy(destinationRow + x * bytes, sourceRow + sourceX * bytes, bytes);
		}
	}

	converted->free();
	delete converted;
	return 0;
}

int GameImage::load(char *fileName) {
	bool displayAvailable = g_engine->lucifer->displayObject != nullptr;
	if (displayAvailable) {
		if (TextStream::findSubstringNoCase(fileName, ".bmp")) {
			surface = loadBitmap(fileName, &width, &height);

			if (scumm_stricmp(name, kEmptyImageName) == 0) {
				setName(fileName);
			}
		} else {
			surface = loadFile(fileName, &width, &height);
			displaySized = surface != nullptr;
		}

		Common::strlcpy(sourceFile, fileName, sizeof(sourceFile));
		setRect(0, 0, width, height, 1);
	}

	return displayAvailable && surface;
}

Graphics::Surface *GameImage::loadFile(const char *fileName, int *imageWidth, int *imageHeight) {
	ZeroComicoEngine *engine = g_engine;
	Display *display = engine->display;
	E3d::DisplayBase *displayObject = engine->lucifer->displayObject;
	Common::Path path = Common::Path(fileName, '/').normalize();
	Common::SeekableReadStream *stream = JfxStream::loadFile(path);
	int32 probedWidth = 0;
	int32 probedHeight = 0;
	int32 probedFormat = 0;
	bool found = stream && ImageFile::probeJgf(stream, &probedWidth, &probedHeight, &probedFormat);

	delete stream;

	if (!found) {
		engine->debugLog->logError("Cant Find Iamge %s", fileName);

		return nullptr;
	}

	if (!displayObject) {
		warning("GameImage::loadFile(): no display to create the surface for '%s'", fileName);

		return nullptr;
	}

	Graphics::PixelFormat format = toGraphicsFormat(displayObject->format);
	Graphics::Surface *created = new Graphics::Surface();

	created->create((int16)displayObject->width, (int16)displayObject->height, format);

	if (!display->imageConversionTables) {
		display->imageConversionTables = display->imageConverter.buildTables(format);
	}

	display->imageConverter.setCurrentTables(display->imageConversionTables);

	void *block = DisplaySurface::lock(created, 0);
	if (block && ImageFile::loadConverted(path, created->w, created->h, &display->imageConverter, created)) {
		DisplaySurface::unlock(created);
		display->imageConverter.setCurrentTables(nullptr);

		*imageWidth = created->w;
		*imageHeight = created->h;

		return created;
	}

	if (block) {
		DisplaySurface::unlock(created);
	}

	engine->debugLog->logError("Cant Load Iamge %s", fileName);

	created->free();
	delete created;
	return nullptr;
}

int GameImage::blit(int keyed) {
	Graphics::Surface target;

	if (!surface) {
		return -1;
	}

	if (!lockDisplayBuffer(&target, false)) {
		return -1;
	}

	int destinationWidth = destRect[2] - destRect[0];
	int destinationHeight = destRect[3] - destRect[1];
	int sourceWidth = sourceRect[2] - sourceRect[0];
	int sourceHeight = sourceRect[3] - sourceRect[1];
	int result = 0;

	if (destRect[0] < 0 || destRect[1] < 0 || destRect[2] > target.w || destRect[3] > target.h || destinationWidth <= 0 || destinationHeight <= 0
	    || sourceRect[0] < 0 || sourceRect[1] < 0 || sourceRect[2] > surface->w || sourceRect[3] > surface->h || sourceWidth <= 0 || sourceHeight <= 0
	    || surface->format != target.format) {
		result = -1;
	} else {
		int bytes = target.format.bytesPerPixel;

		for (int y = 0; y < destinationHeight; ++y) {
			int sourceY = sourceRect[1] + (int)((int64)y * sourceHeight / destinationHeight);
			const byte *sourceRow = static_cast<const byte *>(surface->getBasePtr(0, sourceY));
			byte *destinationRow = static_cast<byte *>(target.getBasePtr(destRect[0], destRect[1] + y));

			for (int x = 0; x < destinationWidth; ++x) {
				int sourceX = sourceRect[0] + (int)((int64)x * sourceWidth / destinationWidth);
				const byte *pixel = sourceRow + sourceX * bytes;

				if (keyed) {
					uint32 value = bytes == 2 ? READ_UINT16(pixel) : READ_UINT32(pixel);
					if (value <= kColorSpaceHigh) {
						continue;
					}
				}

				memcpy(destinationRow + x * bytes, pixel, bytes);
			}
		}
	}

	unlockDisplayBuffer();
	return result;
}

void GameImage::setRect(int left, int top, int right, int bottom, int which) {
	if (!which) {
		destRect[1] = top;
		destRect[0] = left;
		destRect[2] = right;
		destRect[3] = bottom;
	}

	if (which == 1) {
		sourceRect[1] = top;
		sourceRect[0] = left;
		sourceRect[2] = right;
		sourceRect[3] = bottom;
	}
}

void GameImage::release() {
	if (surface) {
		surface->free();

		delete surface;
		surface = nullptr;
	}
}

void *DisplaySurface::lock(Graphics::Surface *surface, int) {
	return surface->getPixels();
}

int DisplaySurface::unlock(Graphics::Surface *) {
	return 0;
}

Display::Display(ZeroComicoEngine *owner) : engine(owner), captureSurface(nullptr), cursorSurface(nullptr), cursorWidth(0), cursorHeight(0), cursorVisible(1), cursorHideCounter(0), frameCount(0),
	framesSinceReset(0), imageConversionTables(nullptr) {
}

Display::~Display() {
	if (captureSurface) {
		captureSurface->free();

		delete captureSurface;
		captureSurface = nullptr;
	}

	if (cursorSurface) {
		cursorSurface->free();

		delete cursorSurface;
		cursorSurface = nullptr;
	}

	delete imageConversionTables;
	imageConversionTables = nullptr;
}

int Display::captureFrame() {
	Graphics::Surface source;

	if (!lockDisplayBuffer(&source, false)) {
		return 0;
	}

	if (!captureSurface) {
		captureSurface = new Graphics::Surface();

		captureSurface->create(source.w, source.h, source.format);
	}

	for (int y = 0; y < source.h && y < captureSurface->h; ++y) {
		memcpy(captureSurface->getBasePtr(0, y), source.getBasePtr(0, y), MIN<int>(source.w, captureSurface->w) * source.format.bytesPerPixel);
	}

	unlockDisplayBuffer();
	return 0;
}

int Display::restoreFrame() {
	Graphics::Surface target;

	if (!captureSurface) {
		return 0;
	}

	E3d::DisplayDevice *device = engine->lucifer->api->displayDevice;
	E3d::DisplayBase *displayObject = engine->lucifer->displayObject;

	if (device && device->renderDevice && displayObject && captureSurface->w == (int16)displayObject->width && captureSurface->h == (int16)displayObject->height) {
		device->renderDevice->discardBackBuffer();
	}

	if (!lockDisplayBuffer(&target, false)) {
		return 0;
	}

	for (int y = 0; y < target.h && y < captureSurface->h; ++y) {
		memcpy(target.getBasePtr(0, y), captureSurface->getBasePtr(0, y), MIN<int>(target.w, captureSurface->w) * target.format.bytesPerPixel);
	}

	unlockDisplayBuffer();
	return 0;
}

int Display::setCursorVisible(int visible) {
	if (!visible || cursorVisible) {
		if (!visible && cursorVisible == 1) {
			CursorMan.showMouse(false);
			cursorVisible = 0;
		}
	} else {
		cursorVisible = 1;
	}

	return 0;
}

void Display::resetFrameCounter() {
	framesSinceReset = 0;
}

int Display::onFrame() {
	int result;

	++frameCount;
	++framesSinceReset;

	if ((uint32)cursorHideCounter == (uint32)(int64)(5.0f * engine->gameTick->ticksPerSecond)) {
		result = setCursorVisible(0);
	} else {
		result = setCursorVisible(1);
		++cursorHideCounter;
	}

	if (engine->creditsLineIndex > -1 && !engine->creditsHold) {
		return ++engine->creditsFrameCount;
	}

	return result;
}

TextConsole::TextConsole() : blinkCounter(0), length(0), cursor(0), viewStart(0), font(nullptr), frameCounter(0), tokenReader(nullptr) {
	memset(text, 0, sizeof(text));
	memset(display, 0, sizeof(display));
	memset(keyBuffer, 0, sizeof(keyBuffer));
}

TextConsole::~TextConsole() {
	delete font;
	font = nullptr;
	delete tokenReader;
	tokenReader = nullptr;
}

void TextConsole::clear() {
	blinkCounter = 0;
	length = 0;
	cursor = 0;
	viewStart = 0;
	memset(text, 0, sizeof(text));
	memset(display, 0, sizeof(display));
}

void TextConsole::onChar(int *charCode) {
	ZeroComicoEngine *engine = g_engine;
	TextConsole *editor = &engine->console;

	engine->lucifer->lastCharacter = *charCode;

	if (engine->keyInput->consoleActive) {
		memset(editor->keyBuffer, 0, sizeof(editor->keyBuffer));
		engine->lucifer->readKeyboard(editor->keyBuffer);
		editor->updateLineEditor(editor->keyBuffer);
	}
}

int TextConsole::parseCommand(char *command) {
	ZeroComicoEngine *engine = g_engine;
	char word[kBufferSize];

	if (!tokenReader) {
		tokenReader = new TokenReader(engine);
	}

	tokenReader->setMemorySource(command, (int32)strlen(command));

	while (getToken(word) >= 0) {
		if (scumm_stricmp(word, "Load") == 0) {
			if (getToken(word) < 0) {
				break;
			}

			engine->loadState = 2;
			Common::strlcpy(engine->pendingSaveFileName, word, sizeof(engine->pendingSaveFileName));
		}

		if (scumm_stricmp(word, "Save") == 0) {
			if (getToken(word) < 0) {
				break;
			}

			engine->namedSaveRequested = 1;
			Common::strlcpy(engine->pendingSaveFileName, word, sizeof(engine->pendingSaveFileName));
		}

		if (scumm_stricmp(word, "Collision") == 0) {
			if (getToken(word) < 0) {
				break;
			}

			if (scumm_stricmp(word, "false") == 0) {
				engine->characterCombat->collisionEnabled = 0;
			}

			if (scumm_stricmp(word, "true") == 0) {
				Character *mainCharacter = engine->world.mainCharacter;

				engine->characterCombat->collisionEnabled = 1;

				if (mainCharacter && mainCharacter->entity) {
					mainCharacter->entity->getVector(&mainCharacter->lastGoodPosition, 0);
					mainCharacter->flags &= ~(uint32)kCharacterCollisionFlag;
				} else {
					warning("TextConsole::parseCommand(): there is no main character body");
				}
			}
		}
	}

	tokenReader->setMode(8, nullptr);
	return 0;
}

int TextConsole::handleKeys() {
	ZeroComicoEngine *engine = g_engine;
	KeyInput *keys = engine->keyInput;
	TextConsole *editor = &engine->console;
	uint8 *keyState = keys->keyState;
	if (keys->consoleActive || !(keyState[kKeyTab] & kKeyDownMask) || keys->consoleTabWasDown) {
		if (keys->consoleActive) {
			if (!(keyState[kKeyTab] & kKeyDownMask) || keys->consoleTabWasDown) {
				if (!(keyState[kKeyEnter] & kKeyDownMask) || keys->consoleEnterWasDown) {
					if (keyState[keys->actions[kActionSkip].scanCode] & kKeyDownMask) {
						editor->clear();
					} else {
						engine->lucifer->setCharHook(onChar);
					}
				} else {
					editor->parseCommand(editor->text);
					editor->clear();
				}

				keys->consoleEnterWasDown = keyState[kKeyEnter] & kKeyDownMask;
			} else {
				keys->consoleActive = 0;
			}

			keys->consoleTabWasDown = keyState[kKeyTab] & kKeyDownMask;

			memset(keyState, 0, sizeof(keys->keyState));
		} else {
			keys->consoleTabWasDown = keyState[kKeyTab] & kKeyDownMask;
		}
	} else {
		keys->consoleTabWasDown = keyState[kKeyTab] & kKeyDownMask;
		keys->consoleActive = 1;
	}

	return 1;
}

int TextConsole::getToken(char *token) {
	return tokenReader->getToken(0, token);
}

int TextConsole::printableChar(char c) {
	if (c < 32 || c == 127) {
		return 0;
	}

	return c;
}

void TextConsole::updateLineEditor(const uint8 *keys) {
	ZeroComicoEngine *engine = g_engine;
	KeyInput *keyInput = engine->keyInput;

	++blinkCounter;

	if (!keys) {
		keys = engine->lucifer->keyboardState;
	}

	++frameCounter;

	if (keys[kKeyBackspace] & kKeyDownMask) {
		if (length > 0 && cursor > 0) {
			int shift = cursor - 1;
			while (shift < length + 1) {
				text[shift] = text[shift + 1];
				++shift;
			}

			if (cursor == viewStart) {
				--viewStart;
			}

			--length;
			--cursor;
		}
	}

	if (keys[kKeyDelete] & kKeyDownMask) {
		if (length > 0 && cursor < length) {
			int shift = cursor;
			while (shift < length + 1) {
				text[shift] = text[shift + 1];
				++shift;
			}

			--length;
		}

		return;
	}

	if (keys[kKeyLeft] & kKeyDownMask) {
		if (cursor > 0) {
			if (cursor - viewStart <= 0) {
				--viewStart;
			}

			--cursor;
		}

		return;
	}

	if (keys[kKeyRight] & kKeyDownMask) {
		if (cursor < length) {
			if (cursor - viewStart >= kViewWidth) {
				++viewStart;
			}

			++cursor;
		}

		return;
	}

	if (keys[kKeyHome] & kKeyDownMask) {
		cursor = 0;
		viewStart = 0;

		return;
	}

	if (keys[kKeyEnd] & kKeyDownMask) {
		cursor = length;
		if (cursor >= kViewWidth) {
			viewStart = cursor - kViewWidth;
		} else {
			viewStart = 0;
		}

		return;
	}

	if (engine->lucifer->anyKeyDown(nullptr)) {
		int typed = printableChar((char)engine->lucifer->getLastChar());
		if (typed) {
			if (!(keys[kKeyBackspace] & kKeyDownMask)) {
				if (length < kMaxLength && !(keys[kKeyRightShift] & kKeyDownMask)) {
					if (!keyInput->consoleOverwriteMode) {
						for (int i = length + 1; i >= cursor; --i) {
							text[i + 1] = text[i];
						}
					}

					text[cursor] = (char)typed;

					if (cursor - viewStart >= kViewWidth) {
						++viewStart;
					}

					if (!keyInput->consoleOverwriteMode || length == cursor) {
						++length;
					}

					++cursor;
				}
			}
		}
	}

	if (!keyInput->consoleInsertKeyWasDown && (keys[kKeyInsert] & kKeyDownMask)) {
		keyInput->consoleOverwriteMode = keyInput->consoleOverwriteMode == 0;
	}

	keyInput->consoleInsertKeyWasDown = keys[kKeyInsert] & kKeyDownMask;
}

int TextConsole::drawLine() {
	ZeroComicoEngine *engine = g_engine;

	if (!font) {
		font = engine->textOverlay->createFont("MS Serif", 4.0f);
	}

	Common::strlcpy(display, text, sizeof(display));

	for (int i = length + 1; i >= cursor; --i) {
		display[i + 1] = display[i];
	}

	if (blinkCounter % 20 <= 10) {
		display[cursor] = 92;
	} else {
		display[cursor] = 47;
	}

	int visible = kViewWidth;

	if (length - viewStart < kViewWidth) {
		visible = length - viewStart;
	}

	for (int i = 0; i < visible + 1; ++i) {
		display[i] = display[i + viewStart];
	}

	display[visible + 1] = 0;

	engine->textOverlay->setFont(font);
	engine->textOverlay->drawText(1.0f, 90.0f, 65280, "%s", display);
	return engine->textOverlay->setFont(nullptr);
}

} // End of namespace ZeroComico
