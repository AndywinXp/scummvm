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
#include "zerocomico/audio_film.h"
#include "zerocomico/character.h"
#include "zerocomico/engine_state.h"
#include "zerocomico/interface.h"
#include "zerocomico/script_engine.h"
#include "zerocomico/text_stream.h"
#include "zerocomico/world.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

const int kMaxArguments = 8;
const int kMaxArrayLiteral = 128;
const int kArgumentTokenLimit = 4096;
const int kArgumentBufferSize = 4100;
const int kResolveBufferSize = 264;
const int kPathBufferSize = 256;
const int kNameSpillLimit = 39;
const float kPi = 3.14159265f;

}

DoorParameters::DoorParameters() {
	actAngle[0] = 1.5707964f;
	actAngle[1] = kPi;
	actAngle[2] = -1.5707964f;
	actAngle[3] = 0.0f;
	changeAngle[0] = 1.5707964f;
	changeAngle[1] = kPi;
	changeAngle[2] = -1.5707964f;
	changeAngle[3] = 0.0f;
	ddx[0] = 1.0f;
	ddx[1] = 1.0f;
	ddx[2] = 1.0f;
	ddx[3] = 1.0f;
	ddz[0] = 0.0f;
	ddz[1] = 0.0f;
	ddz[2] = 0.0f;
	ddz[3] = 0.0f;
	dda[0] = -1.5707964f;
	dda[1] = kPi;
	dda[2] = -1.5707964f;
	dda[3] = 0.0f;
	asa = kPi;
	ddaa[0] = 0.0f;
	ddaa[1] = kPi;
	ddaa[2] = 0.0f;
	ddaa[3] = kPi;
	dds01[0] = -1.0f;
	dds01[1] = 1.0f;
	dds01[2] = 1.0f;
	dds01[3] = 1.0f;
	dds02[0] = 1.0f;
	dds02[1] = 1.0f;
	dds02[2] = -1.0f;
	dds02[3] = 1.0f;
}

NamedNode::NamedNode() : payload(nullptr), prev(nullptr), next(nullptr) {
	name[0] = 0;
}

void NamedNode::setName(const char *source) {
	if (strlen(source) > kNameSpillLimit) {
		warning("NamedNode::setName(): name '%s' is longer than %d characters", source, kNameSpillLimit);
	}

	Common::strlcpy(name, source, kNameSpillLimit + 1);
}

const char *NamedNode::namePrefix(const char *name) {
	char *buffer = g_engine->scriptEngine->namePrefixBuffer;
	int32 length = 0;

	while (*name && *name != '_') {
		if (length >= ScriptEngine::kNamePrefixBufferSize - 2) {
			warning("NamedNode::namePrefix(): prefix is too long");
			return " ";
		}

		buffer[length++] = *name++;
	}

	if (*name != '_') {
		return " ";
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

NamedList::NamedList() : count(0), unk4(0), first(nullptr), last(nullptr), buffer(nullptr) {
}

void NamedList::clear() {
	if (buffer) {
		free(buffer);
		buffer = nullptr;
	}

	first = nullptr;
	last = nullptr;
	count = 0;
	unk4 = 0;
}

NamedNode *NamedList::find(const char *name) {
	for (NamedNode *node = first; node; node = node->next) {
		if (scumm_stricmp(name, node->name) == 0) {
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
			node->name[index] = name[index];
		}

		for (; index < 32; ++index) {
			node->name[index] = 0;
		}
	}

	if (first) {
		last->next = node;
		node->prev = last;
		node->next = nullptr;
		last = node;
		result = this;
		++count;
	} else {
		first = node;
		last = node;
		node->next = nullptr;
		result = node;
		node->prev = nullptr;
		count = 1;
	}

	return result;
}

void NamedList::remove(NamedNode *node) {
	if (node->next) {
		if (node->prev) {
			node->prev->next = node->next;
			node->next->prev = node->prev;
			--count;
		} else {
			first = node->next;
			node->next->prev = nullptr;
			--count;
		}
	} else if (node->prev) {
		node->prev->next = nullptr;
		last = node->prev;
		--count;
	} else {
		last = nullptr;
		first = nullptr;
		count = 0;
	}
}

NamedNode *NamedList::getWrapped(int index) {
	if (!count) {
		return nullptr;
	}

	int wrapped = index % count;
	if (wrapped < 0) {
		warning("NamedList::getWrapped(): negative index");
		return nullptr;
	}

	if (buffer) {
		return static_cast<NamedNode **>(buffer)[wrapped];
	}

	int position = 0;

	for (NamedNode *node = first; node; node = node->next) {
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

	node->payload = payload;
	return result;
}

float ScriptInstructionArg::getNumber() const {
	ScriptVariable *index = static_cast<ScriptVariable *>(primary.pointer);
	if (index) {
		ScriptVariable *base = static_cast<ScriptVariable *>(secondary.pointer);
		return base[(int64)index->value].value;
	}

	return secondary.number;
}

void ScriptInstructionArg::setNumber(float value) const {
	ScriptVariable *index = static_cast<ScriptVariable *>(primary.pointer);
	if (index) {
		ScriptVariable *base = static_cast<ScriptVariable *>(secondary.pointer);

		base[(int64)index->value].value = value;
	}
}

ScriptVariable *ScriptInstructionArg::getVariable() const {
	ScriptVariable *index = static_cast<ScriptVariable *>(primary.pointer);
	ScriptVariable *base = static_cast<ScriptVariable *>(secondary.pointer);
	return &base[(int64)index->value];
}

ScriptInstruction::ScriptInstruction() : command(nullptr), character(nullptr), world(nullptr), script(nullptr), prev(nullptr), next(nullptr) {
	for (int i = 0; i < kMaxArguments; ++i) {
		args[i].primary.pointer = nullptr;
		args[i].secondary.pointer = nullptr;
	}
}

ScriptInstruction::~ScriptInstruction() {
	freeStringArgs();
}

void ScriptInstruction::freeStringArgs() {
	if (command && command->signature) {
		const char *letter = command->signature;
		int index = 0;
		while (*letter && index < kMaxArguments) {
			if (*letter == 's') {
				if (args[index].primary.pointer) {
					delete[] static_cast<char *>(args[index].primary.pointer);
				}
			}

			++index;
			++letter;
		}
	}
}

void ScriptInstruction::takeStringArg(ScriptInstruction *instr, int index, char *destination, uint32 destinationSize) {
	const char *source = static_cast<const char *>(instr->args[index].primary.pointer);
	if (strlen(source) >= destinationSize) {
		warning("ScriptInstruction::takeStringArg(): string '%s' does not fit in %u bytes", source, destinationSize);
	}

	Common::strlcpy(destination, source, destinationSize);
	delete[] static_cast<char *>(instr->args[index].primary.pointer);
	instr->args[index].primary.pointer = nullptr;
}

ScriptCode::ScriptCode() : first(nullptr), last(nullptr), current(nullptr), lastEntity(nullptr), dialogCharacter(nullptr), film(nullptr), waitCounter(kWaitIdle), sourceText(nullptr), compileId(-1), type(3) {
}

ScriptCode::~ScriptCode() {
	clear();
}

void ScriptCode::setType(int newType) {
	type = newType;
}

void ScriptCode::clear() {
	ScriptInstruction *next;

	for (ScriptInstruction *instr = first; instr; instr = next) {
		next = instr->next;
		delete instr;
	}

	last = nullptr;
	first = nullptr;
	current = nullptr;

	if (sourceText) {
		delete[] sourceText;
	}

	sourceText = nullptr;
}

void ScriptCode::appendInstruction(ScriptInstruction *instr) {
	if (first) {
		last->next = instr;
		instr->prev = last;
		instr->next = nullptr;
		last = instr;
	} else {
		first = instr;
		last = instr;
		instr->next = nullptr;
		instr->prev = nullptr;
	}
}

int ScriptCode::compile(TextStream *stream, World *world, Character *character, const char *endToken, int newType) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	char token[TextStream::kTokenBufferSize];
	int32 tokenResult = 0;

	if (!scriptEngine->commandsSorted) {
		qsort(scriptEngine->commandTable, scriptEngine->commandCount, sizeof(ScriptCommand *), ScriptCommand::compareByName);
		scriptEngine->commandsSorted = 1;
	}

	int32 startPosition = stream->tell();

	if (scriptEngine->compileId < ScriptEngine::kMaxCompileIds) {
		scriptEngine->compileIdTable[scriptEngine->compileId] = this;
	} else {
		warning("ScriptCode::compile(): more than %d scripts compiled", ScriptEngine::kMaxCompileIds);
	}

	compileId = scriptEngine->compileId++;
	setType(newType);

	while (true) {
		tokenResult = stream->getToken(token);
		if (scumm_stricmp(endToken, token) == 0 || tokenResult < 0) {
			break;
		}

		ScriptCommand key;
		ScriptCommand *keyPointer = &key;

		key.name = token;

		ScriptCommand **found = static_cast<ScriptCommand **>(bsearch(&keyPointer, scriptEngine->commandTable, scriptEngine->commandCount, sizeof(ScriptCommand *), ScriptCommand::compareByName));

		if (found && *found) {
			ScriptInstruction *instr = new ScriptInstruction();

			(*found)->compileArguments(stream, world, character, instr, this);
			appendInstruction(instr);
		}
	}

	if (g_engine->toolMode) {
		int32 endPosition = stream->tell();

		if (sourceText) {
			delete[] sourceText;
		}

		sourceText = new char[endPosition - startPosition + 2];
		stream->seek(startPosition);
		stream->read(sourceText, endPosition - startPosition);

		int32 tokenLength = 0;

		if (tokenResult >= 0) {
			tokenLength = strlen(endToken) + 1;
		}

		if (endPosition - startPosition - tokenLength >= 0) {
			sourceText[endPosition - startPosition - tokenLength] = 0;
		} else {
			warning("ScriptCode::compile(): end token is longer than the script text");
			sourceText[0] = 0;
		}

		stream->seek(endPosition);
	}

	scriptEngine->pendingScriptList.addEntry("script", this);
	return 1;
}

int ScriptCode::run() {
	if (!current) {
		current = first;
	}

	if (!current) {
		return 0;
	}

	ScriptInstruction *next;

	do {
		next = current->command->handler(this, current);
		if (next == current) {
			return 1;
		}

		current = next;
	} while (next);

	return 0;
}

ScriptCommand::ScriptCommand() : blockFlag(0), name(nullptr), signature(nullptr), extraText(nullptr), next(nullptr), handler(nullptr) {
}

ScriptCommand::ScriptCommand(const char *commandName, const char *commandSignature, ScriptHandler commandHandler, int flag, const char *help) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;

	name = commandName;
	signature = commandSignature;
	handler = commandHandler;
	extraText = help;
	blockFlag = flag;
	next = scriptEngine->commandListHead;
	scriptEngine->commandListHead = this;

	if (scriptEngine->commandCount < ScriptEngine::kMaxCommands) {
		scriptEngine->commandTable[scriptEngine->commandCount++] = this;
	} else {
		warning("ScriptCommand::ScriptCommand(): more than %d commands", ScriptEngine::kMaxCommands);
	}
}

int ScriptCommand::compareByName(const void *a, const void *b) {
	const ScriptCommand *const *first = static_cast<const ScriptCommand *const *>(a);
	const ScriptCommand *const *second = static_cast<const ScriptCommand *const *>(b);
	return scumm_stricmp((*first)->name, (*second)->name);
}

int ScriptCommand::compileArguments(TextStream *stream, World *world, Character *character, ScriptInstruction *instr, ScriptCode *script) {
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	DebugLog *debugLog = g_engine->debugLog;
	World *globalWorld = &g_engine->world;
	const char *letter = signature;
	int argIndex = 0;
	char source[kArgumentBufferSize];

	instr->command = this;
	instr->character = character;
	instr->world = world;
	instr->script = script;
	scriptEngine->compileStateA = 0;
	scriptEngine->compileStateB = 0;

	int32 previousLimit = stream->setTokenLimit(kArgumentTokenLimit);

	if (signature) {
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
					instr->args[argIndex].primary.pointer = copy;
				}

				break;

			case '.':
				if (argIndex < 2 || !world || !world->scene) {
					warning("ScriptCommand::compileArguments(): clone letter without a source, a name or a scene");
					break;
				}

				{
					char *sourceName = instr->args[argIndex - 2].getString();
					char *newName = instr->args[argIndex - 1].getString();
					const char *prefix = NamedNode::namePrefix(newName);
					Entity *original = world->scene->findEntity(sourceName);

					if (!world->scene->findEntity(newName)) {
						if (original) {
							instr->args[argIndex].primary.pointer = world->scene->createObject(original->dllObject, prefix, newName);

							if (!instr->args[argIndex].primary.pointer) {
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

				if (!character || !character->lastParsedAnimSet) {
					debugLog->logError("Cant find last animset for character %s", character ? character->name : "");
					warning("ScriptCommand::compileArguments(): no animation set for the animation '%s'", source);
					return 0;
				}

				{
					Entity *animEntity = character->lastParsedAnimSet->entity;
					if (!animEntity) {
						debugLog->logError("Cant assign %s animation, i dont find entity for animset %s", character->lastParsedAnimSet->name, "");
						warning("ScriptCommand::compileArguments(): animation set without entity");
						return 0;
					}

					instr->args[argIndex].primary.integer = animEntity->findAnimIndex(source);

					if (instr->args[argIndex].primary.integer < 0) {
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

					ScriptArray *array = static_cast<ScriptArray *>(globalWorld->arrays.find(source));
					if (!array) {
						array = new ScriptArray(source, valueCount);
						globalWorld->arrays.append(array, nullptr);
					}

					for (int32 i = 0; i < valueCount; ++i) {
						if (i < array->count) {
							array->elements[i].value = values[i];
						} else {
							warning("ScriptCommand::compileArguments(): array '%s' has only %d elements", array->name, array->count);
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

				instr->args[argIndex].primary.pointer = g_engine->audioManager->findSample(source, 0);

				if (!instr->args[argIndex].primary.pointer) {
					return debugLog->logError("non trovo il sample %s", source);
				}

				break;

			case 'Z':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				instr->args[argIndex].primary.pointer = globalWorld->arrays.find(source);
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
					instr->args[argIndex].primary.pointer = copy;
				}

				break;

			case 'b':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				instr->args[argIndex].primary.integer = scumm_stricmp(source, "true") == 0;
				break;

			case 'd':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				instr->args[argIndex].primary.integer = source[0];
				break;

			case 'f':
				{
					float number = 0.0f;

					stream->readFloat(&number, 0);
					instr->args[argIndex].primary.number = number;
				}

				break;

			case 'i':
				{
					int32 integer = 0;

					stream->readInt(&integer, 0);
					instr->args[argIndex].primary.integer = integer;
				}

				break;

			case 'k':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				{
					KeyInput *keyInput = g_engine->keyInput;
					int action = keyInput->findAction(source);
					if (action < 0) {
						instr->args[argIndex].primary.pointer = keyInput->keyState;
					} else {
						instr->args[argIndex].primary.pointer = &keyInput->keyState[keyInput->actions[action].scanCode];
					}
				}

				break;

			case 'l':
			case 's':
				tokenResult = stream->getToken(source);
				if (tokenResult < 0) {
					return debugLog->logError("Errore nel parsing %d", tokenResult);
				}

				ScriptCommand::registerSayText(instr, character ? character->name : nullptr, source);

				{
					char *copy = new char[strlen(source) + 2];

					Common::strlcpy(copy, source, strlen(source) + 2);
					instr->args[argIndex].primary.pointer = copy;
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

				instr->args[argIndex].primary.pointer = character->findObject(source);

				if (!instr->args[argIndex].primary.pointer) {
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
					ScriptVariable *variable = static_cast<ScriptVariable *>(globalWorld->variables.find(source));
					if (variable) {
						instr->args[argIndex].secondary.pointer = variable;
						instr->args[argIndex].primary.pointer = &scriptEngine->globalVariable2;
					} else {
						ScriptArray *firstArray = static_cast<ScriptArray *>(globalWorld->arrays.find(source));
						if (firstArray) {
							tokenResult = stream->getToken(source);
							if (tokenResult < 0) {
								return debugLog->logError("Errore nel parsing %d", tokenResult);
							}

							variable = static_cast<ScriptVariable *>(globalWorld->variables.find(source));
							if (variable) {
								instr->args[argIndex].secondary.pointer = firstArray->elements;
								instr->args[argIndex].primary.pointer = variable;
							} else {
								ScriptArray *secondArray = static_cast<ScriptArray *>(globalWorld->arrays.find(source));
								if (secondArray) {
									tokenResult = stream->getToken(source);
									if (tokenResult < 0) {
										return debugLog->logError("Errore nel parsing %d", tokenResult);
									}

									int elementIndex = atoi(source);
									if (elementIndex < 0 || elementIndex >= secondArray->count) {
										warning("ScriptCommand::compileArguments(): index %d outside array '%s'", elementIndex, secondArray->name);
										elementIndex = 0;
									}

									instr->args[argIndex].secondary.pointer = firstArray->elements;
									instr->args[argIndex].primary.pointer = &secondArray->elements[elementIndex];
								} else {
									int elementIndex = atoi(source);
									if (elementIndex < 0 || elementIndex >= firstArray->count) {
										warning("ScriptCommand::compileArguments(): index %d outside array '%s'", elementIndex, firstArray->name);
										elementIndex = 0;
									}

									instr->args[argIndex].secondary.pointer = &firstArray->elements[elementIndex];
									instr->args[argIndex].primary.pointer = &scriptEngine->globalVariable2;
								}
							}
						} else if (variableMustExist) {
							debugLog->showMessage("Can't FIND variable/array %s compiling command %s in a script", source, instr->command->name);
							instr->args[argIndex].secondary.pointer = &scriptEngine->globalVariable1;
							instr->args[argIndex].primary.pointer = &scriptEngine->globalVariable2;
						} else {
							instr->args[argIndex].secondary.number = (float)atof(source);
							instr->args[argIndex].primary.pointer = nullptr;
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
	ScriptEngine *scriptEngine = g_engine->scriptEngine;
	DebugLog *debugLog = g_engine->debugLog;
	World *globalWorld = &g_engine->world;
	const char *letter = signature;
	int argIndex = 0;
	Entity *entity = nullptr;
	char text[kResolveBufferSize];

	if (!signature) {
		return 1;
	}

	while (*letter) {
		switch (*letter) {
		case '$':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));

			if (!scriptEngine->lastResolvedAnimSet) {
				debugLog->logError("Cant find last animset for sensordef %s", text);
				warning("ScriptCommand::resolveArguments(): no animation set for the sensor definition '%s'", text);
				instr->args[argIndex].primary.pointer = nullptr;
				break;
			}

			instr->args[argIndex].primary.pointer = scriptEngine->lastResolvedAnimSet->sensorDefs.find(text);

			if (!instr->args[argIndex].primary.pointer) {
				debugLog->logError("Cant find sensordef %s in animset %s for character %s", text, scriptEngine->lastResolvedAnimSet->name, character ? character->name : "");
			}

			break;

		case '*':
			{
				if (argIndex < 1 || !character) {
					warning("ScriptCommand::resolveArguments(): animation set letter without a name or a character");
					scriptEngine->lastResolvedAnimSet = nullptr;
					break;
				}

				const char *animSetName = static_cast<const char *>(instr->args[argIndex - 1].primary.pointer);

				scriptEngine->lastResolvedAnimSet = static_cast<AnimSet *>(character->animSets.find(animSetName));

				if (!scriptEngine->lastResolvedAnimSet) {
					debugLog->logError("Cant find AnimSet %s in character %s", animSetName, character->name);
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

			instr->args[argIndex].primary.integer = entity->findAnimIndex(text);

			if (instr->args[argIndex].primary.integer < 0) {
				return debugLog->logError("non trovo la animazione %s per %s", text, entity->getName());
			}

			break;

		case 'c':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));

			if (scumm_stricmp(text, "MainChar") != 0) {
				instr->args[argIndex].primary.pointer = globalWorld->characters.find(text);
			} else {
				instr->args[argIndex].primary.pointer = globalWorld->mainCharacter;
			}

			break;

		case 'e':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));

			if (scumm_stricmp(text, "MainEntity") != 0) {
				entity = world->scene->findEntity(text);
				instr->args[argIndex].primary.pointer = entity;

				if (!instr->args[argIndex].primary.pointer) {
					if (!character) {
						warning("ScriptCommand::resolveArguments(): entity '%s' not found and no character", text);
						return 0;
					}

					instr->args[argIndex].primary.pointer = character->entity;
					entity = character->entity;
					debugLog->showMessage("Entity: %s not found", text);
				}
			} else {
				if (!globalWorld->mainCharacter) {
					warning("ScriptCommand::resolveArguments(): main entity without a main character");
					return 0;
				}

				entity = globalWorld->mainCharacter->entity;
				instr->args[argIndex].primary.pointer = entity;
			}

			break;

		case 'l':
			{
				ScriptInstruction *candidate = script->first;
				char *label = instr->args[argIndex].getString();
				bool found = false;

				while (candidate) {
					if (candidate->command->handler == ScriptCommands::cmdLabel && candidate->args[0].primary.pointer && strcmp(candidate->args[0].getString(), label) == 0) {
						delete[] label;
						instr->args[argIndex].primary.pointer = candidate;
						found = true;
						break;
					}

					candidate = candidate->next;
				}

				if (!found) {
					warning("ScriptCommand::resolveArguments(): label '%s' not found", label);
					delete[] label;
					instr->args[argIndex].primary.pointer = nullptr;
				}
			}

			break;

		case 'r':
			ScriptInstruction::takeStringArg(instr, argIndex, text, sizeof(text));
			instr->args[argIndex].primary.pointer = world->findRoom(text);

			if (!instr->args[argIndex].primary.pointer) {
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
	ScriptHandler handler = instr->command->handler;
	if (handler == ScriptCommands::cmdSay || handler == ScriptCommands::cmdSayn || handler == ScriptCommands::cmdCsay) {
		if (handler == ScriptCommands::cmdCsay) {
			characterName = instr->args[0].getString();
		}

		if (!g_engine->speechTracingOnlyCutScene) {
			g_engine->speech->registerText(characterName, text);
		}
	}
}

ScriptVariable::ScriptVariable() : value(0.0f) {
}

void ScriptVariable::set(const char *source, float newValue) {
	setName(source);
	value = newValue;
}

ScriptArray::ScriptArray(const char *source, int32 elementCount) {
	setName(source);
	elements = new ScriptVariable[elementCount];
	count = elementCount;
}

ScriptArray::~ScriptArray() {
	delete[] elements;
}

GenericArray::GenericArray(const char *source) : unk2C(0) {
	setName(source);
	memset(data, 0, sizeof(data));
}

ScriptEngine::ScriptEngine(ZeroComicoEngine *engineOwner) : engine(engineOwner), commandListHead(nullptr), commandCount(0), commandsSorted(0), compileId(0), scriptTextBuffer(nullptr), scriptTextBufferSize(0) {
	engineOwner->scriptEngine = this;

	for (int i = 0; i < kMaxCommands; ++i) {
		commandTable[i] = nullptr;
	}

	for (int i = 0; i < kMaxCompileIds; ++i) {
		compileIdTable[i] = nullptr;
	}

	for (int i = 0; i < kMaxThreads; ++i) {
		normalThreads[i] = nullptr;
		renderThreads[i] = nullptr;
		triggerThreads[i] = nullptr;
	}

	compileStateA = 0;
	compileStateB = 0;
	lastResolvedAnimSet = nullptr;
	memset(namePrefixBuffer, 0, sizeof(namePrefixBuffer));

	condition = 0;
	prevCondition = 0;
	conditionMode = 0;
	takeObjectFirst = nullptr;
	takeObjectSecond = nullptr;
	takeState = 0;
	chplaceCutStarted = 0;
	savedCameraMode = 0;
	portalsEnabledBeforeOff = 0;
	portalsEnabledReserved = 0;
	executReserved = 0;
	mapCursorOverlay = nullptr;
	mapCursorOriginOffsetX = -1.0f;
	mapCursorOriginOffsetY = -1.3f;
	fixedImageObject = nullptr;
	menuX = 0.0f;
	menuY = 0.0f;
	menuLineStep = 0.0f;
	menuTextColor = 0xFFFFFF;
	menuNormalColor = 0xFF00;
	menuSelectedColor = 0xFFFF00;
	memset(menuSlideEmptyText, 0, sizeof(menuSlideEmptyText));
	Common::strlcpy(emptySlotText, "Empty slot", sizeof(emptySlotText));
	snapshotOverlayLayer = nullptr;
	screenOverlayLayer = nullptr;
	slotTextureLayer = nullptr;
	noSaveOverlayLayer = nullptr;
	playCdFilmFrameDrawn = 0;

	registerCommands();
}

ScriptEngine::~ScriptEngine() {
	ScriptCommand *next;

	for (ScriptCommand *command = commandListHead; command; command = next) {
		next = command->next;
		delete command;
	}

	commandListHead = nullptr;
	commandCount = 0;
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

		engine->lucifer->setDataRoot(engine->gamePath);
		engine->lucifer->changeDirectory(engine->gamePath);

		if (engine->allInRoot) {
			Common::strlcpy(path, names[i], sizeof(path));
		} else {
			snprintf(path, sizeof(path), "%s/gameplay/%s", engine->mainplaceName, names[i]);
		}

		if (extension) {
			Common::strlcat(path, extension, sizeof(path));
		}

		if (!engine->world.parseUniversal(path, 0)) {
			engine->debugLog->fatalError("Error loading script file %s%s", names[i], extension);
		}

		loaded = 1;
		snprintf(label, sizeof(label), "loading %s", names[i]);

		double elapsed = (double)(g_system->getMillis() / 1000 - startSeconds);

		if (engine->timerLogEnabled) {
			engine->debugLog->logDebug("TIMER: \"%s\"  in  %6.0f seconds.\n", label, elapsed);
		}

		++engine->progressCounter;
	}

	return loaded;
}

int ScriptEngine::resolvePendingScripts(World *world) {
	NamedNode *next;

	for (NamedNode *node = pendingScriptList.first; node; node = node->next) {
		ScriptCode *script = static_cast<ScriptCode *>(node->payload);
		for (ScriptInstruction *instr = script->first; instr; instr = instr->next) {
			instr->command->resolveArguments(world, instr->character, instr, script);
		}
	}

	for (NamedNode *node = pendingScriptList.first; node; node = next) {
		next = node->next;
		delete node;
	}

	pendingScriptList.clear();
	return 1;
}

ScriptInstruction *ScriptEngine::forkThread(ScriptInstruction *instr, ScriptInstruction **threads, ScriptInstruction *endInstr) {
	if (!endInstr) {
		engine->debugLog->showMessage("Error Executing ge_Script Code: Thread don't close");
		return instr->next;
	}

	if (!threads[0]) {
		for (int i = 0; i < kMaxThreads; ++i) {
			threads[i] = nullptr;
		}
	}

	int slot;

	for (slot = 0; slot < kMaxThreads; ++slot) {
		if (!threads[slot]) {
			threads[slot] = instr->next;
			break;
		}
	}

	if (slot == kMaxThreads) {
		engine->debugLog->showMessage("Error Executing ge_Script Code: No Thread Slot Available MAX is %d", kMaxThreads);
		return instr->next;
	}

	return endInstr->next;
}

int ScriptEngine::runThreads(ScriptInstruction **threads) {
	for (int i = 0; i < kMaxThreads; ++i) {
		ScriptInstruction *instr = threads[i];
		if (instr) {
			ScriptCode *script = instr->script;
			ScriptInstruction *saved = script->current;

			script->current = instr;
			script->run();
			threads[i] = script->current;
			script->current = saved;
		}
	}

	return kMaxThreads;
}

int ScriptEngine::runRenderThreads() {
	return runThreads(renderThreads);
}

int ScriptEngine::runNormalThreads() {
	return runThreads(normalThreads);
}

int ScriptEngine::runTriggerThreads() {
	return runThreads(triggerThreads);
}

} // End of namespace ZeroComico
