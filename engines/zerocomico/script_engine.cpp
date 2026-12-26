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

#include "common/scummsys.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/anim_set.h"
#include "zerocomico/character.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/script_engine.h"
#include "zerocomico/sound/audio_manager.h"
#include "zerocomico/sound/speech.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

const int kMaxArguments = 8;
const int kMaxArrayLiteral = 128;
const int kArgumentTokenLimit = 4096;
const int kArgumentBufferSize = 4100;
const int kResolveBufferSize = 264;
const int kPathBufferSize = 256;
const int kNameSpillLimit = 39;

NamedNode::NamedNode() : _payload(nullptr), _prev(nullptr), _next(nullptr) {
	_name[0] = 0;
}

void NamedNode::setName(const char *source) {
	if (strlen(source) > kNameSpillLimit) {
		warning("NamedNode::setName(): name '%s' is longer than %d characters", source, kNameSpillLimit);
	}

	Common::strlcpy(_name, source, kNameSpillLimit + 1);
}

const char *NamedNode::namePrefix(const char *name) {
	char *buffer = g_engine->_scriptEngine->_namePrefixBuffer;
	int32 length = 0;

	while (*name && *name != '_') {
		if (length >= ScriptEngine::kNamePrefixBufferSize - 2) {
			warning("NamedNode::namePrefix(): prefix is too long");
			return " ";
		}

		buffer[length++] = *name++;
	}

	if (*name != '_') {
		buffer[length] = 0;
		return buffer;
	}

	buffer[length] = '_';
	buffer[length + 1] = 0;
	return buffer;
}

char *NamedNode::nameAfterPrefix(char *name) {
	while (*name && *name != '_') {
		++name;
	}

	if (!*name) {
		warning("NamedNode::nameAfterPrefix(): name has no prefix");
		return name;
	}

	return name + 1;
}

NamedList::NamedList() : _count(0), _first(nullptr), _last(nullptr) {
}

void NamedList::clear() {
	_first = nullptr;
	_last = nullptr;
	_count = 0;
}

NamedNode *NamedList::find(const char *name) {
	for (NamedNode *node = _first; node; node = node->_next) {
		if (scumm_stricmp(name, node->_name) == 0) {
			return node;
		}
	}

	return nullptr;
}

void *NamedList::append(NamedNode *node, const char *name) {
	void *result;

	if (name) {
		int32 index = 0;
		for (; index < 32 && name[index]; ++index) {
			node->_name[index] = name[index];
		}

		for (; index < 32; ++index) {
			node->_name[index] = 0;
		}
	}

	if (_first) {
		_last->_next = node;
		node->_prev = _last;
		node->_next = nullptr;
		_last = node;
		result = this;
		++_count;
	} else {
		_first = node;
		_last = node;
		node->_next = nullptr;
		result = node;
		node->_prev = nullptr;
		_count = 1;
	}

	return result;
}

void NamedList::remove(NamedNode *node) {
	if (node->_next) {
		if (node->_prev) {
			node->_prev->_next = node->_next;
			node->_next->_prev = node->_prev;
			--_count;
		} else {
			_first = node->_next;
			node->_next->_prev = nullptr;
			--_count;
		}
	} else if (node->_prev) {
		node->_prev->_next = nullptr;
		_last = node->_prev;
		--_count;
	} else {
		_last = nullptr;
		_first = nullptr;
		_count = 0;
	}
}

NamedNode *NamedList::getWrapped(int index) {
	if (!_count) {
		return nullptr;
	}

	int wrapped = index % _count;
	if (wrapped < 0) {
		warning("NamedList::getWrapped(): negative index");
		return nullptr;
	}

	int position = 0;

	for (NamedNode *node = _first; node; node = node->_next) {
		if (wrapped == position) {
			return node;
		}

		++position;
	}

	return nullptr;
}

void *NamedList::addEntry(const char *name, void *payload) {
	NamedNode *node = new NamedNode();
	void *result = append(node, name);

	node->_payload = payload;
	return result;
}

float ScriptInstructionArg::getNumber() const {
	ScriptVariable *index = static_cast<ScriptVariable *>(_primary.pointer);
	if (index) {
		ScriptVariable *base = static_cast<ScriptVariable *>(_secondary.pointer);
		return base[(int64)index->_value]._value;
	}

	return _secondary.number;
}

void ScriptInstructionArg::setNumber(float value) const {
	ScriptVariable *index = static_cast<ScriptVariable *>(_primary.pointer);
	if (index) {
		ScriptVariable *base = static_cast<ScriptVariable *>(_secondary.pointer);

		base[(int64)index->_value]._value = value;
	}
}

ScriptVariable *ScriptInstructionArg::getVariable() const {
	ScriptVariable *index = static_cast<ScriptVariable *>(_primary.pointer);
	ScriptVariable *base = static_cast<ScriptVariable *>(_secondary.pointer);
	return &base[(int64)index->_value];
}

ScriptInstruction::ScriptInstruction() : _command(nullptr), _character(nullptr), _world(nullptr), _script(nullptr), _prev(nullptr), _next(nullptr) {
	for (int i = 0; i < kMaxArguments; ++i) {
		_args[i]._primary.pointer = nullptr;
		_args[i]._secondary.pointer = nullptr;
	}
}

ScriptInstruction::~ScriptInstruction() {
	freeStringArgs();
}

void ScriptInstruction::freeStringArgs() {
	if (_command && _command->_signature) {
		const char *letter = _command->_signature;
		int index = 0;
		while (*letter && index < kMaxArguments) {
			if (*letter == 's') {
				if (_args[index]._primary.pointer) {
					delete[] static_cast<char *>(_args[index]._primary.pointer);
				}
			}

			++index;
			++letter;
		}
	}
}

void ScriptInstruction::takeStringArg(ScriptInstruction *instr, int index, char *destination, uint32 destinationSize) {
	const char *source = static_cast<const char *>(instr->_args[index]._primary.pointer);
	if (strlen(source) >= destinationSize) {
		warning("ScriptInstruction::takeStringArg(): string '%s' does not fit in %u bytes", source, destinationSize);
	}

	Common::strlcpy(destination, source, destinationSize);
	delete[] static_cast<char *>(instr->_args[index]._primary.pointer);
	instr->_args[index]._primary.pointer = nullptr;
}

ScriptCode::ScriptCode() : _engine(nullptr), _first(nullptr), _last(nullptr), _current(nullptr), _lastEntity(nullptr), _dialogCharacter(nullptr), _film(nullptr), _waitCounter(kWaitIdle), _sourceText(nullptr), _compileId(-1), _type(3) {
}

ScriptCode::~ScriptCode() {
	clear();
}

void ScriptCode::setType(int newType) {
	_type = newType;
}

void ScriptCode::clear() {
	ScriptInstruction *next;

	for (ScriptInstruction *instr = _first; instr; instr = next) {
		next = instr->_next;
		delete instr;
	}

	_last = nullptr;
	_first = nullptr;
	_current = nullptr;

	if (_sourceText) {
		delete[] _sourceText;
	}

	_sourceText = nullptr;
}

void ScriptCode::appendInstruction(ScriptInstruction *instr) {
	if (_first) {
		_last->_next = instr;
		instr->_prev = _last;
		instr->_next = nullptr;
		_last = instr;
	} else {
		_first = instr;
		_last = instr;
		instr->_next = nullptr;
		instr->_prev = nullptr;
	}
}

int ScriptCode::compile(TextStream *stream, World *world, Character *character, const char *endToken, int newType) {
	_engine = g_engine;

	ScriptEngine *scriptEngine = _engine->_scriptEngine;
	char token[TextStream::kTokenBufferSize];
	int32 tokenResult = 0;

	if (!scriptEngine->_commandsSorted) {
		qsort(scriptEngine->_commandTable, scriptEngine->_commandCount, sizeof(ScriptCommand *), ScriptCommand::compareByName);
		scriptEngine->_commandsSorted = 1;
	}

	int32 startPosition = stream->tell();

	if (scriptEngine->_compileId < ScriptEngine::kMaxCompileIds) {
		scriptEngine->_compileIdTable[scriptEngine->_compileId] = this;
	} else {
		warning("ScriptCode::compile(): more than %d scripts compiled", ScriptEngine::kMaxCompileIds);
	}

	_compileId = scriptEngine->_compileId++;
	setType(newType);

	while (true) {
		tokenResult = stream->getToken(token);
		if (scumm_stricmp(endToken, token) == 0 || tokenResult < 0) {
			break;
		}

		ScriptCommand key;
		ScriptCommand *keyPointer = &key;

		key._name = token;

		ScriptCommand **found = static_cast<ScriptCommand **>(bsearch(&keyPointer, scriptEngine->_commandTable, scriptEngine->_commandCount, sizeof(ScriptCommand *), ScriptCommand::compareByName));

		if (found && *found) {
			ScriptInstruction *instr = new ScriptInstruction();

			(*found)->compileArguments(stream, world, character, instr, this);
			appendInstruction(instr);
		}
	}

	if (_engine->_toolMode) {
		int32 endPosition = stream->tell();

		if (_sourceText) {
			delete[] _sourceText;
		}

		_sourceText = new char[endPosition - startPosition + 2];
		stream->seek(startPosition);
		stream->read(_sourceText, endPosition - startPosition);

		int32 tokenLength = 0;

		if (tokenResult >= 0) {
			tokenLength = strlen(endToken) + 1;
		}

		if (endPosition - startPosition - tokenLength >= 0) {
			_sourceText[endPosition - startPosition - tokenLength] = 0;
		} else {
			warning("ScriptCode::compile(): end token is longer than the script text");
			_sourceText[0] = 0;
		}

		stream->seek(endPosition);
	}

	scriptEngine->_pendingScriptList.addEntry("script", this);
	return 1;
}

int ScriptCode::run() {
	if (!_current) {
		_current = _first;
	}

	if (!_current) {
		return 0;
	}

	ScriptInstruction *next;

	do {
		next = _current->_command->_handler(this, _current);
		if (next == _current) {
			return 1;
		}

		_current = next;
	} while (next && !_engine->_fatalExitRequested);

	return 0;
}

ScriptCommand::ScriptCommand() : _engine(nullptr), _blockFlag(0), _name(nullptr), _signature(nullptr), _extraText(nullptr), _next(nullptr), _handler(nullptr) {
}

ScriptCommand::ScriptCommand(const char *commandName, const char *commandSignature, ScriptHandler commandHandler, int flag, const char *help) : _engine(g_engine) {
	ScriptEngine *scriptEngine = _engine->_scriptEngine;

	_name = commandName;
	_signature = commandSignature;
	_handler = commandHandler;
	_extraText = help;
	_blockFlag = flag;
	_next = scriptEngine->_commandListHead;
	scriptEngine->_commandListHead = this;

	if (scriptEngine->_commandCount < ScriptEngine::kMaxCommands) {
		scriptEngine->_commandTable[scriptEngine->_commandCount++] = this;
	} else {
		warning("ScriptCommand::ScriptCommand(): more than %d commands", ScriptEngine::kMaxCommands);
	}
}

int ScriptCommand::compareByName(const void *firstEntry, const void *secondEntry) {
	const ScriptCommand *const *first = static_cast<const ScriptCommand *const *>(firstEntry);
	const ScriptCommand *const *second = static_cast<const ScriptCommand *const *>(secondEntry);
	return scumm_stricmp((*first)->_name, (*second)->_name);
}

int ScriptCommand::compileArguments(TextStream *stream, World *world, Character *character, ScriptInstruction *instr, ScriptCode *script) {
	ScriptEngine *scriptEngine = _engine->_scriptEngine;
	DebugLog *debugLog = _engine->_debugLog;
	World *globalWorld = &_engine->_world;
	const char *letter = _signature;
	int argIndex = 0;
	char source[kArgumentBufferSize];

	instr->_command = this;
	instr->_character = character;
	instr->_world = world;
	instr->_script = script;
	scriptEngine->_compileStateA = 0;
	scriptEngine->_compileStateB = 0;

	int32 previousLimit = stream->setTokenLimit(kArgumentTokenLimit);

	if (_signature) {
		while (*letter) {
			bool variableMustExist = false;
			int32 tokenResult;

			switch (*letter) {
			case '$':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				{
					char *copy = new char[strlen(source) + 2];

					Common::strlcpy(copy, source, strlen(source) + 2);
					instr->_args[argIndex]._primary.pointer = copy;
				}

				break;

			case '.':
				if (argIndex < 2 || !world || !world->_scene) {
					warning("ScriptCommand::compileArguments(): clone letter without a source, a name or a scene");
					break;
				}

				{
					char *sourceName = instr->_args[argIndex - 2].getString();
					char *newName = instr->_args[argIndex - 1].getString();
					const char *prefix = NamedNode::namePrefix(newName);
					Entity *original = world->_scene->findEntity(sourceName);

					if (!world->_scene->findEntity(newName)) {
						if (original) {
							instr->_args[argIndex]._primary.pointer = world->_scene->createObject(original->_dllObject, prefix, newName);

							if (!instr->_args[argIndex]._primary.pointer) {
								debugLog->logError("Can't clone entity %s to %s", sourceName, newName);
							}
						} else {
							debugLog->logError("Can't find entity %s to clone", sourceName);
						}
					}
				}

				break;

			case 'A':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				if (!character || !character->_lastParsedAnimSet) {
					debugLog->logError("Cant find last animset for character %s", character ? character->_name : "");
					warning("ScriptCommand::compileArguments(): no animation set for the animation '%s'", source);
					return 0;
				}

				{
					Entity *animEntity = character->_lastParsedAnimSet->_entity;
					if (!animEntity) {
						debugLog->logError("Cant assign %s animation, i dont find entity for animset %s", character->_lastParsedAnimSet->_name, "");
						warning("ScriptCommand::compileArguments(): animation set without entity");
						return 0;
					}

					instr->_args[argIndex]._primary.integer = animEntity->findAnimIndex(source);

					if (instr->_args[argIndex]._primary.integer < 0) {
						return debugLog->logError("non trovo l' animazione %s per %s", source, animEntity->getName());
					}
				}

				break;

			case 'N':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				{
					float values[kMaxArrayLiteral];
					char element[kArgumentBufferSize];
					int32 valueCount = 0;

					while (!stream->isEof() && stream->getToken(1, element) > 0 && element[0] != '}' && element[0] != ']') {
						if (element[0] != '{' && element[0] != '[') {
							values[valueCount++] = (float)atof(element);

							if (valueCount == kMaxArrayLiteral) {
								debugLog->showMessage("Array %s has too many element..max is 128", source);
								valueCount = 0;
							}
						}
					}

					ScriptArray *array = static_cast<ScriptArray *>(globalWorld->_arrays.find(source));
					if (!array) {
						array = new ScriptArray(source, valueCount);
						globalWorld->_arrays.append(array, nullptr);
					}

					for (int32 i = 0; i < valueCount; ++i) {
						if (i < array->_count) {
							array->_elements[i]._value = values[i];
						} else {
							warning("ScriptCommand::compileArguments(): array '%s' has only %d elements", array->_name, array->_count);
							break;
						}
					}
				}

				break;

			case 'S':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				instr->_args[argIndex]._primary.pointer = _engine->_audioManager->findSample(source, 0);

				if (!instr->_args[argIndex]._primary.pointer) {
					return debugLog->logError("non trovo il sample %s", source);
				}

				break;

			case 'Z':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				instr->_args[argIndex]._primary.pointer = globalWorld->_arrays.find(source);
				break;

			case 'a':
			case 'c':
			case 'e':
			case 'r':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				{
					char *copy = new char[strlen(source) + 2];

					Common::strlcpy(copy, source, strlen(source) + 2);
					instr->_args[argIndex]._primary.pointer = copy;
				}

				break;

			case 'b':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				instr->_args[argIndex]._primary.integer = scumm_stricmp(source, "true") == 0;
				break;

			case 'd':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				instr->_args[argIndex]._primary.integer = source[0];
				break;

			case 'f':
				{
					float number = 0.0f;

					stream->readFloat(&number, 0);
					instr->_args[argIndex]._primary.number = number;
				}

				break;

			case 'i':
				{
					int32 integer = 0;

					stream->readInt(&integer, 0);
					instr->_args[argIndex]._primary.integer = integer;
				}

				break;

			case 'k':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				{
					KeyInput *keyInput = _engine->_keyInput;
					int action = keyInput->findAction(source);
					if (action < 0) {
						instr->_args[argIndex]._primary.pointer = keyInput->_keyState;
					} else {
						instr->_args[argIndex]._primary.pointer = &keyInput->_keyState[keyInput->_actions[action]._scanCode];
					}
				}

				break;

			case 'l':
			case 's':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				ScriptCommand::registerSayText(instr, character ? character->_name : nullptr, source);

				{
					char *copy = new char[strlen(source) + 2];

					Common::strlcpy(copy, source, strlen(source) + 2);
					instr->_args[argIndex]._primary.pointer = copy;
				}

				break;

			case 'o':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				if (!character) {
					warning("ScriptCommand::compileArguments(): object '%s' without a character", source);
					return debugLog->logError("non trovo l'object %s", source);
				}

				instr->_args[argIndex]._primary.pointer = character->findObject(source);

				if (!instr->_args[argIndex]._primary.pointer) {
					return debugLog->logError("non trovo l'object %s", source);
				}

				break;

			case 'v':
				variableMustExist = true;
				// fall through
			case 'n':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				{
					ScriptVariable *variable = static_cast<ScriptVariable *>(globalWorld->_variables.find(source));
					if (variable) {
						instr->_args[argIndex]._secondary.pointer = variable;
						instr->_args[argIndex]._primary.pointer = &scriptEngine->_globalVariable2;
					} else {
						ScriptArray *firstArray = static_cast<ScriptArray *>(globalWorld->_arrays.find(source));
						if (firstArray) {
							tokenResult = stream->getToken(source);
							if (tokenResult < 0) {
								return debugLog->logError("Errore nel parsing %d", tokenResult);
							}

							variable = static_cast<ScriptVariable *>(globalWorld->_variables.find(source));
							if (variable) {
								instr->_args[argIndex]._secondary.pointer = firstArray->_elements;
								instr->_args[argIndex]._primary.pointer = variable;
							} else {
								ScriptArray *secondArray = static_cast<ScriptArray *>(globalWorld->_arrays.find(source));
								if (secondArray) {
									tokenResult = stream->getToken(source);
									if (tokenResult < 0) {
										return debugLog->logError("Errore nel parsing %d", tokenResult);
									}

									int elementIndex = atoi(source);
									if (elementIndex < 0 || elementIndex >= secondArray->_count) {
										warning("ScriptCommand::compileArguments(): index %d outside array '%s'", elementIndex, secondArray->_name);
										elementIndex = 0;
									}

									instr->_args[argIndex]._secondary.pointer = firstArray->_elements;
									instr->_args[argIndex]._primary.pointer = &secondArray->_elements[elementIndex];
								} else {
									int elementIndex = atoi(source);
									if (elementIndex < 0 || elementIndex >= firstArray->_count) {
										warning("ScriptCommand::compileArguments(): index %d outside array '%s'", elementIndex, firstArray->_name);
										elementIndex = 0;
									}

									instr->_args[argIndex]._secondary.pointer = &firstArray->_elements[elementIndex];
									instr->_args[argIndex]._primary.pointer = &scriptEngine->_globalVariable2;
								}
							}
						} else if (variableMustExist) {
							debugLog->showMessage("Can't FIND variable/array %s compiling command %s in a script", source, instr->_command->_name);
							instr->_args[argIndex]._secondary.pointer = &scriptEngine->_globalVariable1;
							instr->_args[argIndex]._primary.pointer = &scriptEngine->_globalVariable2;
						} else {
							instr->_args[argIndex]._secondary.number = (float)atof(source);
							instr->_args[argIndex]._primary.pointer = nullptr;
						}
					}
				}

				break;

			default:
				break;
			}

			++letter;

			if (++argIndex >= kMaxArguments) {
				return 0;
			}
		}
	}

	stream->setTokenLimit(previousLimit);
	return 1;
}

int ScriptCommand::resolveArguments(World *world, Character *character, ScriptInstruction *instr, ScriptCode *script) {
	ScriptEngine *scriptEngine = _engine->_scriptEngine;
	DebugLog *debugLog = _engine->_debugLog;
	World *globalWorld = &_engine->_world;
	const char *letter = _signature;
	int argIndex = 0;
	Entity *entity = nullptr;
	char text[kResolveBufferSize];

	if (!_signature) {
		return 1;
	}

	while (*letter) {
		switch (*letter) {
		case '$':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));

			if (!scriptEngine->_lastResolvedAnimSet) {
				debugLog->logError("Cant find last animset for sensordef %s", text);
				warning("ScriptCommand::resolveArguments(): no animation set for the sensor definition '%s'", text);
				instr->_args[argIndex]._primary.pointer = nullptr;
				break;
			}

			instr->_args[argIndex]._primary.pointer = scriptEngine->_lastResolvedAnimSet->_sensorDefs.find(text);

			if (!instr->_args[argIndex]._primary.pointer) {
				debugLog->logError("Cant find sensordef %s in animset %s for character %s", text, scriptEngine->_lastResolvedAnimSet->_name, character ? character->_name : "");
			}

			break;

		case '*':
			{
				if (argIndex < 1 || !character) {
					warning("ScriptCommand::resolveArguments(): animation set letter without a name or a character");
					scriptEngine->_lastResolvedAnimSet = nullptr;
					break;
				}

				const char *animSetName = static_cast<const char *>(instr->_args[argIndex - 1]._primary.pointer);

				scriptEngine->_lastResolvedAnimSet = static_cast<AnimSet *>(character->_animSets.find(animSetName));

				if (!scriptEngine->_lastResolvedAnimSet) {
					debugLog->logError("Cant find AnimSet %s in character %s", animSetName, character->_name);
				}
			}

			break;

		case 'a':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));

			if (!entity) {
				debugLog->logError("Cant assign %s animation", text);
				warning("ScriptCommand::resolveArguments(): animation '%s' without an entity", text);
				return 0;
			}

			instr->_args[argIndex]._primary.integer = entity->findAnimIndex(text);

			if (instr->_args[argIndex]._primary.integer < 0) {
				return debugLog->logError("non trovo la animazione %s per %s", text, entity->getName());
			}

			break;

		case 'c':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));

			if (scumm_stricmp(text, "MainChar") != 0) {
				instr->_args[argIndex]._primary.pointer = globalWorld->_characters.find(text);
			} else {
				instr->_args[argIndex]._primary.pointer = globalWorld->_mainCharacter;
			}

			break;

		case 'e':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));

			if (scumm_stricmp(text, "MainEntity") != 0) {
				entity = world->_scene->findEntity(text);
				instr->_args[argIndex]._primary.pointer = entity;

				if (!instr->_args[argIndex]._primary.pointer) {
					if (!character) {
						warning("ScriptCommand::resolveArguments(): entity '%s' not found and no character", text);
						return 0;
					}

					instr->_args[argIndex]._primary.pointer = character->_entity;
					entity = character->_entity;
					debugLog->showMessage("Entity: %s not found", text);
				}
			} else {
				if (!globalWorld->_mainCharacter) {
					warning("ScriptCommand::resolveArguments(): main entity without a main character");
					return 0;
				}

				entity = globalWorld->_mainCharacter->_entity;
				instr->_args[argIndex]._primary.pointer = entity;
			}

			break;

		case 'l':
			{
				ScriptInstruction *candidate = script->_first;
				char *label = instr->_args[argIndex].getString();
				bool found = false;

				while (candidate) {
					if (candidate->_command->_handler == ScriptCommands::cmdLabel && candidate->_args[0]._primary.pointer && strcmp(candidate->_args[0].getString(), label) == 0) {
						delete[] label;
						instr->_args[argIndex]._primary.pointer = candidate;
						found = true;
						break;
					}

					candidate = candidate->_next;
				}

				if (!found) {
					warning("ScriptCommand::resolveArguments(): label '%s' not found", label);
					delete[] label;
					instr->_args[argIndex]._primary.pointer = nullptr;
				}
			}

			break;

		case 'r':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));
			instr->_args[argIndex]._primary.pointer = world->findRoom(text);

			if (!instr->_args[argIndex]._primary.pointer) {
				return debugLog->logError("non trovo la room %s", text);
			}

			break;

		default:
			break;
		}

		++letter;

		if (++argIndex >= kMaxArguments) {
			return 0;
		}
	}

	return 1;
}

void ScriptCommand::registerSayText(ScriptInstruction *instr, char *characterName, char *text) {
	ScriptHandler handler = instr->_command->_handler;
	if (handler == ScriptCommands::cmdSay || handler == ScriptCommands::cmdSayn || handler == ScriptCommands::cmdCsay) {
		if (handler == ScriptCommands::cmdCsay) {
			characterName = instr->_args[0].getString();
		}

		ZeroComicoEngine *engine = instr->_command->_engine;

		if (!engine->_speechTracingOnlyCutScene) {
			engine->_speech->registerText(characterName, text);
		}
	}
}

ScriptVariable::ScriptVariable() : _value(0.0f) {
}

void ScriptVariable::set(const char *source, float newValue) {
	setName(source);
	_value = newValue;
}

ScriptArray::ScriptArray(const char *source, int32 elementCount) {
	setName(source);
	_elements = new ScriptVariable[elementCount];
	_count = elementCount;
}

ScriptArray::~ScriptArray() {
	delete[] _elements;
}

GenericArray::GenericArray(const char *source) : _count(0) {
	setName(source);
	memset(_values, 0, sizeof(_values));
}

ScriptEngine::ScriptEngine(ZeroComicoEngine *engineOwner) : _engine(engineOwner), _commandListHead(nullptr), _commandCount(0), _commandsSorted(0), _compileId(0), _scriptTextBuffer(nullptr), _scriptTextBufferSize(0) {
	engineOwner->_scriptEngine = this;

	for (int i = 0; i < kMaxCommands; ++i) {
		_commandTable[i] = nullptr;
	}

	for (int i = 0; i < kMaxCompileIds; ++i) {
		_compileIdTable[i] = nullptr;
	}

	for (int i = 0; i < kMaxThreads; ++i) {
		_normalThreads[i] = nullptr;
		_renderThreads[i] = nullptr;
		_triggerThreads[i] = nullptr;
	}

	_compileStateA = 0;
	_compileStateB = 0;
	_lastResolvedAnimSet = nullptr;
	memset(_namePrefixBuffer, 0, sizeof(_namePrefixBuffer));

	_condition = 0;
	_prevCondition = 0;
	_conditionMode = 0;
	_takeObjectFirst = nullptr;
	_takeObjectSecond = nullptr;
	_takeState = 0;
	_chplaceCutStarted = 0;
	_savedCameraMode = 0;
	_portalsEnabledBeforeOff = 0;
	_portalsEnabledReserved = 0;
	_executReserved = 0;
	_mapCursorOverlay = nullptr;
	_mapCursorOriginOffsetX = -1.0f;
	_mapCursorOriginOffsetY = -1.3f;
	_fixedImageObject = nullptr;
	_menuX = 0.0f;
	_menuY = 0.0f;
	_menuLineStep = 0.0f;
	_menuTextColor = 0xFFFFFF;
	_menuNormalColor = 0xFF00;
	_menuSelectedColor = 0xFFFF00;
	memset(_menuSlideEmptyText, 0, sizeof(_menuSlideEmptyText));
	Common::strlcpy(_emptySlotText, "Empty slot", sizeof(_emptySlotText));
	_snapshotOverlayLayer = nullptr;
	_screenOverlayLayer = nullptr;
	_slotTextureLayer = nullptr;
	_noSaveOverlayLayer = nullptr;
	_optionsOverlayLayer = nullptr;
	_playCdFilmFrameDrawn = 0;

	registerCommands();
}

ScriptEngine::~ScriptEngine() {
	ScriptCommand *next;

	for (ScriptCommand *command = _commandListHead; command; command = next) {
		next = command->_next;
		delete command;
	}

	_commandListHead = nullptr;
	_commandCount = 0;
}

void ScriptEngine::registerCommands() {
	ScriptCommands::registerCmdTest();
	ScriptCommands::registerCmdTestEq();
	ScriptCommands::registerCmdTestNotEq();
	ScriptCommands::registerCmdTestLess();
	ScriptCommands::registerCmdTestGreater();
	ScriptCommands::registerCmdAnd();
	ScriptCommands::registerCmdOr();
	ScriptCommands::registerCmdIfTest();
	ScriptCommands::registerCmdGetMouse();
	ScriptCommands::registerCmdSelMouse();
	ScriptCommands::registerCmdPlayOpenCut();
	ScriptCommands::registerCmdSetOpenCut();
	ScriptCommands::registerCmdPlayCut();
	ScriptCommands::registerCmdPlayOpenCutS();
	ScriptCommands::registerCmdPlayCutS();
	ScriptCommands::registerCmdLoopCut();
	ScriptCommands::registerCmdHideCut();
	ScriptCommands::registerCmdPauseCut();
	ScriptCommands::registerCmdUnhideCut();
	ScriptCommands::registerCmdWaitCut();
	ScriptCommands::registerCmdRunCut();
	ScriptCommands::registerCmdStopCut();
	ScriptCommands::registerCmdGiveLifeToChar();
	ScriptCommands::registerCmdBreakLifeToChar();
	ScriptCommands::registerCmdSubEnergy();
	ScriptCommands::registerCmdResetEnergy();
	ScriptCommands::registerCmdHitPlay();
	ScriptCommands::registerCmdSetState();
	ScriptCommands::registerCmdCSetState();
	ScriptCommands::registerCmdSetNextState();
	ScriptCommands::registerCmdWalkTo();
	ScriptCommands::registerCmdIfLastHitInFront();
	ScriptCommands::registerCmdIfCharInFigthState();
	ScriptCommands::registerCmdContextSdef();
	ScriptCommands::registerCmdIfMainCharDistance();
	ScriptCommands::registerCmdSetAnimSet();
	ScriptCommands::registerCmdIfCurrentAnimSet();
	ScriptCommands::registerCmdOperateOnObject();
	ScriptCommands::registerCmdHitSample();
	ScriptCommands::registerCmdMsAudioClass();
	ScriptCommands::registerCmdMsSetMusicVolume();
	ScriptCommands::registerCmdMsPushMusic();
	ScriptCommands::registerCmdMsPopMusic();
	ScriptCommands::registerCmdMchShutup();
	ScriptCommands::registerCmdMchPushMasterVolume();
	ScriptCommands::registerCmdMchPopMasterVolume();
	ScriptCommands::registerCmdMsSmpDefault();
	ScriptCommands::registerCmdSmpLoad();
	ScriptCommands::registerCmdSmpPlay();
	ScriptCommands::registerCmdSmpStop();
	ScriptCommands::registerCmdSmpUnload();
	ScriptCommands::registerCmdSmpVolume();
	ScriptCommands::registerCmdSmpShutup();
	ScriptCommands::registerCmdSmpMasterVolume();
	ScriptCommands::registerCmdEnvsoundState();
	ScriptCommands::registerCmdSmpParam();
	ScriptCommands::registerCmdOpendoorActang();
	ScriptCommands::registerCmdOpendoorChang();
	ScriptCommands::registerCmdOpendoorDDX();
	ScriptCommands::registerCmdOpendoorDDZ();
	ScriptCommands::registerCmdOpendoorDDA();
	ScriptCommands::registerCmdOpendoorASA();
	ScriptCommands::registerCmdOpendoorDDAA();
	ScriptCommands::registerCmdOpendoorDDS01();
	ScriptCommands::registerCmdOpendoorDDS02();
	ScriptCommands::registerCmdOpendoor();
	ScriptCommands::registerCmdOpendoorSl();
	ScriptCommands::registerCmdOpendoorSr();
	ScriptCommands::registerCmdOpendoorSu();
	ScriptCommands::registerCmdOpendoorSd();
	ScriptCommands::registerCmdNocrOpendoor();
	ScriptCommands::registerCmdNocrOpendoorSl();
	ScriptCommands::registerCmdNocrOpendoorSr();
	ScriptCommands::registerCmdNocrOpendoorSu();
	ScriptCommands::registerCmdNocrOpendoorSd();
	ScriptCommands::registerCmdChplace();
	ScriptCommands::registerCmdTake();
	ScriptCommands::registerCmdWaitTake();
	ScriptCommands::registerCmdIfCutisfinished();
	ScriptCommands::registerCmdE3dModifySubMaterial();
	ScriptCommands::registerCmdE3dModifySubMaterialByIndex();
	ScriptCommands::registerCmdPlayByIndex();
	ScriptCommands::registerCmdWaitPlayByIndex();
	ScriptCommands::registerCmdSetHidingByRange();
	ScriptCommands::registerCmdSetPosByIndex();
	ScriptCommands::registerCmdFog();
	ScriptCommands::registerCmdDcue();
	ScriptCommands::registerCmdDcueSingle();
	ScriptCommands::registerCmdDcueRanges();
	ScriptCommands::registerCmdDcueState();
	ScriptCommands::registerCmdDcueAll();
	ScriptCommands::registerCmdAmbient256();
	ScriptCommands::registerCmdAddsingle();
	ScriptCommands::registerCmdRemsingle();
	ScriptCommands::registerCmdHideSubobj();
	ScriptCommands::registerCmdUnhideSubobj();
	ScriptCommands::registerCmdGetEntityPos();
	ScriptCommands::registerCmdSetEntityPos();
	ScriptCommands::registerCmdShowImage();
	ScriptCommands::registerCmdHideImage();
	ScriptCommands::registerCmdMapCursorstate();
	ScriptCommands::registerCmdSetposX();
	ScriptCommands::registerCmdSetposY();
	ScriptCommands::registerCmdSetposZ();
	ScriptCommands::registerCmdSetCharacterPosX();
	ScriptCommands::registerCmdGetCharacterPos();
	ScriptCommands::registerCmdSetposZByIndex();
	ScriptCommands::registerCmdHideByIndex();
	ScriptCommands::registerCmdSwapEntityPosByindex();
	ScriptCommands::registerCmdSetposOnEntityByindex();
	ScriptCommands::registerCmdLoadFiximage();
	ScriptCommands::registerCmdShowFiximage();
	ScriptCommands::registerCmdReleaseFiximage();
	ScriptCommands::registerCmdSetCursor();
	ScriptCommands::registerCmdShowCursor();
	ScriptCommands::registerCmdVariable();
	ScriptCommands::registerCmdSetIfEqarray();
	ScriptCommands::registerCmdArray();
	ScriptCommands::registerCmdLabel();
	ScriptCommands::registerCmdJmp();
	ScriptCommands::registerCmdWjmp();
	ScriptCommands::registerCmdJmpIfNz();
	ScriptCommands::registerCmdJmpIfZ();
	ScriptCommands::registerCmdJmpIfE();
	ScriptCommands::registerCmdJmpIfNe();
	ScriptCommands::registerCmdJmpIfL();
	ScriptCommands::registerCmdJmpIfG();
	ScriptCommands::registerCmdWjmpIfNz();
	ScriptCommands::registerCmdWjmpIfZ();
	ScriptCommands::registerCmdWjmpIfL();
	ScriptCommands::registerCmdJmpIfKey();
	ScriptCommands::registerCmdBlock();
	ScriptCommands::registerCmdIfKey();
	ScriptCommands::registerCmdEndif();
	ScriptCommands::registerCmdElse();
	ScriptCommands::registerCmdEndThread();
	ScriptCommands::registerCmdBeginThread();
	ScriptCommands::registerCmdBeginRthread();
	ScriptCommands::registerCmdIfG();
	ScriptCommands::registerCmdIfL();
	ScriptCommands::registerCmdIfGe();
	ScriptCommands::registerCmdIfLe();
	ScriptCommands::registerCmdIfE();
	ScriptCommands::registerCmdIfNe();
	ScriptCommands::registerCmdIfNz();
	ScriptCommands::registerCmdIfZ();
	ScriptCommands::registerCmdIfInrange();
	ScriptCommands::registerCmdIfOutrange();
	ScriptCommands::registerCmdSwitch();
	ScriptCommands::registerCmdModifySentence();
	ScriptCommands::registerCmdGetLastChoisePos();
	ScriptCommands::registerCmdSetChoise();
	ScriptCommands::registerCmdRnd();
	ScriptCommands::registerCmdMov();
	ScriptCommands::registerCmdAdd();
	ScriptCommands::registerCmdDec();
	ScriptCommands::registerCmdInc();
	ScriptCommands::registerCmdSub();
	ScriptCommands::registerCmdMul();
	ScriptCommands::registerCmdDiv();
	ScriptCommands::registerCmdPrintn();
	ScriptCommands::registerCmdPrintnXy();
	ScriptCommands::registerCmdPrintXy();
	ScriptCommands::registerCmdScale();
	ScriptCommands::registerCmdPlay();
	ScriptCommands::registerCmdPlayl();
	ScriptCommands::registerCmdSetSpecialAction();
	ScriptCommands::registerCmdWaitPlay();
	ScriptCommands::registerCmdWaitLastPlay();
	ScriptCommands::registerCmdSetpos();
	ScriptCommands::registerCmdSetp();
	ScriptCommands::registerCmdCopyrtEeafAbs();
	ScriptCommands::registerCmdCopyrtOffset();
	ScriptCommands::registerCmdCopyrtEef();
	ScriptCommands::registerCmdSetCharPosEntity();
	ScriptCommands::registerCmdSetCharPos2DEntity();
	ScriptCommands::registerCmdSetCharPosCoords();
	ScriptCommands::registerCmdUpdateCharScale();
	ScriptCommands::registerCmdSetCharPosVector();
	ScriptCommands::registerCmdSetYInterpVector();
	ScriptCommands::registerCmdSetYVector();
	ScriptCommands::registerCmdSetEntityPosVector();
	ScriptCommands::registerCmdCloneEntity();
	ScriptCommands::registerCmdInsertInBackground();
	ScriptCommands::registerCmdSetCharRotationVector();
	ScriptCommands::registerCmdSetCameraMode();
	ScriptCommands::registerCmdLockCameraMode();
	ScriptCommands::registerCmdUnLockCameraMode();
	ScriptCommands::registerCmdFakeCutScene();
	ScriptCommands::registerCmdFakeDialog();
	ScriptCommands::registerCmdSetSpotCameraParameters();
	ScriptCommands::registerCmdSetcamera();
	ScriptCommands::registerCmdSetEntityRotation();
	ScriptCommands::registerCmdSetfocus();
	ScriptCommands::registerCmdSetfocusOffsetEaef();
	ScriptCommands::registerCmdResetcamera();
	ScriptCommands::registerCmdSetplace();
	ScriptCommands::registerCmdCsetplace();
	ScriptCommands::registerCmdSetmap();
	ScriptCommands::registerCmdPortalsOff();
	ScriptCommands::registerCmdPortalsOn();
	ScriptCommands::registerCmdPlayMusic();
	ScriptCommands::registerCmdSetNextMpCode();
	ScriptCommands::registerCmdIfplace();
	ScriptCommands::registerCmdIfcplace();
	ScriptCommands::registerCmdIfCharInDialog();
	ScriptCommands::registerCmdIfIsPlayingCut();
	ScriptCommands::registerCmdIfIsOpenMenuInterface();
	ScriptCommands::registerCmdIfNoKeyPressed();
	ScriptCommands::registerCmdIfIsOpenInterface();
	ScriptCommands::registerCmdIfobjstate();
	ScriptCommands::registerCmdIfCobjstate();
	ScriptCommands::registerCmdSetobj();
	ScriptCommands::registerCmdCsetobj();
	ScriptCommands::registerCmdLinkentity();
	ScriptCommands::registerCmdLinksubobj();
	ScriptCommands::registerCmdHide();
	ScriptCommands::registerCmdUnhide();
	ScriptCommands::registerCmdE3DHide();
	ScriptCommands::registerCmdE3DUnhide();
	ScriptCommands::registerCmdE3DParse();
	ScriptCommands::registerCmdSetLightState();
	ScriptCommands::registerCmdShowIFace();
	ScriptCommands::registerCmdShowData();
	ScriptCommands::registerCmdSetStartPosition();
	ScriptCommands::registerCmdUnlinkentity();
	ScriptCommands::registerCmdSay();
	ScriptCommands::registerCmdSayn();
	ScriptCommands::registerCmdCsay();
	ScriptCommands::registerCmdCsayTextable();
	ScriptCommands::registerCmdCsayFromTextable();
	ScriptCommands::registerCmdWaitSay();
	ScriptCommands::registerCmdCwaitSay();
	ScriptCommands::registerCmdSetDialogCameras();
	ScriptCommands::registerCmdCharon();
	ScriptCommands::registerCmdStartDialog();
	ScriptCommands::registerCmdStartWork();
	ScriptCommands::registerCmdWaitLastDialog();
	ScriptCommands::registerCmdSetNoCameraReset();
	ScriptCommands::registerCmdSetCurrentAnimSet();
	ScriptCommands::registerCmdUpdateInventory();
	ScriptCommands::registerCmdIfobjselected();
	ScriptCommands::registerCmdIfobjininv();
	ScriptCommands::registerCmdIfallobjnoselected();
	ScriptCommands::registerCmdDeSelectObj();
	ScriptCommands::registerCmdSetsample();
	ScriptCommands::registerCmdAddobjininv();
	ScriptCommands::registerCmdSubobjininv();
	ScriptCommands::registerCmdSelectObjInInv();
	ScriptCommands::registerCmdIfHeHasMoney();
	ScriptCommands::registerCmdIfInDialog();
	ScriptCommands::registerCmdIfcombine();
	ScriptCommands::registerCmdAddmoney();
	ScriptCommands::registerCmdPlayFilm();
	ScriptCommands::registerCmdPlayCDFilm();
	ScriptCommands::registerCmdWaitLastFilm();
	ScriptCommands::registerCmdLastframeFilm();
	ScriptCommands::registerCmdHide3d();
	ScriptCommands::registerCmdUnhide3d();
	ScriptCommands::registerCmdDisable3d();
	ScriptCommands::registerCmdEnable3d();
	ScriptCommands::registerCmdPlaysample();
	ScriptCommands::registerCmdPlaysampleByIndex();
	ScriptCommands::registerCmdWaitTime();
	ScriptCommands::registerCmdWaitFrames();
	ScriptCommands::registerCmdHideDialog();
	ScriptCommands::registerCmdUnhideDialog();
	ScriptCommands::registerCmdQuitGame();
	ScriptCommands::registerCmdRestoreMainplace();
	ScriptCommands::registerCmdGetSavedMainplace();
	ScriptCommands::registerCmdSaveMainplace();
	ScriptCommands::registerCmdChangeMainplace();
	ScriptCommands::registerCmdChangeMainplaceTTable();
	ScriptCommands::registerCmdFacefilm();
	ScriptCommands::registerCmdCopymat();
	ScriptCommands::registerCmdStartchat();
	ScriptCommands::registerCmdIfvargreat();
	ScriptCommands::registerCmdIfvarless();
	ScriptCommands::registerCmdIfvargreateq();
	ScriptCommands::registerCmdIfvarlesseq();
	ScriptCommands::registerCmdIfvareq();
	ScriptCommands::registerCmdIfvarnoteq();
	ScriptCommands::registerCmdIfvartrue();
	ScriptCommands::registerCmdIfvarfalse();
	ScriptCommands::registerCmdVarset();
	ScriptCommands::registerCmdVaradd();
	ScriptCommands::registerCmdVarsub();
	ScriptCommands::registerCmdVarmultiply();
	ScriptCommands::registerCmdVardivide();
	ScriptCommands::registerCmdSetchGhostfx();
	ScriptCommands::registerCmdSetWaitState();
	ScriptCommands::registerCmdSetchar();
	ScriptCommands::registerCmdIfcharstate();
	ScriptCommands::registerCmdShutup();
	ScriptCommands::registerCmdShutupAll();
	ScriptCommands::registerCmdShutupAllNPG();
	ScriptCommands::registerCmdWaitNoCollide();
	ScriptCommands::registerCmdSetAttackDelay();
	ScriptCommands::registerCmdSetAttackPauseLength();
	ScriptCommands::registerCmdSetAttackPauseStat();
	ScriptCommands::registerCmdSetJumpAttack();
	ScriptCommands::registerCmdSetHandicap();
	ScriptCommands::registerCmdForceCharStay();
	ScriptCommands::registerCmdMenuOff();
	ScriptCommands::registerCmdDisableInterface();
	ScriptCommands::registerCmdDisableMenuInterface();
	ScriptCommands::registerCmdDisableChangeOfWeapon();
	ScriptCommands::registerCmdDisableCollision();
	ScriptCommands::registerCmdDisableCombatMusic();
	ScriptCommands::registerCmdReserveExecut();
	ScriptCommands::registerCmdFreeExecut();
	ScriptCommands::registerCmdClearAll();
	ScriptCommands::registerCmdResetPngPosition();
	ScriptCommands::registerCmdHideCharacter();
	ScriptCommands::registerCmdUnhideCharacter();
	ScriptCommands::registerCmdSetMainPlayer();
	ScriptCommands::registerCmdIfIsMainChar();
	ScriptCommands::registerCmdSetClassVolume();
	ScriptCommands::registerCmdSetGlobalMasterVolume();
	ScriptCommands::registerCmdHitfx();
	ScriptCommands::registerCmdSpecialSet();
	ScriptCommands::registerCmdResetparticles();
	ScriptCommands::registerCmdMenuGetSnapshot();
	ScriptCommands::registerCmdMenuSaveSnapshot();
	ScriptCommands::registerCmdMenuLoadSnapshot();
	ScriptCommands::registerCmdMenuState();
	ScriptCommands::registerCmdMenuClear();
	ScriptCommands::registerCmdMenuBegin();
	ScriptCommands::registerCmdMenuCtext();
	ScriptCommands::registerCmdMenuText();
	ScriptCommands::registerCmdMenuSetEmptyFiletext();
	ScriptCommands::registerCmdMenuDisplayFiles();
	ScriptCommands::registerCmdIfEmptyFile();
	ScriptCommands::registerCmdSetLoadFile();
	ScriptCommands::registerCmdSetSaveFile();
	ScriptCommands::registerCmdMenuSetColors();
	ScriptCommands::registerCmdMenuSpace();
	ScriptCommands::registerCmdMenuButton();
	ScriptCommands::registerCmdMenuSlide();
	ScriptCommands::registerCmdMenuList();
	ScriptCommands::registerCmdMenuHandler();
	ScriptCommands::registerCmdMenuSetShadows();
	ScriptCommands::registerCmdMenuSetMusicVolume();
	ScriptCommands::registerCmdE3dAntialias();
	ScriptCommands::registerCmdResetMaterialFilm();
}

int ScriptEngine::loadScriptFiles(char **names, char *extension) {
	int loaded = 0;

	for (int i = 0; names[i]; ++i) {
		char path[kPathBufferSize];
		char label[kPathBufferSize];
		uint32 startSeconds = g_system->getMillis() / 1000;

		_engine->_lucifer->setDataRoot(_engine->_gamePath);
		_engine->_lucifer->changeDirectory(_engine->_gamePath);

		if (_engine->_allInRoot) {
			Common::strlcpy(path, names[i], sizeof(path));
		} else {
			snprintf(path, sizeof(path), "%s/gameplay/%s", _engine->_mainplaceName, names[i]);
		}

		if (extension) {
			Common::strlcat(path, extension, sizeof(path));
		}

		if (!_engine->_world.parseUniversal(path, 0)) {
			_engine->_debugLog->fatalError("Error loading script file %s%s", names[i], extension);
		}

		loaded = 1;
		snprintf(label, sizeof(label), "loading %s", names[i]);

		double elapsed = (double)(g_system->getMillis() / 1000 - startSeconds);

		if (_engine->_timerLogEnabled) {
			_engine->_debugLog->logDebug("TIMER: \"%s\"  in  %6.0f seconds.\n", label, elapsed);
		}

		++_engine->_progressCounter;
	}

	return loaded;
}

int ScriptEngine::resolvePendingScripts(World *world) {
	NamedNode *next;

	for (NamedNode *node = _pendingScriptList._first; node; node = node->_next) {
		ScriptCode *script = static_cast<ScriptCode *>(node->_payload);
		for (ScriptInstruction *instr = script->_first; instr; instr = instr->_next) {
			instr->_command->resolveArguments(world, instr->_character, instr, script);
		}
	}

	for (NamedNode *node = _pendingScriptList._first; node; node = next) {
		next = node->_next;
		delete node;
	}

	_pendingScriptList.clear();
	return 1;
}

ScriptInstruction *ScriptEngine::forkThread(ScriptInstruction *instr, ScriptInstruction **threads, ScriptInstruction *endInstr) {
	if (!endInstr) {
		_engine->_debugLog->showMessage("Error Executing ge_Script Code: Thread don't close");
		return instr->_next;
	}

	if (!threads[0]) {
		for (int i = 0; i < kMaxThreads; ++i) {
			threads[i] = nullptr;
		}
	}

	int slot;

	for (slot = 0; slot < kMaxThreads; ++slot) {
		if (!threads[slot]) {
			threads[slot] = instr->_next;
			break;
		}
	}

	if (slot == kMaxThreads) {
		_engine->_debugLog->showMessage("Error Executing ge_Script Code: No Thread Slot Available MAX is %d", kMaxThreads);
		return instr->_next;
	}

	return endInstr->_next;
}

int ScriptEngine::runThreads(ScriptInstruction **threads) {
	for (int i = 0; i < kMaxThreads && !_engine->_fatalExitRequested; ++i) {
		ScriptInstruction *instr = threads[i];
		if (instr) {
			ScriptCode *script = instr->_script;
			ScriptInstruction *saved = script->_current;

			script->_current = instr;
			script->run();
			threads[i] = script->_current;
			script->_current = saved;
		}
	}

	return kMaxThreads;
}

int ScriptEngine::runRenderThreads() {
	return runThreads(_renderThreads);
}

int ScriptEngine::runNormalThreads() {
	return runThreads(_normalThreads);
}

int ScriptEngine::runTriggerThreads() {
	return runThreads(_triggerThreads);
}

} // End of namespace ZeroComico
