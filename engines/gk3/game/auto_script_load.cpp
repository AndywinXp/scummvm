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

#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/game/anim_node.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/choose_walk_node.h"
#include "gk3/game/clear_mood_node.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/dlg_node.h"
#include "gk3/game/expression_node.h"
#include "gk3/game/glance_node.h"
#include "gk3/game/goto_node.h"
#include "gk3/game/hdr_node.h"
#include "gk3/game/if_node.h"
#include "gk3/game/label_node.h"
#include "gk3/game/list_node.h"
#include "gk3/game/location_node.h"
#include "gk3/game/look_at_node.h"
#include "gk3/game/loop_node.h"
#include "gk3/game/math_node.h"
#include "gk3/game/new_idle_node.h"
#include "gk3/game/one_of_node.h"
#include "gk3/game/reset_ipos_node.h"
#include "gk3/game/set_mood_node.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/stop_look_at_node.h"
#include "gk3/game/turn_head_node.h"
#include "gk3/game/wait_node.h"
#include "gk3/game/walk_to_node.h"
#include "gk3/interface/app.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const char *const kDelimiters = " ,\t";

int AutoScript::findRegisterSlot(const char *table, char letter) {
	int slot = 0;
	while (slot < kRegisterCount) {
		char entry = table[slot];
		if (letter == entry)
			break;

		if (!entry)
			break;

		slot++;
	}

	return slot;
}

ScrNode *AutoScript::appendNode(ScrNode *node) {
	node->_next = _hdr;
	_hdr->_prev->_next = node;
	_hdr->_prev = node;
	return node;
}

ListNode *AutoScript::addLabelListEntry(ScrNode *node) {
	ListNode *entry = new ListNode(node);

	entry->_next = _labelList;
	_labelList = entry;
	return entry;
}

ScrNode *AutoScript::addAnimNode(const char *animName, bool canMove, int chance, int reg) {
	return appendNode(new AnimNode(animName, chance, canMove, reg));
}

ScrNode *AutoScript::addChooseWalkNode(const Common::Array<Common::String> *names) {
	return appendNode(new ChooseWalkNode(*names));
}

ScrNode *AutoScript::addClearMoodNode() {
	return appendNode(new ClearMoodNode());
}

ScrNode *AutoScript::addDlgNode(const char *name) {
	return appendNode(new DlgNode(name));
}

ScrNode *AutoScript::addExpressionNode(const char *name) {
	return appendNode(new ExpressionNode(name));
}

ScrNode *AutoScript::addSplitGlanceNode(const int *left, const int *right, int durationMs) {
	Point leftPoint(left[0], left[1]);
	Point rightPoint(right[0], right[1]);
	return appendNode(new GlanceNode(&leftPoint, &rightPoint, durationMs));
}

ScrNode *AutoScript::addGlanceNode(int x, int y, int durationMs) {
	return appendNode(new GlanceNode(x, y, durationMs));
}

ScrNode *AutoScript::addGotoNode(const char *label) {
	return appendNode(new GotoNode(label));
}

ScrNode *AutoScript::addIfNode(int reg, int comparison, int value, const char *label) {
	return appendNode(new IfNode(reg, comparison, value, label));
}

ListNode *AutoScript::addLabelNode(const char *label) {
	LabelNode *node = new LabelNode(label);

	appendNode(node);
	return addLabelListEntry(node);
}

ScrNode *AutoScript::addLocationNode(int location) {
	return appendNode(new LocationNode(location));
}

ScrNode *AutoScript::addLookAtNode(const char *noun, const char *lookSpec, const char *duration) {
	return appendNode(new LookAtNode(noun, lookSpec, (float)atof(duration)));
}

ScrNode *AutoScript::addLoopNode() {
	return appendNode(new LoopNode());
}

ScrNode *AutoScript::addMathNode(int reg, int op, int value) {
	return appendNode(new MathNode(reg, op, value));
}

ScrNode *AutoScript::addNewIdleNode(const char *script) {
	return appendNode(new NewIdleNode(script));
}

ScrNode *AutoScript::addOneOfAnimNode(const char *animName, bool canMove, int chance, int reg) {
	ScrNode *last = _hdr->_prev;
	if (last->_nodeType != kScrNodeOneOf) {
		last = new OneOfNode();
		appendNode(last);
	}

	OneOfNode *oneOf = static_cast<OneOfNode *>(last);
	AnimNode *anim = new AnimNode(animName, chance, canMove, reg);

	oneOf->_numNodes++;

	if (oneOf->_nodeList)
		oneOf->_nodeList->_prev = anim;

	anim->_prev = nullptr;
	anim->_next = oneOf->_nodeList;
	oneOf->_nodeList = anim;
	return anim;
}

ScrNode *AutoScript::addResetIPosNode(const char *position) {
	if (Common::isAlpha(*position))
		return appendNode(new ResetIPOSNode(position));

	return nullptr;
}

ScrNode *AutoScript::addSetMoodNode(const char *mood) {
	return appendNode(new SetMoodNode(mood));
}

ScrNode *AutoScript::addStopLookAtNode() {
	return appendNode(new StopLookAtNode());
}

ScrNode *AutoScript::addTurnHeadNode(int x, int y, int durationMs) {
	return appendNode(new TurnHeadNode(x, y, durationMs));
}

ScrNode *AutoScript::addWaitNode(int timerMin, int timerMax, int randFreq) {
	return appendNode(new WaitNode(timerMin, timerMax, randFreq, true));
}

ScrNode *AutoScript::addWalkToNode(const char *spec, const char *scriptName, int line) {
	if (!Common::isAlpha(*spec)) {
		float x = (float)atof(spec);
		char *token = g_engine->splitTokens(nullptr, kDelimiters);
		if (!token) {
			reportParseError(6, scriptName, line);
			return nullptr;
		}

		float y = (float)atof(token);

		token = g_engine->splitTokens(nullptr, kDelimiters);
		if (!token) {
			reportParseError(6, scriptName, line);
			return nullptr;
		}

		float z = (float)atof(token);
		return appendNode(new WalkToNode(x, y, z));
	}

	return appendNode(new WalkToNode(spec));
}

ScrNode *AutoScript::findLabelNode(const char *label) {
	ScrNode *node = _hdr->_next;
	if (node == _hdr)
		return nullptr;

	while (true) {
		if (node->_nodeType == kScrNodeLabel) {
			ListNode *entry = _labelList;
			if (entry) {
				ScrNode *found = nullptr;
				bool match = false;
				while (!match) {
					found = entry->_node;
					match = Gk3Engine::stringsEqualIgnoreCase(static_cast<LabelNode *>(found)->_label.c_str(), label);
					entry = static_cast<ListNode *>(entry->_next);
					if (!entry) {
						if (match)
							return found;

						break;
					}
				}

				if (match)
					return found;
			}
		}

		node = node->_next;
		if (node == _hdr)
			return nullptr;
	}
}

void AutoScript::resolveLabels(const char *scriptName) {
	ScrNode *node = _hdr->_next;
	while (node != _hdr) {
		if (node->_nodeType == kScrNodeGoto || node->_nodeType == kScrNodeIf) {
			const Common::String &name = (node->_nodeType == kScrNodeGoto) ? static_cast<GotoNode *>(node)->_label : static_cast<IfNode *>(node)->_label;
			ListNode *entry = _labelList;
			ScrNode *found = nullptr;
			bool match = false;
			while (entry && !match) {
				found = entry->_node;
				match = Gk3Engine::stringsEqualIgnoreCase(static_cast<LabelNode *>(found)->_label.c_str(), name.c_str());
				entry = static_cast<ListNode *>(entry->_next);
			}

			if (match) {
				if (node->_nodeType == kScrNodeGoto)
					static_cast<GotoNode *>(node)->_target = found;
				else
					static_cast<IfNode *>(node)->_target = found;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: label not found - %s", scriptName, name.c_str());
			}
		}

		node = node->_next;
	}
}

void AutoScript::reportParseError(int code, const char *scriptName, int line) {
	const char *text = "<Unknown error>";

	_readError = true;

	switch (code) {
	case 0:
		text = "unknown operator";
		break;

	case 1:
		text = "ran out of registers";
		break;

	case 2:
		text = "no anim specified";
		break;

	case 3:
		text = "no comparison value";
		break;

	case 4:
		text = "no label given";
		break;

	case 5:
		text = "no register specified";
		break;

	case 6:
		text = "USE missing IPOS or CLEANUP";
		break;

	case 7:
		text = "WALKTO missing position information";
		break;

	case 8:
		text = "CHOOSEWALK missing (, ), or position information";
		break;

	case 9:
		text = "CHOOSEWALK requires at least three positions";
		break;

	case 10:
		text = "LOOKAT requires a noun or g3Point";
		break;

	case 11:
		text = "LOOKAT spec should not use B (body) or A (all) in a Gas";
		break;

	case 12:
		text = "SETMOOD requires a mood to set to";
		break;

	case 13:
		text = "EXPRESSION requires an expression to set to";
		break;

	case 14:
		text = "GLANCE requires X, Y, duration or left:x,y right:x,y Duration";
		break;

	case 15:
		text = "TURNHEAD requires percentages for X and Y";
		break;

	case 16:
		text = "cannot convert string to internal type";
		break;

	case 17:
		text = "unrecognized command";
		break;

	default:
		break;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Script %s: %s, line %d", text, scriptName, line);
}

bool AutoScript::loadScript(const char *fileName, bool isProp) {
	Common::Array<Common::String> allowed;
	char registers[kRegisterCount];
	char text[600];
	char lookSpec[3] = { 'E', 0, 0 };
	char duration[3] = { '2', 0, 0 };
	float distance = 0.0f;
	int value = 0;
	int comparison = 1;
	int32 line = 0;
	Common::String label;

	_fileName = fileName;
	_readError = false;

	for (int i = 0; i < kRegisterCount; i++)
		registers[i] = 0;

	if (isProp) {
		allowed.push_back("ANIM");
		allowed.push_back("ONEOF");
		allowed.push_back("WAIT");
		allowed.push_back("WHENNEAR");
		allowed.push_back("WHENNOLONGERNEAR");
		allowed.push_back("LOOP");
		allowed.push_back("IF");
		allowed.push_back("GOTO");
		allowed.push_back("LABEL");
		allowed.push_back("SET");
		allowed.push_back("INC");
		allowed.push_back("DEC");
		allowed.push_back("//");
	}

	FileMgr *fileMgr = g_engine->getFileMgr();
	int handleStorage = 0;
	int fileHandle = *fileMgr->open(&handleStorage, fileName, 1);
	if (!fileHandle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Attempted to load an invalid fidget file: %s", fileName);

		return false;
	}

	GFileStream stream(fileHandle);
	bool failed = false;

	while (!_readError) {
		if (!Gk3Engine::readConfigLine(&stream, text, 600, &line))
			break;

		for (char *letter = text; *letter; letter++)
			*letter = toupper(*letter);

		char *token = g_engine->splitTokens(text, kDelimiters);
		if (!token) {
			warning("AutoScript::loadScript(): the line %d of %s has no command", line, fileName);
			continue;
		}

		if (isProp) {
			bool permitted = false;
			for (uint32 i = 0; i < allowed.size() && !permitted; i++)
				permitted = Gk3Engine::stringsEqualIgnoreCase(allowed[i].c_str(), token);

			if (!permitted) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: used invalid language statement for a prop, line %d", fileName, line);

				_readError = true;
				break;
			}
		}

		if (!scumm_strnicmp(token, "ANIM", 4)) {
			char *animName = g_engine->splitTokens(nullptr, kDelimiters);
			bool canMove = false;
			int chance = 100;
			int reg = -1;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				if (*next == 'T')
					canMove = true;

				next = g_engine->splitTokens(nullptr, kDelimiters);
				if (next) {
					if (Common::isAlpha(*next)) {
						canMove = *next == 'T';

						if (Gk3Engine::isDeveloperMode())
							warning("Script %s old GAS ANIM, line %d. Only one True or False needed, can it move?", fileName, line);

						next = g_engine->splitTokens(nullptr, kDelimiters);
					}

					if (next) {
						chance = atoi(next);
						next = g_engine->splitTokens(nullptr, kDelimiters);
						if (next) {
							char letter = toupper(*next);

							*next = letter;
							reg = findRegisterSlot(registers, letter);
							if (reg >= kRegisterCount) {
								if (Gk3Engine::isDeveloperMode())
									warning("Script %s: ran out of registers, line %d", fileName, line);

								_readError = true;
							} else {
								registers[reg] = letter;
							}
						}
					}
				}
			}

			if (!animName) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no anim specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addAnimNode(animName, canMove, chance, reg);
		} else if (!scumm_strnicmp(token, "WAIT", 4)) {
			int timerMin = 1;
			int timerMax = 0;
			int randFreq = 100;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				timerMin = atoi(next);

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				timerMax = atoi(next);

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				randFreq = atoi(next);

			addWaitNode(timerMin, timerMax, randFreq);
		} else if (!scumm_strnicmp(token, "ONEOF", 5)) {
			char *animName = g_engine->splitTokens(nullptr, kDelimiters);
			bool canMove = false;
			int chance = 100;
			int reg = -1;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				if (*next == 'T')
					canMove = true;

				next = g_engine->splitTokens(nullptr, kDelimiters);
				if (next) {
					if (Common::isAlpha(*next)) {
						canMove = *next == 'T';

						if (Gk3Engine::isDeveloperMode())
							warning("Script %s uses old form of GAS file's ONEOF, line %d", fileName, line);

						next = g_engine->splitTokens(nullptr, kDelimiters);
					}

					if (next) {
						chance = atoi(next);
						next = g_engine->splitTokens(nullptr, kDelimiters);
						if (next) {
							char letter = toupper(*next);

							*next = letter;
							reg = findRegisterSlot(registers, letter);
							if (reg >= kRegisterCount) {
								if (Gk3Engine::isDeveloperMode())
									warning("Script %s: ran out of registers, line %d", fileName, line);

								_readError = true;
							} else {
								registers[reg] = letter;
							}
						}
					}
				}
			}

			if (!animName) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no anim specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addOneOfAnimNode(animName, canMove, chance, reg);
		} else if (!scumm_strnicmp(token, "LOOP", 4)) {
			addLoopNode();
		} else if (!scumm_strnicmp(token, "IF", 2)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			char letter = toupper(*next);

			*next = letter;

			int reg = findRegisterSlot(registers, letter);
			if (reg >= kRegisterCount) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);

				_readError = true;
				continue;
			}

			registers[reg] = letter;

			char *operatorToken = g_engine->splitTokens(nullptr, kDelimiters);
			if (!operatorToken) {
				warning("AutoScript::loadScript(): the IF of %s on line %d has no operator", fileName, line);
				_readError = true;
				break;
			}

			if (*operatorToken == '<') {
				comparison = 2;
			} else if (*operatorToken == '=') {
				comparison = 1;
			} else if (*operatorToken == '>') {
				comparison = 0;
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: unknown operator %s, line %d", fileName, operatorToken, line);

				_readError = true;
			}

			if (_readError)
				break;

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				value = atoi(next);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no comparison value, line %d", fileName, line);

				_readError = true;
			}

			next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no label given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addIfNode(reg, comparison, value, next);
		} else if (!scumm_strnicmp(token, "GOTO", 4)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no label given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addGotoNode(next);
		} else if (!scumm_strnicmp(token, "LABEL", 5)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no label given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addLabelNode(next);
		} else if (!scumm_strnicmp(token, "SET", 3) && scumm_strnicmp(token, "SETMOOD", 7) && scumm_strnicmp(token, "SETDLGCAMS", 10)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				char letter = toupper(*next);

				*next = letter;

				int reg = findRegisterSlot(registers, letter);
				if (reg < kRegisterCount) {
					registers[reg] = letter;
					next = g_engine->splitTokens(nullptr, kDelimiters);
					if (next)
						value = atoi(next);
					else
						value = 0;

					addMathNode(reg, kScrNodeSet, value);
					continue;
				}

				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);
			} else {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);
			}

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "INC", 3)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			char letter = toupper(*next);

			*next = letter;

			int reg = findRegisterSlot(registers, letter);
			if (reg >= kRegisterCount) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addMathNode(reg, kScrNodeInc, 0);
		} else if (!scumm_strnicmp(token, "DEC", 3)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no register specified, line %d", fileName, line);

				_readError = true;
				continue;
			}

			char letter = toupper(*next);

			*next = letter;

			int reg = findRegisterSlot(registers, letter);
			if (reg >= kRegisterCount) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: ran out of registers, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addMathNode(reg, kScrNodeDec, 0);
		} else if (!scumm_strnicmp(token, "//", 2)) {
		} else if (!scumm_strnicmp(token, "RESETIPOS", 9)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no position label given for RESETIPOS, line %d", fileName, line);

				_readError = true;
				continue;
			}

			if (!Common::isAlpha(*next)) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: g3 points (numbers) do not work with RESETIPOS, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addResetIPosNode(next);
		} else if (!scumm_strnicmp(token, "SETDLGCAMS", 10)) {
			if (g_engine->hasCurrentConversation()) {
				ConversationMgr *conversations = g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr();

				conversations->clearDialogueCameras();

				for (int i = 0; i < 6; i++) {
					char *next = g_engine->splitTokens(nullptr, kDelimiters);
					if (!next)
						break;

					conversations->addDialogueCamera(next);
				}
			}
		} else if (!scumm_strnicmp(token, "CLEARDLGCAMS", 12)) {
			if (g_engine->hasCurrentConversation())
				g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr()->clearDialogueCameras();
		} else if (!scumm_strnicmp(token, "WALKTO", 6)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				_isComplex = true;
				addWalkToNode(next, fileName, line);
			} else {
				reportParseError(7, fileName, line);
			}
		} else if (!scumm_strnicmp(token, "LOOKAT", 6)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun) {
				reportParseError(10, fileName, line);
				failed = true;
				break;
			}

			char *spec = g_engine->splitTokens(nullptr, kDelimiters);
			if (spec) {
				if (strstr(spec, "AB"))
					reportParseError(11, fileName, line);

				char *durationToken = g_engine->splitTokens(nullptr, kDelimiters);
				if (!durationToken)
					durationToken = duration;

				addLookAtNode(noun, spec, durationToken);
			} else {
				addLookAtNode(noun, lookSpec, duration);
			}
		} else if (!scumm_strnicmp(token, "TURNHEAD", 8)) {
			char *x = g_engine->splitTokens(nullptr, kDelimiters);
			char *y = g_engine->splitTokens(nullptr, kDelimiters);
			char *durationToken = g_engine->splitTokens(nullptr, kDelimiters);

			if (!x || !y) {
				reportParseError(15, fileName, line);
				failed = true;
				break;
			}

			int turnX = atoi(x);
			int turnY = atoi(y);

			if (durationToken)
				addTurnHeadNode(turnX, turnY, atoi(durationToken));
			else
				addTurnHeadNode(turnX, turnY, 1000);
		} else if (!scumm_strnicmp(token, "STOPLOOKAT", 10)) {
			addStopLookAtNode();
		} else if (!scumm_strnicmp(token, "SETMOOD", 7)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				addSetMoodNode(next);
			else
				reportParseError(12, fileName, line);
		} else if (!scumm_strnicmp(token, "CLEARMOOD", 9)) {
			addClearMoodNode();
		} else if (!scumm_strnicmp(token, "EXPRESSION", 13)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next)
				addExpressionNode(next);
			else
				reportParseError(13, fileName, line);
		} else if (!scumm_strnicmp(token, "GLANCE", 6)) {
			char *first = g_engine->splitTokens(nullptr, kDelimiters);
			char *second = g_engine->splitTokens(nullptr, kDelimiters);
			char *third = g_engine->splitTokens(nullptr, kDelimiters);
			if (!first || !second || !third) {
				reportParseError(14, fileName, line);
				failed = true;
				break;
			}

			int leftX = atoi(first);
			int leftY = atoi(second);
			int rightX = atoi(third);
			int rightY = 0;
			char *fourth = g_engine->splitTokens(nullptr, kDelimiters);
			if (fourth)
				rightY = atoi(fourth);
			else
				addGlanceNode(leftX, leftY, rightX);

			if (fourth) {
				char *fifth = g_engine->splitTokens(nullptr, kDelimiters);
				if (fifth) {
					int leftPoint[2] = { leftX, leftY };
					int rightPoint[2] = { rightX, rightY };

					addSplitGlanceNode(leftPoint, rightPoint, atoi(fifth));
				} else {
					reportParseError(14, fileName, line);
				}
			}
		} else if (!scumm_strnicmp(token, "NEWIDLE", 7)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (next) {
				if (!strstr(next, ".GAS"))
					Common::strlcat(next, ".GAS", text + sizeof(text) - next);

				addNewIdleNode(next);
				continue;
			}

			if (Gk3Engine::isDeveloperMode())
				warning("Script %s: no new script given, line %d", fileName, line);

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "DLG", 3)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no new script given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addDlgNode(next);
		} else if (!scumm_strnicmp(token, "LOCATION", 11)) {
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			int location;

			if (!next) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: no location given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			if (!Gk3Engine::parseLocationCode(next, &location)) {
				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: bad location given, line %d", fileName, line);

				_readError = true;
				continue;
			}

			addLocationNode(location);
		} else if (!scumm_strnicmp(token, "WHENNEAR", 8)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			char *range = g_engine->splitTokens(nullptr, kDelimiters);
			char *target = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun || !range || !target) {
				reportParseError(6, fileName, line);
				failed = true;
				break;
			}

			_checkNear = true;
			distance = (float)atof(range);
			label = target;
			_nearMap[Common::String(noun)] = Common::Pair<float, Common::String>(distance, label);

			char *second = g_engine->splitTokens(nullptr, kDelimiters);
			if (second) {
				_nearNounTwo = Gk3Engine::parseNoun(second);
				continue;
			}

			if (!isProp)
				continue;

			if (Gk3Engine::isDeveloperMode())
				warning("Script %s: WhenNear used for a prop w/o second noun, line %d", fileName, line);

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "WHENNOLONGERNEAR", 16)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			char *range = g_engine->splitTokens(nullptr, kDelimiters);
			char *target = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun || !range || !target) {
				reportParseError(6, fileName, line);
				failed = true;
				break;
			}

			_checkNotNear = true;
			distance = (float)atof(range);
			label = target;
			_notNearMap[Common::String(noun)] = Common::Pair<float, Common::String>(distance, label);

			char *second = g_engine->splitTokens(nullptr, kDelimiters);
			if (second) {
				_notNearNounTwo = Gk3Engine::parseNoun(second);
				continue;
			}

			if (!isProp)
				continue;

			if (Gk3Engine::isDeveloperMode())
				warning("Script %s: WhenNoLongerNear used for a prop w/o second noun, line %d", fileName, line);

			_readError = true;
			continue;
		} else if (!scumm_strnicmp(token, "WHENINVIEW", 10)) {
			char *noun = g_engine->splitTokens(nullptr, kDelimiters);
			char *range = g_engine->splitTokens(nullptr, kDelimiters);
			char *target = g_engine->splitTokens(nullptr, kDelimiters);
			if (!noun || !range || !target) {
				reportParseError(6, fileName, line);
				failed = true;
				break;
			}

			_checkView = true;
			distance = (float)atof(range);
			label = target;
			_viewMap[Common::String(noun)] = Common::Pair<float, Common::String>(distance, label);

			char *fourth = g_engine->splitTokens(nullptr, kDelimiters);
			if (fourth)
				_viewDistance = (float)atof(fourth);
		} else if (!scumm_strnicmp(token, "CHOOSEWALK", 10)) {
			char *open = g_engine->splitTokens(nullptr, kDelimiters);
			if (!open || *open != '(') {
				reportParseError(8, fileName, line);
				failed = true;
				break;
			}

			Common::Array<Common::String> positions;
			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				warning("AutoScript::loadScript(): the CHOOSEWALK of %s on line %d has no positions", fileName, line);
				reportParseError(8, fileName, line);
				failed = true;
				break;
			}

			bool broken = false;

			while (*next != ')') {
				positions.push_back(next);
				next = g_engine->splitTokens(nullptr, kDelimiters);
				if (!next) {
					reportParseError(8, fileName, line);
					broken = true;
					break;
				}
			}

			if (broken) {
				failed = true;
				break;
			}

			if (positions.size() < 3)
				reportParseError(9, fileName, line);

			addChooseWalkNode(&positions);
		} else {
			if (scumm_strnicmp(token, "USE", 3) && scumm_strnicmp(token, "USETALK", 7)) {
				_readError = strlen(token) != 0;
				if (!_readError)
					continue;

				if (Gk3Engine::isDeveloperMode())
					warning("Script %s: unrecognized command '%s' on line %d", fileName, token, line);

				continue;
			}

			bool useAlt = scumm_strnicmp(token, "USETALK", 7) == 0;
			CleanupState *state = useAlt ? &_altCleanup : &_cleanup;

			if (useAlt)
				_altCleanupExists = true;

			char *next = g_engine->splitTokens(nullptr, kDelimiters);
			if (!next) {
				reportParseError(6, fileName, line);
				continue;
			}

			_isComplex = true;

			if (!scumm_strnicmp(next, "CLEARMOOD", 9))
				state->_clearMood = true;

			if (!scumm_strnicmp(next, "IPOS", 4)) {
				char *position = g_engine->splitTokens(nullptr, kDelimiters);
				if (!position) {
					reportParseError(6, fileName, line);
					failed = true;
					break;
				}

				if (Common::isAlpha(*position)) {
					state->_interruptPosName = position;
					state->_endAtIPos = true;
					state->_iPosExists = true;
				} else {
					state->_interruptPos.x = (float)atof(position);

					char *second = g_engine->splitTokens(nullptr, kDelimiters);
					if (!second) {
						reportParseError(6, fileName, line);
						failed = true;
						break;
					}

					state->_interruptPos.y = (float)atof(second);

					char *third = g_engine->splitTokens(nullptr, kDelimiters);
					if (!third) {
						reportParseError(6, fileName, line);
						failed = true;
						break;
					}

					state->_endAtIPos = true;
					state->_iPosExists = true;
					state->_interruptPos.z = (float)atof(third);
				}

				char *endAnim = g_engine->splitTokens(nullptr, kDelimiters);
				if (endAnim)
					state->_endAnim = g_engine->loadAnimHandle(endAnim, -1, 0);
			} else if (!scumm_strnicmp(next, "CLEANUP", 7)) {
				char *from = g_engine->splitTokens(nullptr, kDelimiters);
				char *to = g_engine->splitTokens(nullptr, kDelimiters);
				if (!from || !to) {
					reportParseError(6, fileName, line);
					failed = true;
					break;
				}

				state->_animMap[Common::String(from)] = to;
			} else {
				if (!scumm_strnicmp(next, "SETFLAG", 7)) {
					char *flagName = g_engine->splitTokens(nullptr, kDelimiters);
					int flag;

					if (!flagName) {
						warning("AutoScript::loadScript(): the SETFLAG of %s on line %d has no flag", fileName, line);
						continue;
					}

					if (Gk3Engine::findFlagByName(flagName, &flag))
						state->_setFlag = flag;

					continue;
				}

				if (!scumm_strnicmp(next, "CLEARFLAG", 9)) {
					char *flagName = g_engine->splitTokens(nullptr, kDelimiters);
					int flag;

					if (!flagName) {
						warning("AutoScript::loadScript(): the CLEARFLAG of %s on line %d has no flag", fileName, line);
						continue;
					}

					if (Gk3Engine::findFlagByName(flagName, &flag))
						state->_clearFlag = flag;

					continue;
				}

				if (scumm_strnicmp(next, "NEWIDLE", 7)) {
					reportParseError(6, fileName, line);
					continue;
				}

				char *script = g_engine->splitTokens(nullptr, kDelimiters);
				if (!script) {
					reportParseError(6, fileName, line);
					failed = true;
					break;
				}

				if (!strstr(script, ".GAS"))
					Common::strlcat(script, ".GAS", text + sizeof(text) - script);

				state->_newIdle = script;
			}
		}
	}

	if (failed) {
		fileMgr->close(fileHandle);
		return false;
	}

	resolveLabels(fileName);
	fileMgr->close(fileHandle);
	return !_readError;
}

} // End of namespace Gk3
