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

static const int kKeyEscape = 1;
static const int kKeyBackspace = 14;
static const int kKeyTab = 15;
static const int kKeyEnter = 28;
static const int kKeyRightShift = 54;
static const int kKeyHome = 199;
static const int kKeyUp = 200;
static const int kKeyLeft = 203;
static const int kKeyRight = 205;
static const int kKeyEnd = 207;
static const int kKeyDown = 208;
static const int kKeyInsert = 210;
static const int kKeyDelete = 211;
static const int kActionOperate = 1;
static const int kActionSkip = 36;
static const int kSlotColor = 0xFFE84C;
static const int kSelectedSlotColor = 0xEB7400;
static const int kSoundPlayMode = 8;
static const int kSelectBlockTicks = 14;
static const int kSelectResetTicks = 11000;
static const int kSelectResetStep = 1000;
static const int kSelectIdleTicks = 10000;
static const int kCharacterCollisionFlag = 2;
static const int kEntityHiddenFlag = 32;
static const int kEntityFlagBodyHidden = 0x2000000;
static const int kAnimStatusPlaying = 2;
static const int kDisplayLockBack = 0;
static const int kDisplayLockPrimary = 2;
static const int kPercentLimit = 100;
static const int kOverlayLayerKind = 10;
static const int kMaterialLayerKind = 8;
static const int kPixmapLayerKind = 9;
static const int kKeepPosition = -8369672;
static const uint32 kColorSpaceHigh = 0x8080;
static const int kBitmapFailure = -2147467259;
static const float kPercentScale = 0.0099999998f;
static const char kEmptyImageName[] = "._._Empty";

static bool readToken(ZeroComicoEngine *engine, TextStream *stream, char *buffer) {
	int32 result = stream->getToken(buffer);
	if (result < 0) {
		engine->_debugLog->logError("Errore nel parsing %d", DebugLog::parseErrorCode(result));

		return false;
	}

	return true;
}

static bool readBoundedToken(ZeroComicoEngine *engine, TextStream *stream, char *destination, uint32 size, const char *what) {
	char buffer[TextStream::kTokenBufferSize];

	if (!readToken(engine, stream, buffer)) {
		return false;
	}

	DebugLog::copyBounded(destination, size, buffer, what);
	return true;
}

static float computeAngleStep(int32 slotCount) {
	if (slotCount == 0) {
		warning("Interface: the carousel has no slots");

		return 0.0f;
	}

	float step = (float)(360.0 / (double)slotCount);

	step = (float)(step * 3.141592653589793);

	return (float)(step / 180.0);
}

static void setSlotColor(Interface *carousel, int index, int color) {
	if (!carousel->_slotLayers || index < 0 || index >= carousel->_slotCount || !carousel->_slotLayers[index]) {
		warning("Interface: slot %d has no layer", index);

		return;
	}

	carousel->_slotLayers[index]->setColor(color, 0);
}

static bool lockDisplayBuffer(ZeroComicoEngine *engine, Graphics::Surface *surface, bool primary) {
	E3d::DisplayBase *displayObject = engine->_lucifer->_displayObject;
	if (!displayObject) {
		return false;
	}

	uint8 *pixels = displayObject->lock(primary ? kDisplayLockPrimary : kDisplayLockBack);
	if (!pixels) {
		return false;
	}

	surface->init((int16)displayObject->_width, (int16)displayObject->_height, (int16)displayObject->_pitch, pixels, E3d::DisplayBase::toGraphicsFormat(displayObject->_format));
	return true;
}

static void unlockDisplayBuffer(ZeroComicoEngine *engine) {
	engine->_lucifer->_displayObject->unlock(0);
}

static bool initTextOverlay(TextOverlay *overlay) {
	E3d::DisplayBase *displayObject = overlay->_engine->_lucifer->_displayObject;

	if (overlay->_textOverlayReady) {
		return true;
	}

	overlay->_textOverlayPrimary = 0;

	float fontScale = (float)((double)displayObject->_height * 4.5);
	int height = (int)(int64)(float)(fontScale * 0.01);

	if (!overlay->_defaultTextStyle.create("times", height)) {
		overlay->_textOverlayFailed = 1;

		return false;
	}

	if (!overlay->_textOverlayFont) {
		overlay->_textOverlayFont = &overlay->_defaultTextStyle;
	}

	overlay->_textOverlayWidth = displayObject->_width;
	overlay->_textOverlayReady = 1;
	return true;
}

TextTable::TextTable(const char *tableName) : _lineCount(0), _cursor(0) {
	memset(_lines, 0, sizeof(_lines));

	if (tableName) {
		setName(tableName);
	}
}

TextTable::TextTable() : _lineCount(0), _cursor(0) {
	memset(_lines, 0, sizeof(_lines));
}

TextTable::~TextTable() {
	freeLines();
}

void TextTable::freeLines() {
	for (int i = 0; i < kMaxLines; ++i) {
		if (_lines[i]) {
			delete[] _lines[i];
		}
	}

	memset(_lines, 0, sizeof(_lines));
	_lineCount = 0;
}

const char *TextTable::getLine(uint32 index) {
	if (index >= (uint32)kMaxLines) {
		return "not available";
	}

	return _lines[index];
}

void TextTable::rewind() {
	_cursor = 0;
}

char *TextTable::next() {
	if (++_cursor > _lineCount) {
		_cursor = 1;
	}

	char *line = _lines[_cursor - 1];
	if (!line || *line != '+') {
		return line;
	}

	TextTable *redirect = static_cast<TextTable *>(g_engine->_textTableList.find(line + 1));
	if (redirect) {
		return redirect->next();
	}

	return next();
}

void TextTable::reset() {
	_lineCount = 0;
	_cursor = 0;
}

int TextTable::addLine(const char *line) {
	if (strlen(line) < (size_t)kMaxLineLength) {
		if (!_lines[_lineCount]) {
			_lines[_lineCount] = new char[kLineBufferSize];
		}

		Common::strlcpy(_lines[_lineCount], line, kLineBufferSize);

		if (++_lineCount >= kMaxLines) {
			_lineCount = 0;
		}
	}

	return 1;
}

int TextTable::load(TextStream *stream, char *speaker) {
	ZeroComicoEngine *engine = g_engine;
	char line[TextStream::kTokenBufferSize];
	int32 previousLimit = stream->setTokenLimit(kMaxLineLength);

	if (!speaker) {
		speaker = engine->_world._defaultTextTableSpeaker;
	}

	bool noSpeaker = scumm_stricmp(speaker, "none") == 0;

	if (!engine->_speechTracingOnlyCutScene) {
		engine->_speech->trace("\n// TextTable %s for speaker: %s\n", _name, speaker);
	}

	while (stream->getToken(line) >= 0 && strcmp(line, "NULL") != 0) {
		if (!noSpeaker && !engine->_speechTracingOnlyCutScene && line[0] != '+') {
			engine->_speech->registerText(speaker, line);
		}

		addLine(line);
	}

	stream->setTokenLimit(previousLimit);
	return 1;
}

Inventory::Inventory() : _itemCount(0), _selectedCount(0), _selectedIndex(-1) {
	memset(_items, 0, sizeof(_items));
}

Inventory::~Inventory() {
}

int Inventory::isSelectedItem(GameObject *item) {
	return _selectedCount > 0 && _items[_selectedIndex] == item;
}

int Inventory::isSelectedIndex(int index) {
	return _selectedCount > 0 && _selectedIndex == index;
}

GameObject *Inventory::getSelectedItemIfNamed(const char *itemName) {
	if (_selectedCount <= 0 || !_items[_selectedIndex] || scumm_stricmp(_items[_selectedIndex]->_name, itemName) != 0) {
		return nullptr;
	}

	return _items[_selectedIndex];
}

GameObject *Inventory::getItem(int index) {
	if (index < 0 || index >= _itemCount) {
		return nullptr;
	}

	return _items[index];
}

int Inventory::indexOfItem(GameObject *item) {
	for (int i = 0; i < _itemCount; ++i) {
		if (_items[i] == item) {
			return i;
		}
	}

	return -1;
}

int Inventory::indexOfName(const char *itemName) {
	for (int i = 0; i < _itemCount; ++i) {
		if (scumm_stricmp(_items[i]->_name, itemName) == 0) {
			return i;
		}
	}

	return -1;
}

int Inventory::insertItem(GameObject *item, int index) {
	if (_itemCount + 1 >= kMaxItems) {
		return 0;
	}

	if (index < 0 || index >= kMaxItems) {
		warning("Inventory::insertItem(): index %d is out of range", index);

		return 0;
	}

	for (int i = _itemCount; i >= index; --i) {
		_items[i + 1] = _items[i];
	}

	if (_selectedCount > 0 && _selectedIndex >= index) {
		++_selectedIndex;
	}

	_items[index] = item;
	++_itemCount;
	return 1;
}

int Inventory::removeItem(int index) {
	if (_itemCount <= 0) {
		return 0;
	}

	if (index < 0) {
		warning("Inventory::removeItem(): index %d is out of range", index);

		return 0;
	}

	getItem(index);
	deselect(index);
	--_itemCount;

	for (int i = index; i < _itemCount; ++i) {
		_items[i] = _items[i + 1];
	}

	if (_selectedCount > 0 && _selectedIndex >= index) {
		--_selectedIndex;
	}

	return 1;
}

int Inventory::select(int index) {
	if (index >= kMaxItems) {
		return 0;
	}

	if (index < 0) {
		warning("Inventory::select(): index %d is out of range", index);

		return 0;
	}

	if (_selectedCount >= 1) {
		warning("Inventory::select(): an item is already selected");

		return 1;
	}

	_selectedIndex = index;
	++_selectedCount;
	return 1;
}

int Inventory::deselect(int index) {
	if (_selectedCount <= 0 || index >= kMaxItems) {
		return 0;
	}

	if (_selectedIndex != index) {
		return 0;
	}

	_selectedIndex = -1;
	--_selectedCount;
	return 1;
}

int Inventory::getSelectedIndex() {
	if (_selectedCount) {
		return _selectedIndex;
	}

	return -2;
}

int Inventory::containsItem(GameObject *item) {
	for (int i = 0; i < _itemCount; ++i) {
		if (_items[i] == item) {
			return 1;
		}
	}

	return 0;
}

DialogSentence::DialogSentence(World *world, char *nick, char *sentence, ZeroComicoEngine *engine) : _speaker(nullptr), _text(nullptr), _textLength(0) {
	_text = Dialog::collapseWhitespace(sentence, engine);
	_textLength = (int32)strlen(_text);

	for (Character *character = static_cast<Character *>(world->_characters._first); character; character = static_cast<Character *>(character->_next)) {
		if (scumm_stricmp(nick, character->_nickname) == 0) {
			_speaker = character;

			return;
		}
	}

	engine->_debugLog->logError("Error searching the nick name %s", nick);
}

DialogSentence::~DialogSentence() {
	delete[] _text;
	_text = nullptr;
}

DialogAnswer::DialogAnswer(char *sentence, ZeroComicoEngine *engine) : _flags(0), _text(nullptr) {
	memset(_tag, 0, sizeof(_tag));

	_text = Dialog::collapseWhitespace(sentence, engine);
}

DialogAnswer::~DialogAnswer() {
	delete[] _text;
	_text = nullptr;
}

Dialog::Dialog(ZeroComicoEngine *engine) : _otherSpeaker(nullptr), _lastAnswer(nullptr), _engine(engine) {
}

Dialog::~Dialog() {
}

void Dialog::freeLists() {
	NamedNode *following;

	for (NamedNode *node = _sentences._first; node; node = following) {
		following = node->_next;

		delete static_cast<DialogSentence *>(node);
	}

	_sentences.clear();

	for (NamedNode *node = _answers._first; node; node = following) {
		following = node->_next;

		delete static_cast<DialogAnswer *>(node);
	}

	_answers.clear();
}

char *Dialog::collapseWhitespace(char *text, ZeroComicoEngine *engine) {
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

	if (engine->_verboseParsing) {
		engine->_debugLog->logError("t: %s", result);
	}

	return result;
}

int Dialog::parse(World *world, Character *character, TextStream *stream) {
	char token[TextStream::kTokenBufferSize];
	char value[TextStream::kTokenBufferSize];
	DialogSentence *sentence = nullptr;
	DialogAnswer *answer = nullptr;
	int32 answerCount = 0;
	bool finished = false;

	stream->setFlags(stream->getFlags() & ~kTextMacros);

	if (!_engine->_speechTracingOnlyCutScene) {
		_engine->_speech->trace("\n\n// Dialog %s\n", _name);
	}

	while (true) {
		if (finished || stream->getToken(token) < 0) {
			stream->setFlags(stream->getFlags() | kTextMacros);

			return 1;
		}

		_engine->_progressCounter += 2;

		if (scumm_stricmp(token, "}") == 0) {
			if (!_engine->_speechTracingOnlyCutScene) {
				_engine->_speech->trace("// --------\n");
			}

			finished = true;

			continue;
		}

		if (scumm_stricmp(token, "{") == 0 || scumm_stricmp(token, "#exit") == 0) {
			continue;
		}

		if (scumm_stricmp(token, "Begin") == 0) {
			bool answersEnded = false;

			if (!_engine->_speechTracingOnlyCutScene) {
				_engine->_speech->trace("// --Dialog %s , Answares List:\n", _name);
			}

			answerCount = 0;

			while (stream->getToken(value) >= 0) {
				if (scumm_stricmp(value, "end") == 0) {
					answersEnded = true;

					break;
				}

				if (scumm_stricmp(value, "afterchoice") == 0 || scumm_stricmp(value, "after") == 0) {
					_afterCode.compile(stream, world, character, "end", 3);
				} else if (scumm_stricmp(value, "beforechoice") == 0 || scumm_stricmp(value, "before") == 0) {
					_beforeCode.compile(stream, world, character, "end", 3);
				} else if (value[0] == '#') {
					if (answer) {
						if (scumm_stricmp(value + 1, "off") == 0) {
							answer->_flags |= DialogAnswer::kFlagHidden;
						}

						if (scumm_stricmp(value + 1, "fix") == 0) {
							answer->_flags |= DialogAnswer::kFlagFixed;
						}

						if (scumm_stricmp(value + 1, "exit") == 0) {
							answer->_flags |= DialogAnswer::kFlagExit;
						}
					}
				} else if (value[0] == '@') {
					if (answer) {
						DebugLog::copyBounded(answer->_tag, sizeof(answer->_tag), value + 1, "Dialog::parse(): the dialog tag");
					}
				} else {
					char number[16];

					answer = new DialogAnswer(value, _engine);
					snprintf(number, sizeof(number), "%d", answerCount);
					answer->setName(number);
					_answers.append(answer, nullptr);
					++answerCount;

					if (!_engine->_speechTracingOnlyCutScene) {
						_engine->_speech->registerText(character->_name, answer->_text);
					}
				}
			}

			if (!answersEnded) {
				return _engine->_debugLog->logError("Error reading dialog %s sentence!", _name);
			}

			continue;
		}

		if (scumm_stricmp(token, "do") != 0) {
			if (stream->getToken(value) < 0) {
				return _engine->_debugLog->logError("Error reading dialog %s sentence!", _name);
			}

			sentence = new DialogSentence(world, token, value, _engine);
			_sentences.append(sentence, nullptr);

			if (!_engine->_speechTracingOnlyCutScene) {
				if (sentence->_speaker) {
					_engine->_speech->registerText(sentence->_speaker->_name, sentence->_text);
				} else {
					warning("Dialog::parse(): the sentence of dialog %s has no speaker", _name);
				}
			}
		} else if (sentence) {
			sentence->_code.compile(stream, world, character, "end", 3);
		} else {
			_engine->_debugLog->logError("Error reanding do before a sentence declaration in dialog %s", _name);
		}
	}
}

Interface::Interface(char *interfaceName, ZeroComicoEngine *engine) : _isOpen(0), _closeRequested(0), _slotHolder(nullptr), _camera(nullptr), _entity(nullptr), _savedCameraEntity(nullptr), _savedCameraMode(0), _hiddenEntities(nullptr),
	_animTable(nullptr), _dataSet(nullptr), _slotLayers(nullptr), _state(0), _rotation(0), _ticksSinceSelect(kSelectIdleTicks), _selectKeyWasDown(0), _angleStep(0.0f), _startAngle(0.0f), _angleSpeed(0.0f), _slotCount(0),
	_centerIndex(0), _turnSpeed(0.0f), _animOpen(0), _animClose(0), _animInventoryToMenu(0), _animMenuToInventory(0), _animInventoryToExamine(0), _animExamineToInventory(0), _carouselDirty(0),
	_selectedItem(nullptr), _combineFlag(0), _engine(engine) {
	setName(interfaceName);
	memset(_samples, 0, sizeof(_samples));
	_linkedTo[0] = 0;
	_itemSlotPrefix[0] = 0;
	_slotLayerPrefix[0] = 0;
}

Interface::~Interface() {
	delete _dataSet;
	_dataSet = nullptr;
	delete _hiddenEntities;
	_hiddenEntities = nullptr;
	delete[] _slotLayers;
	_slotLayers = nullptr;
}

int Interface::parse(World *world, Character *character, TextStream *stream) {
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
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			_entity = world->_scene->findEntity(value);
			if (!_entity) {
				return _engine->_debugLog->logError("Cant find iface object %s", value);
			}
		} else if (scumm_stricmp(token, "linked_to:") == 0) {
			if (!readBoundedToken(_engine, stream, _linkedTo, sizeof(_linkedTo), "Interface::parse(): the link name")) {
				return 0;
			}
		} else if (scumm_stricmp(token, "Camera:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			_camera = world->_scene->findEntity(value);
			if (!_camera) {
				return _engine->_debugLog->logError("Cant find iface camera %s", value);
			}
		} else if (scumm_stricmp(token, "SlotHolder:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			_slotHolder = world->_scene->findEntity(value);
			if (!_slotHolder) {
				return _engine->_debugLog->logError("Cant find iface holder %s", value);
			}
		} else if (scumm_stricmp(token, "Data:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			_dataSet = world->_scene->newEntitySet(1, value, "createdset", 0, 0);
		} else if (scumm_stricmp(token, "inventory_to_menu:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			if (_entity) {
				_animInventoryToMenu = _entity->findAnimIndex(value);
				if (_animInventoryToMenu < 0) {
					return _engine->_debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "menu_to_inventory:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			if (_entity) {
				_animMenuToInventory = _entity->findAnimIndex(value);
				if (_animMenuToInventory < 0) {
					return _engine->_debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "inventory_to_examine:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			if (_entity) {
				_animInventoryToExamine = _entity->findAnimIndex(value);
				if (_animInventoryToExamine < 0) {
					return _engine->_debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "examine_to_inventory:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			if (_entity) {
				_animExamineToInventory = _entity->findAnimIndex(value);
				if (_animExamineToInventory < 0) {
					return _engine->_debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "open:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			if (_entity) {
				_animOpen = _entity->findAnimIndex(value);
				if (_animOpen < 0) {
					return _engine->_debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "close:") == 0) {
			if (!readToken(_engine, stream, value)) {
				return 0;
			}

			if (_entity) {
				_animClose = _entity->findAnimIndex(value);
				if (_animClose < 0) {
					return _engine->_debugLog->logError("Cant enum anim %s in character %s", value, token);
				}
			}
		} else if (scumm_stricmp(token, "turn_speed:") == 0) {
			stream->readFloat(&_turnSpeed, 0);
		} else if (scumm_stricmp(token, "slot_name:") == 0) {
			stream->readInt(&_slotCount, 0);

			if (!readBoundedToken(_engine, stream, _itemSlotPrefix, sizeof(_itemSlotPrefix), "Interface::parse(): the slot name")) {
				return 0;
			}

			if (!readBoundedToken(_engine, stream, _slotLayerPrefix, sizeof(_slotLayerPrefix), "Interface::parse(): the slot name")) {
				return 0;
			}

			_angleStep = computeAngleStep(_slotCount);

			if (_turnSpeed == 0.0f) {
				warning("Interface::parse(): turn_speed is zero in interface %s", _name);

				_angleSpeed = 3.4028235e+38f;
			} else {
				_angleSpeed = (float)((double)_angleStep / (double)_turnSpeed);
			}
		} else if (scumm_stricmp(token, "start_angle:") == 0) {
			int32 angleIndex;

			stream->readInt(&angleIndex, 0);

			_startAngle = (float)((double)angleIndex * (double)_angleStep);
		} else if (scumm_stricmp(token, "samples:") == 0) {
			for (int i = 0; i < kSampleCount && stream->getToken(1, value) > 0; ++i) {
				_samples[i] = _engine->_audioManager->findSample(value, 0);

				if (!_samples[i]) {
					_engine->_debugLog->logError("Can't find sample %s in scene", value);
				}
			}
		} else if (scumm_stricmp(token, "combineobj:") == 0) {
			_combineCode.clear();

			if (!_combineCode.compile(stream, world, character, "end", 3)) {
				return _engine->_debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "HidingCode:") == 0) {
			_hidingCode.clear();

			if (!_hidingCode.compile(stream, world, character, "end", 3)) {
				return _engine->_debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "Menu:") == 0) {
			_menuCode.clear();

			if (!_menuCode.compile(stream, world, character, "end", 3)) {
				return _engine->_debugLog->logError("Error Compiling Code");
			}
		}
	}

	if (_entity) {
		_animTable = _entity->buildAnimTable(nullptr, nullptr, 0);
		if (_animTable) {
			_entity->setVector(&_animTable[0].startPosition, 0);
			_entity->setMatrix(3, &_animTable[0].startMatrix);
		}
	}

	if (_slotHolder) {
		_slotHolder->setVectorRaw(0.0f, 0.0f, 0.0f, 0);
		_slotHolder->rotate(3, 0.0f, 0.0f, 0.0f, 0.0f);
		_slotHolder->playAnim(0, 1);

		if (_linkedTo[0] != '0') {
			if (_entity) {
				_entity->linkBody(_slotHolder, _linkedTo);
			} else {
				warning("Interface::parse(): interface %s links the slot holder but has no body", _name);
			}
		}

		char *holderName = _slotHolder->getName();

		_slotHolder->setChildHook(holderName, CameraSystem::spotCameraStep, this);
	}

	if (_slotCount > 0) {
		_slotLayers = new Layer *[_slotCount];

		for (int i = 0; i < _slotCount; ++i) {
			Common::String slotName = Common::String::format("%s%02d", _slotLayerPrefix, i + 1);

			_slotLayers[i] = world->_scene->getLayer(slotName.c_str(), kMaterialLayerKind, nullptr);
		}

		refreshSlots(-1, nullptr, 0);
	} else if (_slotCount < 0) {
		warning("Interface::parse(): slot count %d is negative", _slotCount);
	}

	return 1;
}

int Interface::refreshSlots(int index, Inventory *inventory, int keepSelection) {
	int result = 0;

	if (inventory && inventory->_itemCount > 0) {
		result = inventory->isSelectedIndex(index);
		if (result) {
			if (keepSelection) {
				return result;
			}

			if (_samples[kSampleDeselect]) {
				_samples[kSampleDeselect]->play(0, kSoundPlayMode);
			}

			inventory->deselect(index);
		} else if (inventory->_selectedCount) {
			Interface *mainInterface = _engine->_world._mainCharacter->_interfaceObject;

			_selectedItem = inventory->getItem(index);
			_combineFlag = 0;

			if (mainInterface->_combineCode._first) {
				while (mainInterface->_combineCode.run()) {
				}
			}

			if (_combineFlag) {
				if (_samples[kSampleCombineDone]) {
					_samples[kSampleCombineDone]->play(0, kSoundPlayMode);
				}
			} else if (_samples[kSampleCombineFailed]) {
				_samples[kSampleCombineFailed]->play(0, kSoundPlayMode);
			}

			_selectedItem = nullptr;
		} else {
			if (_samples[kSampleSelect]) {
				_samples[kSampleSelect]->play(0, kSoundPlayMode);
			}

			inventory->select(index);
		}
	}

	for (int i = 0; i < kVisibleSlots; ++i) {
		setSlotColor(this, i, kSlotColor);
	}

	for (int i = index - kCarouselReach; i < index + kCarouselReach; ++i) {
		if (i >= 0 && inventory && i < inventory->_itemCount) {
			if (inventory->isSelectedIndex(i)) {
				setSlotColor(this, i % kVisibleSlots, kSelectedSlotColor);
			}
		}
	}

	return index + kCarouselReach;
}

int Interface::open(World *world, Character *character, int skipCarousel) {
	if (_hiddenEntities) {
		_hiddenEntities->clear();
	} else {
		_hiddenEntities = new EntitySet("HidedNtts", _engine);
	}

	_savedCameraEntity = world->_currentCameraEntity;
	_savedCameraMode = world->_currentCameraMode;

	if (world->_scene->_entities._liveCount) {
		world->_scene->_entities.beginIterate(0, nullptr);

		for (Entity *hidden = world->_scene->_entities.next(); hidden; hidden = world->_scene->_entities.next()) {
			if (hidden->testFlag(kEntityHiddenFlag)) {
				_hiddenEntities->add(hidden);
			}
		}
	}

	_engine->_lucifer->prepareView(world->_scene);
	_engine->_lucifer->renderFrame();

	if (skipCarousel) {
		world->_scene->resetTransient();
	} else {
		_engine->_display->captureFrame();
		buildCarousel(&character->_inventory);
	}

	return 1;
}

int Interface::close(World *world) {
	if (_hidingCode._first) {
		while (_hidingCode.run()) {
		}
	}

	if (_hiddenEntities) {
		world->_scene->resetTransient();
		world->_scene->showSet(_hiddenEntities);
		_hiddenEntities->clear();
		world->_currentCameraMode = _savedCameraMode;
		world->_currentCameraEntity = _savedCameraEntity;
		world->_scene->setCamera(_savedCameraEntity);
		world->updateCamera(world->_mainCharacter, _savedCameraMode);
	}

	return 1;
}

int Interface::rotate(Inventory *inventory) {
	KeyInput *keys = _engine->_keyInput;
	if ((_rotation == kRotateLeft || ((keys->_keyState[kKeyLeft] & kKeyDownMask) && !_rotation)) && _centerIndex > 0) {
		if (!_rotation && _samples[kSampleRotateLeft]) {
			_samples[kSampleRotateLeft]->play(0, kSoundPlayMode);
		}

		_rotation = kRotateLeft;
		_angleStep = (float)((double)_angleStep - (double)_angleSpeed);
		if (_angleStep < 0.0f) {
			_rotation = kRotateNone;
			_angleStep = computeAngleStep(_slotCount);
			--_centerIndex;
			buildCarousel(inventory);
		} else {
			_startAngle = (float)((double)_startAngle - (double)_angleSpeed);
		}

		return 1;
	}

	if ((_rotation == kRotateRight || ((keys->_keyState[kKeyRight] & kKeyDownMask) && !_rotation)) && _centerIndex < inventory->_itemCount - 1) {
		if (!_rotation && _samples[kSampleRotateRight]) {
			_samples[kSampleRotateRight]->play(0, kSoundPlayMode);
		}

		_rotation = kRotateRight;
		_angleStep = (float)((double)_angleStep - (double)_angleSpeed);
		if (_angleStep < 0.0f) {
			_rotation = kRotateNone;
			_angleStep = computeAngleStep(_slotCount);
			++_centerIndex;
			buildCarousel(inventory);
		} else {
			_startAngle = (float)((double)_startAngle + (double)_angleSpeed);
		}

		return 1;
	}

	return 1;
}

int Interface::handleSelectKey(Inventory *inventory, Character *character) {
	KeyInput *keys = _engine->_keyInput;
	uint8 operateScanCode = keys->_actions[kActionOperate]._scanCode;
	if ((keys->_keyState[operateScanCode] & kKeyDownMask) && !_selectKeyWasDown) {
		if (_ticksSinceSelect > kSelectResetTicks) {
			_ticksSinceSelect -= kSelectResetStep;
		}

		if (_ticksSinceSelect <= kSelectBlockTicks) {
			refreshSlots(_centerIndex, inventory, 1);
			_closeRequested = 1;
		} else {
			GameObject *item = inventory->getItem(_centerIndex);
			if (item && !inventory->isSelectedItem(item)) {
				char *line = item->_examineText.next();
				if (line) {
					character->say(line, 1, 1);
				} else if (item->_examineCode._first) {
					item->_examineCode.run();
				}
			}

			refreshSlots(_centerIndex, inventory, 0);
			_selectKeyWasDown = keys->_keyState[operateScanCode] & kKeyDownMask;
			_ticksSinceSelect = 0;
		}
	}

	_selectKeyWasDown = keys->_keyState[operateScanCode] & kKeyDownMask;
	return 1;
}

int Interface::update(World *world, Character *character, int inventoryKeyDown, Inventory *inventory) {
	KeyInput *keys = _engine->_keyInput;

	if (!_slotHolder || !_entity || !_animTable) {
		warning("Interface::update(): interface %s is not complete", _name);

		return 1;
	}

	_slotHolder->setVectorRaw(0.0f, 0.0f, 0.0f, 0);
	_slotHolder->rotate(3, 0.0f, 0.0f, 0.0f, 0.0f);

	if (!_isOpen) {
		if (inventoryKeyDown) {
			if (!_engine->_interfaceDisabled) {
				for (Character *other = static_cast<Character *>(world->_characters._first); other; other = static_cast<Character *>(other->_next)) {
					other->clearSayQueue(0);
				}

				_isOpen = 1;
				_closeRequested = 0;
				open(world, character, 0);

				AnimTableEntry *openEntry = &_animTable[_animOpen];

				_entity->setVector(&openEntry->startPosition, 0);
				_entity->setMatrix(3, &openEntry->startMatrix);
				_entity->playAnim(_animOpen, 0);
				_state = kStateOpening;
				_ticksSinceSelect = kSelectIdleTicks;

				if (_samples[kSampleOpen]) {
					_samples[kSampleOpen]->play(0, kSoundPlayMode);
				}
			}
		}
	}

	if (!_isOpen) {
		return 1;
	}

	if (_carouselDirty) {
		buildCarousel(inventory);
		_carouselDirty = 0;
	}

	++_ticksSinceSelect;

	if (_entity->getAnimStatus() == kAnimStatusPlaying) {
		return 1;
	}

	if (_state != kStateOpening && _state != kStateClosing && !_closeRequested && inventoryKeyDown) {
		_closeRequested = 1;

		if (_state == kStateIdle) {
			_entity->playAnim(_animMenuToInventory, 0);

			if (_samples[kSampleSwitch]) {
				_samples[kSampleSwitch]->play(0, kSoundPlayMode);
			}

			return 1;
		}
	}

	if (_state == kStateClosing || !_closeRequested) {
		switch (_state) {
		case kStateOpening:
			_state = kStateRotating;

			break;

		case kStateIdle:
			if (keys->_keyState[kKeyUp] & kKeyDownMask) {
				if (_samples[kSampleSwitch]) {
					_samples[kSampleSwitch]->play(0, kSoundPlayMode);
				}

				_entity->playAnim(_animMenuToInventory, 0);
				_state = kStateRotating;
				buildCarousel(inventory);
			} else if (keys->_keyState[kKeyEscape] & kKeyDownMask) {
				_state = kStateOpening;
				_engine->fatalExit();
			}

			break;

		case kStateRotating:
			rotate(inventory);

			if (!_rotation) {
				handleSelectKey(inventory, character);
			}

			break;

		case kStateExamine:
			if (keys->_keyState[kKeyDown] & kKeyDownMask) {
				if (_samples[kSampleSwitch]) {
					_samples[kSampleSwitch]->play(0, kSoundPlayMode);
				}

				_entity->playAnim(_animExamineToInventory, 0);
				_state = kStateRotating;
				buildCarousel(inventory);
			}

			break;

		case kStateClosing:
			while (_rotation) {
				rotate(inventory);
			}

			close(world);
			_isOpen = 0;
			_state = kStateOpening;

			break;

		default:
			break;
		}

		return 1;
	}

	_entity->playAnim(_animClose, 0);
	_state = kStateClosing;

	if (_samples[kSampleSwitch]) {
		_samples[kSampleSwitch]->play(0, kSoundPlayMode);
	}

	return 1;
}

int Interface::buildCarousel(Inventory *inventory) {
	Scene *scene = _engine->_world._scene;

	if (!_dataSet || !_camera || !_slotHolder) {
		warning("Interface::buildCarousel(): interface %s is not complete", _name);

		return 1;
	}

	scene->resetTransient();
	scene->showSet(_dataSet);
	_engine->_interfaceSpan->showPanelSprites(1);
	_engine->_interfaceSpan->showIconSprites(1);

	for (int i = _centerIndex - kCarouselReach; i < _centerIndex + kCarouselReach; ++i) {
		if (i < inventory->_itemCount && i >= 0) {
			GameObject *item = inventory->getItem(i);
			if (item) {
				Common::String slotName = Common::String::format("%s%02d", _itemSlotPrefix, i % kVisibleSlots + 1);
				Entity *itemEntity = item->_entity;

				scene->show(itemEntity, 1);

				char *itemName = itemEntity->getName();

				itemEntity->setChildHook(itemName, CameraSystem::orbitCameraStep, item);
				itemEntity->getVector(&item->_entityPosition, 0);
				itemEntity->setVectorRaw(0.0f, 0.0f, 0.0f, 0);
				itemEntity->setFlag(kEntityFlagBodyHidden, 0);
				_slotHolder->linkBody(itemEntity, slotName.c_str());
				itemEntity->playAnim(0, 1);
			}
		}
	}

	_engine->_world._currentCameraEntity = _camera;
	scene->setCamera(_camera);

	for (int i = _centerIndex - kCarouselReach; i < _centerIndex + kCarouselReach; ++i) {
		if (i >= 0) {
			setSlotColor(this, i % kVisibleSlots, kSlotColor);

			if (inventory) {
				if (i < inventory->_itemCount) {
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

MenuInterface::MenuInterface(char *menuName, ZeroComicoEngine *engine) : _isOpen(0), _closeDelay(0), _savedCameraEntity(nullptr), _savedCameraMode(0), _hiddenEntities(nullptr), _snapshotBindPending(0), _disabled(0), _engine(engine) {
	setName(menuName);
}

MenuInterface::~MenuInterface() {
	if (_hiddenEntities) {
		_hiddenEntities->clear();

		delete _hiddenEntities;
		_hiddenEntities = nullptr;
	}
}

int MenuInterface::bindSnapshotOverlays() {
	ScriptEngine *scriptEngine = g_engine->_scriptEngine;
	Scene *scene = g_engine->_world._scene;

	if (!scriptEngine->_snapshotOverlayLayer) {
		scriptEngine->_snapshotOverlayLayer = scene->getLayer("overlay_snapshot", kPixmapLayerKind, &scriptEngine->_snapshotOverlayLayer);
	}

	if (!scriptEngine->_screenOverlayLayer) {
		scriptEngine->_screenOverlayLayer = scene->getLayer("overlay_screen", kPixmapLayerKind, &scriptEngine->_screenOverlayLayer);
	}

	if (scriptEngine->_snapshotOverlayLayer && scriptEngine->_screenOverlayLayer) {
		scriptEngine->_snapshotOverlayLayer->copyFrom(scriptEngine->_screenOverlayLayer);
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
			_menuCode.clear();

			if (!_menuCode.compile(stream, world, character, "end", 3)) {
				return _engine->_debugLog->logError("Error Compiling Code");
			}
		} else if (scumm_stricmp(token, "StartUp:") == 0) {
			_startUpCode.clear();

			if (!_startUpCode.compile(stream, world, character, "end", 3)) {
				return _engine->_debugLog->logError("Error Compiling Code");
			}

			_startUpCode.run();
		}
	}

	return 1;
}

int MenuInterface::open(World *world) {
	_engine->_lucifer->setTimeScale(0.0f);

	if (_hiddenEntities) {
		_hiddenEntities->clear();
	} else {
		_hiddenEntities = new EntitySet("HidedNtts", _engine);
	}

	_savedCameraEntity = world->_currentCameraEntity;
	_savedCameraMode = world->_currentCameraMode;

	if (world->_scene->_entities._liveCount) {
		world->_scene->_entities.beginIterate(0, nullptr);

		for (Entity *hidden = world->_scene->_entities.next(); hidden; hidden = world->_scene->_entities.next()) {
			if (hidden->testFlag(kEntityHiddenFlag)) {
				_hiddenEntities->add(hidden);
			}
		}
	}

	_engine->_lucifer->prepareView(world->_scene);
	_engine->_lucifer->renderFrame();
	world->_scene->resetTransient();
	_engine->_lucifer->setTimeScale(70.0f);
	return 1;
}

int MenuInterface::close(World *world) {
	_engine->_lucifer->setTimeScale(0.0f);

	if (_hiddenEntities) {
		world->_scene->resetTransient();
		world->_scene->showSet(_hiddenEntities);
		_hiddenEntities->clear();
		world->_currentCameraMode = _savedCameraMode;
		world->_currentCameraEntity = _savedCameraEntity;
		world->_scene->setCamera(_savedCameraEntity);
		world->updateCamera(world->_mainCharacter, _savedCameraMode);
	}

	_engine->_lucifer->setTimeScale(70.0f);
	_engine->_world.setShadowType(_engine->_shadowsType, _engine->_shadowsQuality);
	return 1;
}

Layer *MenuInterface::createOptionsLayer() {
	ScriptEngine *scriptEngine = g_engine->_scriptEngine;
	if (!scriptEngine->_optionsOverlayLayer) {
		scriptEngine->_optionsOverlayLayer = g_engine->_world._scene->getLayer("overlay_options", kOverlayLayerKind, &scriptEngine->_optionsOverlayLayer);
		if (scriptEngine->_optionsOverlayLayer) {
			scriptEngine->_optionsOverlayLayer->setRect(1, 27.0f, 16.5f, 72.0f, 61.5f);
		}
	}

	if (!scriptEngine->_optionsOverlayLayer) {
		g_engine->_debugLog->fatalError("Error Initializing Menu/Interface layer");
	}

	return scriptEngine->_optionsOverlayLayer;
}

void SpeechPanel::setVisible(int visible) {
	if (_entity) {
		_entity->setVisibility(2, visible == 0);
	}
}

void SpeechPanel::setRect(float x0, float y0, float x1, float y1) {
	if (_entity) {
		_entity->setBodyParams(10, x0, y0, x1, y1);
	}
}

void SpeechIcon::setVisible(int visible) {
	if (_entity) {
		_entity->setVisibility(2, visible == 0);
	}
}

void SpeechIcon::setRect(float x0, float y0, float x1, float y1) {
	if (_entity) {
		_entity->setBodyParams(10, x0, y0, x1, y1);
	}
}

InterfaceSpan::InterfaceSpan(ZeroComicoEngine *owner) : _engine(owner), _panelSpanCount(0), _iconSpanCount(0) {
	memset((void *)_panelSpans, 0, sizeof(_panelSpans));
	memset((void *)_iconSpans, 0, sizeof(_iconSpans));
}

int InterfaceSpan::parsePanel(TextStream *stream) {
	SpeechPanel scratch;
	SpeechPanel *panel;
	char token[TextStream::kTokenBufferSize];

	if (_panelSpanCount < kMaxPanels) {
		panel = &_panelSpans[_panelSpanCount++];
	} else {
		warning("InterfaceSpan::parsePanel(): more than %d speech panels", kMaxPanels);

		panel = &scratch;
	}

	token[0] = 0;
	stream->getToken(token);
	DebugLog::copyBounded(panel->_characterName, sizeof(panel->_characterName), token, "InterfaceSpan::parsePanel(): the character name");
	token[0] = 0;
	stream->getToken(token);
	DebugLog::copyBounded(panel->_animSetName, sizeof(panel->_animSetName), token, "InterfaceSpan::parsePanel(): the animation set name");
	stream->readFloat(&panel->_rect[0], 0);
	stream->readFloat(&panel->_rect[1], 0);
	stream->readFloat(&panel->_rect[2], 0);
	stream->readFloat(&panel->_rect[3], 0);
	token[0] = 0;
	stream->getToken(token);
	DebugLog::copyBounded(panel->_text, kMaterialTextOffset, token, "InterfaceSpan::parsePanel(): the directory");
	token[0] = 0;

	int result = stream->getToken(token);

	DebugLog::copyBounded(&panel->_text[kMaterialTextOffset], sizeof(panel->_text) - kMaterialTextOffset, token, "InterfaceSpan::parsePanel(): the material text");
	return result;
}

int InterfaceSpan::createPanelSprites() {
	Scene *scene = _engine->_world._scene;

	for (int i = 0; i < _panelSpanCount; ++i) {
		SpeechPanel *panel = &_panelSpans[i];

		if (!_engine->_allInRoot) {
			Common::String root = Common::String::format("%s/%s/%s", _engine->_gamePath, _engine->_mainplaceName, panel->_text);

			_engine->_lucifer->setDataRoot(root.c_str());
		}

		scene->runScript("bodies_are_absolute bodies_are_locked");

		Common::String script = Common::String::format("material spanmat_panel%d {  none diffuse 1 1 1 transparency { additive } no_zwrite no_ztest transgroup_sorting %s } ", i, &panel->_text[kMaterialTextOffset]);

		scene->runScript(script.c_str());
		script = Common::String::format("sprite spanspr_panel%d { locked material spanmat_panel%d size 50 50 1 rect %f %f %f %f } ", i, i, (double)panel->_rect[0], (double)panel->_rect[1], (double)panel->_rect[2], (double)panel->_rect[3]);
		scene->runScript(script.c_str());
		script = Common::String::format("body spanspr_panel%d { position 0 0 100 object mesh spanspr_panel%d NULL } ", i, i);
		scene->runScript(script.c_str());
	}

	return _panelSpanCount;
}

void InterfaceSpan::bindPanelSprites() {
	World *world = &_engine->_world;
	SpeechPanel *defaultPanel = nullptr;

	for (int i = 0; i < _panelSpanCount; ++i) {
		SpeechPanel *panel = &_panelSpans[i];
		Common::String entityName = Common::String::format("spanspr_panel%d", i);

		panel->_entity = world->_scene->findEntity(entityName.c_str());
		panel->setVisible(0);

		if (scumm_stricmp(panel->_characterName, "Default") != 0) {
			Character *character = static_cast<Character *>(world->_characters.find(panel->_characterName));
			if (character) {
				AnimSet *animSet = static_cast<AnimSet *>(character->_animSets.find(panel->_animSetName));
				if (animSet) {
					animSet->_speechPanel = panel;
				}
			}
		} else {
			defaultPanel = panel;
		}
	}

	if (defaultPanel) {
		for (Character *character = static_cast<Character *>(world->_characters._first); character; character = static_cast<Character *>(character->_next)) {
			for (NamedNode *node = character->_animSets._first; node; node = node->_next) {
				AnimSet *animSet = static_cast<AnimSet *>(node);
				if (!animSet->_speechPanel) {
					animSet->_speechPanel = defaultPanel;
				}
			}

			character->_speechPanel = defaultPanel;
		}
	}
}

int InterfaceSpan::showPanelSprites(int visible) {
	for (int i = 0; i < _panelSpanCount; ++i) {
		if (_panelSpans[i]._entity) {
			_engine->_world._scene->show(_panelSpans[i]._entity, 1);

			if (!visible) {
				_panelSpans[i].setVisible(0);
			}
		}
	}

	return _panelSpanCount;
}

int InterfaceSpan::parseIcon(TextStream *stream) {
	SpeechIcon scratch;
	SpeechIcon *icon;
	char token[TextStream::kTokenBufferSize];

	if (_iconSpanCount < kMaxIcons) {
		icon = &_iconSpans[_iconSpanCount++];
	} else {
		warning("InterfaceSpan::parseIcon(): more than %d speech icons", kMaxIcons);

		icon = &scratch;
	}

	token[0] = 0;
	stream->getToken(token);
	DebugLog::copyBounded(icon->_characterName, sizeof(icon->_characterName), token, "InterfaceSpan::parseIcon(): the character name");
	token[0] = 0;
	stream->getToken(token);
	DebugLog::copyBounded(icon->_animSetName, sizeof(icon->_animSetName), token, "InterfaceSpan::parseIcon(): the animation set name");
	stream->readFloat(&icon->_rect[0], 0);
	stream->readFloat(&icon->_rect[1], 0);
	stream->readFloat(&icon->_rect[2], 0);
	stream->readFloat(&icon->_rect[3], 0);
	token[0] = 0;
	stream->getToken(token);
	DebugLog::copyBounded(icon->_text, kMaterialTextOffset, token, "InterfaceSpan::parseIcon(): the directory");
	token[0] = 0;

	int result = stream->getToken(token);

	DebugLog::copyBounded(&icon->_text[kMaterialTextOffset], sizeof(icon->_text) - kMaterialTextOffset, token, "InterfaceSpan::parseIcon(): the material text");
	return result;
}

int InterfaceSpan::createIconSprites() {
	Scene *scene = _engine->_world._scene;

	for (int i = 0; i < _iconSpanCount; ++i) {
		SpeechIcon *icon = &_iconSpans[i];

		if (!_engine->_allInRoot) {
			Common::String root = Common::String::format("%s/%s/%s", _engine->_gamePath, _engine->_mainplaceName, icon->_text);

			_engine->_lucifer->setDataRoot(root.c_str());
		}

		scene->runScript("bodies_are_absolute bodies_are_locked");

		Common::String script = Common::String::format("material spanmat_Icon%d {  none diffuse 1 1 1 transparency { additive } no_zwrite no_ztest transgroup_sorting %s } ", i, &icon->_text[kMaterialTextOffset]);

		scene->runScript(script.c_str());
		script = Common::String::format("sprite spanspr_Icon%d { locked material spanmat_Icon%d size 50 50 1 rect %f %f %f %f } ", i, i, (double)icon->_rect[0], (double)icon->_rect[1], (double)icon->_rect[2], (double)icon->_rect[3]);
		scene->runScript(script.c_str());
		script = Common::String::format("body spanspr_Icon%d { position 0 0 100 object mesh spanspr_Icon%d NULL } ", i, i);
		scene->runScript(script.c_str());
	}

	return _iconSpanCount;
}

void InterfaceSpan::bindIconSprites() {
	World *world = &_engine->_world;
	SpeechIcon *defaultIcon = nullptr;

	for (int i = 0; i < _iconSpanCount; ++i) {
		SpeechIcon *icon = &_iconSpans[i];
		Common::String entityName = Common::String::format("spanspr_Icon%d", i);

		icon->_entity = world->_scene->findEntity(entityName.c_str());
		icon->setVisible(0);

		if (scumm_stricmp(icon->_characterName, "Default") != 0) {
			if (scumm_stricmp(icon->_animSetName, "Default") != 0) {
				Character *character = static_cast<Character *>(world->_characters.find(icon->_characterName));
				if (character) {
					AnimSet *animSet = static_cast<AnimSet *>(character->_animSets.find(icon->_animSetName));
					if (animSet) {
						animSet->_speechIcon = icon;
					}
				}
			} else {
				Character *character = static_cast<Character *>(world->_characters.find(icon->_characterName));
				if (character) {
					character->_speechIcon = icon;
				}
			}
		} else {
			defaultIcon = icon;
		}
	}

	if (defaultIcon) {
		for (Character *character = static_cast<Character *>(world->_characters._first); character; character = static_cast<Character *>(character->_next)) {
			for (NamedNode *node = character->_animSets._first; node; node = node->_next) {
				AnimSet *animSet = static_cast<AnimSet *>(node);
				if (!animSet->_speechIcon) {
					animSet->_speechIcon = defaultIcon;
				}
			}

			if (!character->_speechIcon) {
				character->_speechIcon = defaultIcon;
			}
		}
	}
}

int InterfaceSpan::showIconSprites(int visible) {
	for (int i = 0; i < _iconSpanCount; ++i) {
		if (_iconSpans[i]._entity) {
			_engine->_world._scene->show(_iconSpans[i]._entity, 1);

			if (!visible) {
				_iconSpans[i].setVisible(0);
			}
		}
	}

	return _iconSpanCount;
}

int InterfaceSpan::updateIconSprites() {
	for (int i = 0; i < _iconSpanCount; ++i) {
		if (_iconSpans[i]._entity) {
			_iconSpans[i].setVisible(0);
		}
	}

	return _iconSpanCount;
}

TextFont::TextFont() : _backColor(0), _textColor(0xFFFFFF), _backMode(1), _font(nullptr) {
}

TextFont::~TextFont() {
	delete _font;
	_font = nullptr;
}

bool TextFont::create(const char *faceName, int height) {
	delete _font;
	_font = nullptr;

#ifdef USE_FREETYPE2
	_font = Graphics::loadTTFFontFromArchive("LiberationSerif-Regular.ttf", height, Graphics::kTTFSizeModeCell, 0, 0, Graphics::kTTFRenderModeNormal);
#else
	warning("TextFont::create(): FreeType is not available, the font '%s' cannot be created", faceName);
#endif

	return _font != nullptr;
}

int TextFont::drawWrapped(Graphics::Surface *surface, int x, int y, int width, char *text, int draw) {
	if (!_font) {
		warning("TextFont::drawWrapped(): the font was not created");

		return y;
	}

	int spaceWidth = _font->getCharWidth(' ');
	int lineHeight = _font->getFontHeight();

	if (draw && !surface) {
		warning("TextFont::drawWrapped(): no surface to draw on");

		return y + lineHeight;
	}

	uint32 color = 0;

	if (surface) {
		color = surface->format.RGBToColor((uint8)(_textColor & 0xFF), (uint8)((_textColor >> 8) & 0xFF), (uint8)((_textColor >> 16) & 0xFF));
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
		int wordWidth = _font->getStringWidth(word);
		if (wordWidth + cursorX > width) {
			cursorX = x;
			y += lineHeight;
		}

		if (draw) {
			_font->drawString(surface, word, cursorX, y, wordWidth, color, Graphics::kTextAlignLeft, 0, false);
		}

		cursorX += spaceWidth + wordWidth;
	}

	return y + lineHeight;
}

TextOverlay::TextOverlay(ZeroComicoEngine *owner) : _engine(owner), _textOverlayWidth(0), _textOverlayReady(0), _textOverlayFailed(0), _textOverlayPrimary(0), _textDrawX(0), _textDrawY(0),
	_logLineSeconds(0.8f), _logCountdownEnabled(1), _textOverlayFont(nullptr), _logRingHead(0), _logRingCount(0), _logRingAge(0) {
	memset(_logRing, 0, sizeof(_logRing));
	initState();
}

int TextOverlay::initState() {
	delete _defaultTextStyle._font;
	_defaultTextStyle._font = nullptr;
	_defaultTextStyle._backMode = 1;
	_defaultTextStyle._backColor = 0;
	_defaultTextStyle._textColor = 0xFFFFFF;
	return 0;
}

TextFont *TextOverlay::createFont(const char *faceName, float sizePercent) {
	E3d::DisplayBase *displayObject = _engine->_lucifer->_displayObject;
	TextFont *created = new TextFont();
	int height;

	if (displayObject) {
		height = (int)(int64)((float)displayObject->_height * sizePercent * kPercentScale);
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
	_textOverlayFont = font;

	if (!font) {
		_textOverlayFont = &_defaultTextStyle;
	}

	return 0;
}

int TextOverlay::setupDraw(int primary, int width) {
	int result = _textOverlayReady;

	if (_textOverlayReady) {
		if (width >= 0) {
			if (width) {
				_textOverlayWidth = width;
			} else {
				_textOverlayWidth = _engine->_lucifer->_displayObject->_width;
			}
		}

		if (primary) {
			_textOverlayPrimary = 1;
		} else {
			_textOverlayPrimary = 0;
		}

		result = _textOverlayPrimary;
	}

	return result;
}

double TextOverlay::drawText(float x, float y, int color, const char *format, ...) {
	E3d::DisplayBase *displayObject = _engine->_lucifer->_displayObject;
	char buffer[kBufferSize];
	va_list arguments;

	if (_textOverlayFailed || !displayObject) {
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
	_textOverlayFont->_textColor = color;

	int drawX = _textDrawX;

	if (_textDrawX != kKeepPosition && _textDrawY != kKeepPosition) {
		drawX = (int)(int64)((float)displayObject->_width * x * kPercentScale);
		_textDrawX = drawX;
		_textDrawY = (int)(int64)((float)displayObject->_height * y * kPercentScale);
	}

	Graphics::Surface surface;
	bool locked = lockDisplayBuffer(_engine, &surface, _textOverlayPrimary != 0);

	_textDrawY = _textOverlayFont->drawWrapped(locked ? &surface : nullptr, drawX, _textDrawY, _textOverlayWidth, buffer, 1);

	if (locked) {
		unlockDisplayBuffer(_engine);
	}

	if (_textDrawY > displayObject->_height) {
		_textDrawY = 0;
	}

	if (displayObject->_height == 0) {
		warning("TextOverlay::drawText(): the display height is zero");

		return 0.0;
	}

	float percent = (float)((double)_textDrawY / (double)displayObject->_height);

	return (float)(percent * 100.0);
}

int TextOverlay::measureText(uint32 *width, float *height, const char *format, ...) {
	E3d::DisplayBase *displayObject = _engine->_lucifer->_displayObject;
	char buffer[kBufferSize];
	va_list arguments;

	if (_textOverlayFailed || !displayObject) {
		return _textOverlayFailed;
	}

	if (!initTextOverlay(this)) {
		return _textOverlayFailed;
	}

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);

	if (text.size() >= (uint32)kBufferSize) {
		warning("TextOverlay::measureText(): the text is longer than %d characters", kBufferSize - 1);
	}

	Common::strlcpy(buffer, text.c_str(), sizeof(buffer));

	double measured = (double)_textOverlayFont->drawWrapped(nullptr, 0, 0, _textOverlayWidth, buffer, 0);

	if (displayObject->_height == 0) {
		warning("TextOverlay::measureText(): the display height is zero");

		return _textOverlayFailed;
	}

	float percent = (float)(measured / (double)displayObject->_height);

	*height = (float)(percent * 100.0);

	float fullWidth = 100.0f;

	memcpy(width, &fullWidth, sizeof(*width));
	return _textOverlayFailed;
}

int TextOverlay::advanceLogRing(int force) {
	if (_logRingAge <= 0 || force) {
		int head;

		_logRingAge = (int)(int64)(_engine->_lucifer->_lastRunningTimeScale * _logLineSeconds);

		if (--_logRingCount >= 0) {
			head = _logRingHead;
		} else {
			_logRingCount = 0;
			head = 0;
		}

		_logRingHead = head + 1;
		if (_logRingHead >= kLogLineCount) {
			_logRingHead = 0;
		}

		return _logRingHead;
	}

	if (_logCountdownEnabled) {
		--_logRingAge;
	}

	return _logCountdownEnabled;
}

int TextOverlay::drawLogLines() {
	int result = _logRingCount;
	float lineY = 0.0f;

	if (_logRingCount > 0) {
		for (int i = 0; i < _logRingCount; ++i) {
			uint32 measuredWidth;
			float measuredHeight = 0.0f;
			int slot = _logRingHead + i;
			if (slot >= kLogLineCount) {
				slot -= kLogLineCount;
			}

			TextOverlayLine *line = &_logRing[slot];

			drawText(30.0f, lineY, line->color, line->text);
			measureText(&measuredWidth, &measuredHeight, line->text);

			float sum = measuredHeight + lineY;

			lineY = sum;

			if (sum > (float)kPercentLimit) {
				return advanceLogRing(1);
			}

			result = _logRingCount;
		}
	}

	return result;
}

GameImage::GameImage(ZeroComicoEngine *engine) : _surface(nullptr), _width(0), _height(0), _displaySized(false), _engine(engine) {
	_sourceFile[0] = 0;
	Common::strlcpy(_name, kEmptyImageName, sizeof(_name));
	_destRect[0] = 0;
	_destRect[1] = 0;
	_destRect[2] = _engine->_lucifer->_displayWidth;
	_destRect[3] = _engine->_lucifer->_displayHeight;
	_sourceRect[0] = 0;
	_sourceRect[1] = 0;
	_sourceRect[2] = _width;
	_sourceRect[3] = _height;
}

GameImage::~GameImage() {
	release();
}

void GameImage::resizeToDisplay(int oldWidth, int oldHeight) {
	Lucifer *lucifer = _engine->_lucifer;
	bool fullDestination = _destRect[0] == 0 && _destRect[1] == 0 && _destRect[2] == oldWidth && _destRect[3] == oldHeight;
	bool fullSource = _sourceRect[0] == 0 && _sourceRect[1] == 0 && _sourceRect[2] == _width && _sourceRect[3] == _height;

	if (_surface && _displaySized) {
		char fileName[256];

		Common::strlcpy(fileName, _sourceFile, sizeof(fileName));
		release();
		_surface = loadFile(fileName, &_width, &_height);
		_displaySized = _surface != nullptr;

		if (_surface && fullSource) {
			setRect(0, 0, _width, _height, 1);
		}
	}

	if (fullDestination) {
		setRect(0, 0, lucifer->_displayWidth, lucifer->_displayHeight, 0);
	}
}

int GameImage::loadNamedImage(char *imageName) {
	GameImage *image = static_cast<GameImage *>(g_engine->_imageList.find(imageName));
	if (image) {
		image->release();

		return image->load(imageName);
	}

	image = new GameImage(g_engine);

	g_engine->_imageList.append(image, nullptr);
	return image->load(imageName);
}

int GameImage::drawNamedImage(char *imageName) {
	GameImage *image = static_cast<GameImage *>(g_engine->_imageList.find(imageName));
	if (!image) {
		return 0;
	}

	image->blit(0);
	return 1;
}

void GameImage::loadPointerBitmap(const char *bitmapName) {
	Display *display = g_engine->_display;

	if (g_engine->_lucifer->_displayObject) {
		display->_cursorSurface = loadBitmap(bitmapName, &display->_cursorWidth, &display->_cursorHeight);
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
	E3d::DisplayBase *displayObject = g_engine->_lucifer->_displayObject;

	*bitmapWidth = bitmap->w;
	*bitmapHeight = bitmap->h;

	if (!displayObject) {
		warning("GameImage::loadBitmap(): no display to create the surface for '%s'", bitmapName);

		return nullptr;
	}

	Graphics::Surface *created = new Graphics::Surface();

	created->create((int16)bitmap->w, (int16)bitmap->h, E3d::DisplayBase::toGraphicsFormat(displayObject->_format));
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
	bool displayAvailable = _engine->_lucifer->_displayObject != nullptr;
	if (displayAvailable) {
		if (TextStream::findSubstringNoCase(fileName, ".bmp")) {
			_surface = loadBitmap(fileName, &_width, &_height);

			if (scumm_stricmp(_name, kEmptyImageName) == 0) {
				setName(fileName);
			}
		} else {
			_surface = loadFile(fileName, &_width, &_height);
			_displaySized = _surface != nullptr;
		}

		Common::strlcpy(_sourceFile, fileName, sizeof(_sourceFile));
		setRect(0, 0, _width, _height, 1);
	}

	return displayAvailable && _surface;
}

Graphics::Surface *GameImage::loadFile(const char *fileName, int *imageWidth, int *imageHeight) {
	ZeroComicoEngine *engine = g_engine;
	Display *display = engine->_display;
	E3d::DisplayBase *displayObject = engine->_lucifer->_displayObject;
	Common::Path path = Common::Path(fileName, '/').normalize();
	Common::SeekableReadStream *stream = JfxStream::loadFile(path);
	int32 probedWidth = 0;
	int32 probedHeight = 0;
	int32 probedFormat = 0;
	bool found = stream && ImageFile::probeJgf(stream, &probedWidth, &probedHeight, &probedFormat);

	delete stream;

	if (!found) {
		engine->_debugLog->logError("Cant Find Iamge %s", fileName);

		return nullptr;
	}

	if (!displayObject) {
		warning("GameImage::loadFile(): no display to create the surface for '%s'", fileName);

		return nullptr;
	}

	Graphics::PixelFormat format = E3d::DisplayBase::toGraphicsFormat(displayObject->_format);
	Graphics::Surface *created = new Graphics::Surface();

	created->create((int16)displayObject->_width, (int16)displayObject->_height, format);

	if (!display->_imageConversionTables) {
		display->_imageConversionTables = display->_imageConverter.buildTables(format);
	}

	display->_imageConverter.setCurrentTables(display->_imageConversionTables);

	void *block = DisplaySurface::lock(created);
	if (block && ImageFile::loadConverted(path, created->w, created->h, &display->_imageConverter, created)) {
		DisplaySurface::unlock();
		display->_imageConverter.setCurrentTables(nullptr);

		*imageWidth = created->w;
		*imageHeight = created->h;

		return created;
	}

	if (block) {
		DisplaySurface::unlock();
	}

	engine->_debugLog->logError("Cant Load Iamge %s", fileName);

	created->free();
	delete created;
	return nullptr;
}

int GameImage::blit(int keyed) {
	Graphics::Surface target;

	if (!_surface) {
		return -1;
	}

	if (!lockDisplayBuffer(_engine, &target, false)) {
		return -1;
	}

	int destinationWidth = _destRect[2] - _destRect[0];
	int destinationHeight = _destRect[3] - _destRect[1];
	int sourceWidth = _sourceRect[2] - _sourceRect[0];
	int sourceHeight = _sourceRect[3] - _sourceRect[1];
	int result = 0;

	if (_destRect[0] < 0 || _destRect[1] < 0 || _destRect[2] > target.w || _destRect[3] > target.h || destinationWidth <= 0 || destinationHeight <= 0
	    || _sourceRect[0] < 0 || _sourceRect[1] < 0 || _sourceRect[2] > _surface->w || _sourceRect[3] > _surface->h || sourceWidth <= 0 || sourceHeight <= 0
	    || _surface->format != target.format) {
		result = -1;
	} else {
		int bytes = target.format.bytesPerPixel;

		for (int y = 0; y < destinationHeight; ++y) {
			int sourceY = _sourceRect[1] + (int)((int64)y * sourceHeight / destinationHeight);
			const byte *sourceRow = static_cast<const byte *>(_surface->getBasePtr(0, sourceY));
			byte *destinationRow = static_cast<byte *>(target.getBasePtr(_destRect[0], _destRect[1] + y));

			for (int x = 0; x < destinationWidth; ++x) {
				int sourceX = _sourceRect[0] + (int)((int64)x * sourceWidth / destinationWidth);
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

	unlockDisplayBuffer(_engine);
	return result;
}

void GameImage::setRect(int left, int top, int right, int bottom, int which) {
	if (!which) {
		_destRect[1] = top;
		_destRect[0] = left;
		_destRect[2] = right;
		_destRect[3] = bottom;
	}

	if (which == 1) {
		_sourceRect[1] = top;
		_sourceRect[0] = left;
		_sourceRect[2] = right;
		_sourceRect[3] = bottom;
	}
}

void GameImage::release() {
	if (_surface) {
		_surface->free();

		delete _surface;
		_surface = nullptr;
	}
}

void *DisplaySurface::lock(Graphics::Surface *surface) {
	return surface->getPixels();
}

int DisplaySurface::unlock() {
	return 0;
}

Display::Display(ZeroComicoEngine *owner) : _engine(owner), _captureSurface(nullptr), _cursorSurface(nullptr), _cursorWidth(0), _cursorHeight(0), _cursorVisible(1), _cursorHideCounter(0), _frameCount(0),
	_framesSinceReset(0), _imageConversionTables(nullptr) {
}

Display::~Display() {
	if (_captureSurface) {
		_captureSurface->free();

		delete _captureSurface;
		_captureSurface = nullptr;
	}

	if (_cursorSurface) {
		_cursorSurface->free();

		delete _cursorSurface;
		_cursorSurface = nullptr;
	}

	delete _imageConversionTables;
	_imageConversionTables = nullptr;
}

int Display::captureFrame() {
	Graphics::Surface source;

	if (!lockDisplayBuffer(_engine, &source, false)) {
		return 0;
	}

	if (!_captureSurface) {
		_captureSurface = new Graphics::Surface();

		_captureSurface->create(source.w, source.h, source.format);
	}

	for (int y = 0; y < source.h && y < _captureSurface->h; ++y) {
		memcpy(_captureSurface->getBasePtr(0, y), source.getBasePtr(0, y), MIN<int>(source.w, _captureSurface->w) * source.format.bytesPerPixel);
	}

	unlockDisplayBuffer(_engine);
	return 0;
}

int Display::restoreFrame() {
	Graphics::Surface target;

	if (!_captureSurface) {
		return 0;
	}

	E3d::DisplayDevice *device = _engine->_lucifer->_api->_displayDevice;
	E3d::DisplayBase *displayObject = _engine->_lucifer->_displayObject;

	if (device && device->_renderDevice && displayObject && _captureSurface->w == (int16)displayObject->_width && _captureSurface->h == (int16)displayObject->_height) {
		device->_renderDevice->discardBackBuffer();
	}

	if (!lockDisplayBuffer(_engine, &target, false)) {
		return 0;
	}

	for (int y = 0; y < target.h && y < _captureSurface->h; ++y) {
		memcpy(target.getBasePtr(0, y), _captureSurface->getBasePtr(0, y), MIN<int>(target.w, _captureSurface->w) * target.format.bytesPerPixel);
	}

	unlockDisplayBuffer(_engine);
	return 0;
}

int Display::setCursorVisible(int visible) {
	if (!visible || _cursorVisible) {
		if (!visible && _cursorVisible == 1) {
			CursorMan.showMouse(false);
			_cursorVisible = 0;
		}
	} else {
		_cursorVisible = 1;
	}

	return 0;
}

void Display::resetFrameCounter() {
	_framesSinceReset = 0;
}

int Display::onFrame() {
	int result;

	++_frameCount;
	++_framesSinceReset;

	if ((uint32)_cursorHideCounter == (uint32)(int64)(5.0f * _engine->_gameTick->_ticksPerSecond)) {
		result = setCursorVisible(0);
	} else {
		result = setCursorVisible(1);
		++_cursorHideCounter;
	}

	if (_engine->_creditsLineIndex > -1 && !_engine->_creditsHold) {
		return ++_engine->_creditsFrameCount;
	}

	return result;
}

TextConsole::TextConsole(ZeroComicoEngine *engine) : _blinkCounter(0), _length(0), _cursor(0), _viewStart(0), _font(nullptr), _frameCounter(0), _tokenReader(nullptr), _engine(engine) {
	memset(_text, 0, sizeof(_text));
	memset(_display, 0, sizeof(_display));
	memset(_keyBuffer, 0, sizeof(_keyBuffer));
}

TextConsole::~TextConsole() {
	delete _font;
	_font = nullptr;
	delete _tokenReader;
	_tokenReader = nullptr;
}

void TextConsole::clear() {
	_blinkCounter = 0;
	_length = 0;
	_cursor = 0;
	_viewStart = 0;
	memset(_text, 0, sizeof(_text));
	memset(_display, 0, sizeof(_display));
}

void TextConsole::onChar(int *charCode) {
	ZeroComicoEngine *engine = g_engine;
	TextConsole *editor = &engine->_console;

	engine->_lucifer->_lastCharacter = *charCode;

	if (engine->_keyInput->_consoleActive) {
		memset(editor->_keyBuffer, 0, sizeof(editor->_keyBuffer));
		engine->_lucifer->readKeyboard(editor->_keyBuffer);
		editor->updateLineEditor(editor->_keyBuffer);
	}
}

int TextConsole::parseCommand(char *command) {
	char word[kBufferSize];

	if (!_tokenReader) {
		_tokenReader = new TokenReader(_engine);
	}

	_tokenReader->setMemorySource(command, (int32)strlen(command));

	while (getToken(word) >= 0) {
		if (scumm_stricmp(word, "Load") == 0) {
			if (getToken(word) < 0) {
				break;
			}

			_engine->_loadState = 2;
			Common::strlcpy(_engine->_pendingSaveFileName, word, sizeof(_engine->_pendingSaveFileName));
		}

		if (scumm_stricmp(word, "Save") == 0) {
			if (getToken(word) < 0) {
				break;
			}

			_engine->_namedSaveRequested = 1;
			Common::strlcpy(_engine->_pendingSaveFileName, word, sizeof(_engine->_pendingSaveFileName));
		}

		if (scumm_stricmp(word, "Collision") == 0) {
			if (getToken(word) < 0) {
				break;
			}

			if (scumm_stricmp(word, "false") == 0) {
				_engine->_characterCombat->_collisionEnabled = 0;
			}

			if (scumm_stricmp(word, "true") == 0) {
				Character *mainCharacter = _engine->_world._mainCharacter;

				_engine->_characterCombat->_collisionEnabled = 1;

				if (mainCharacter && mainCharacter->_entity) {
					mainCharacter->_entity->getVector(&mainCharacter->_lastGoodPosition, 0);
					mainCharacter->_flags &= ~(uint32)kCharacterCollisionFlag;
				} else {
					warning("TextConsole::parseCommand(): there is no main character body");
				}
			}
		}
	}

	_tokenReader->setMode(8, nullptr);
	return 0;
}

int TextConsole::handleKeys() {
	KeyInput *keys = _engine->_keyInput;
	TextConsole *editor = &_engine->_console;
	uint8 *keyState = keys->_keyState;
	if (keys->_consoleActive || !(keyState[kKeyTab] & kKeyDownMask) || keys->_consoleTabWasDown) {
		if (keys->_consoleActive) {
			if (!(keyState[kKeyTab] & kKeyDownMask) || keys->_consoleTabWasDown) {
				if (!(keyState[kKeyEnter] & kKeyDownMask) || keys->_consoleEnterWasDown) {
					if (keyState[keys->_actions[kActionSkip]._scanCode] & kKeyDownMask) {
						editor->clear();
					} else {
						_engine->_lucifer->setCharHook(onChar);
					}
				} else {
					editor->parseCommand(editor->_text);
					editor->clear();
				}

				keys->_consoleEnterWasDown = keyState[kKeyEnter] & kKeyDownMask;
			} else {
				keys->_consoleActive = 0;
			}

			keys->_consoleTabWasDown = keyState[kKeyTab] & kKeyDownMask;

			memset(keyState, 0, sizeof(keys->_keyState));
		} else {
			keys->_consoleTabWasDown = keyState[kKeyTab] & kKeyDownMask;
		}
	} else {
		keys->_consoleTabWasDown = keyState[kKeyTab] & kKeyDownMask;
		keys->_consoleActive = 1;
	}

	return 1;
}

int TextConsole::getToken(char *token) {
	return _tokenReader->getToken(0, token);
}

int TextConsole::printableChar(char character) {
	if (character < 32 || character == 127) {
		return 0;
	}

	return character;
}

void TextConsole::updateLineEditor(const uint8 *keys) {
	KeyInput *keyInput = _engine->_keyInput;

	++_blinkCounter;

	if (!keys) {
		keys = _engine->_lucifer->_keyboardState;
	}

	++_frameCounter;

	if (keys[kKeyBackspace] & kKeyDownMask) {
		if (_length > 0 && _cursor > 0) {
			int shift = _cursor - 1;
			while (shift < _length + 1) {
				_text[shift] = _text[shift + 1];
				++shift;
			}

			if (_cursor == _viewStart) {
				--_viewStart;
			}

			--_length;
			--_cursor;
		}
	}

	if (keys[kKeyDelete] & kKeyDownMask) {
		if (_length > 0 && _cursor < _length) {
			int shift = _cursor;
			while (shift < _length + 1) {
				_text[shift] = _text[shift + 1];
				++shift;
			}

			--_length;
		}

		return;
	}

	if (keys[kKeyLeft] & kKeyDownMask) {
		if (_cursor > 0) {
			if (_cursor - _viewStart <= 0) {
				--_viewStart;
			}

			--_cursor;
		}

		return;
	}

	if (keys[kKeyRight] & kKeyDownMask) {
		if (_cursor < _length) {
			if (_cursor - _viewStart >= kViewWidth) {
				++_viewStart;
			}

			++_cursor;
		}

		return;
	}

	if (keys[kKeyHome] & kKeyDownMask) {
		_cursor = 0;
		_viewStart = 0;

		return;
	}

	if (keys[kKeyEnd] & kKeyDownMask) {
		_cursor = _length;
		if (_cursor >= kViewWidth) {
			_viewStart = _cursor - kViewWidth;
		} else {
			_viewStart = 0;
		}

		return;
	}

	if (_engine->_lucifer->anyKeyDown(nullptr)) {
		int typed = printableChar((char)_engine->_lucifer->getLastChar());
		if (typed) {
			if (!(keys[kKeyBackspace] & kKeyDownMask)) {
				if (_length < kMaxLength && !(keys[kKeyRightShift] & kKeyDownMask)) {
					if (!keyInput->_consoleOverwriteMode) {
						for (int i = _length + 1; i >= _cursor; --i) {
							_text[i + 1] = _text[i];
						}
					}

					_text[_cursor] = (char)typed;

					if (_cursor - _viewStart >= kViewWidth) {
						++_viewStart;
					}

					if (!keyInput->_consoleOverwriteMode || _length == _cursor) {
						++_length;
					}

					++_cursor;
				}
			}
		}
	}

	if (!keyInput->_consoleInsertKeyWasDown && (keys[kKeyInsert] & kKeyDownMask)) {
		keyInput->_consoleOverwriteMode = keyInput->_consoleOverwriteMode == 0;
	}

	keyInput->_consoleInsertKeyWasDown = keys[kKeyInsert] & kKeyDownMask;
}

int TextConsole::drawLine() {
	if (!_font) {
		_font = _engine->_textOverlay->createFont("MS Serif", 4.0f);
	}

	Common::strlcpy(_display, _text, sizeof(_display));

	for (int i = _length + 1; i >= _cursor; --i) {
		_display[i + 1] = _display[i];
	}

	if (_blinkCounter % 20 <= 10) {
		_display[_cursor] = 92;
	} else {
		_display[_cursor] = 47;
	}

	int visible = kViewWidth;

	if (_length - _viewStart < kViewWidth) {
		visible = _length - _viewStart;
	}

	for (int i = 0; i < visible + 1; ++i) {
		_display[i] = _display[i + _viewStart];
	}

	_display[visible + 1] = 0;

	_engine->_textOverlay->setFont(_font);
	_engine->_textOverlay->drawText(1.0f, 90.0f, 65280, "%s", _display);
	return _engine->_textOverlay->setFont(nullptr);
}

} // End of namespace ZeroComico
