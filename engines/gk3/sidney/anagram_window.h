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

#ifndef GK3_SIDNEY_ANAGRAM_WINDOW_H
#define GK3_SIDNEY_ANAGRAM_WINDOW_H

#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/timer.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_button.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_text_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyFile;
class SidneyListBox;
class SidneyMapScreen;
class SidneyMgr;

class AnagramWindow : public ParentControl, public GNotifyTarget {
public:
	AnagramWindow();
	explicit AnagramWindow(int dynamicCtor);
	~AnagramWindow() override;

	void onNotifyTarget(int code) override;

	void setup();
	void beginWordReveal();
	void addNextWord();
	void endWordReveal();
	void startScramble();
	void scrambleCharacter(int charIndex);
	void scrambleFinalCharacter(int charIndex);
	void pickWord(const Common::String &text);
	void eraseLastWord();
	bool hasSolutionWords();
	bool areAllCharactersUsed();
	bool isDeadEnd();
	void startFinalScramble();
	void scheduleNoMatchMessage();
	void settleFinalCharacter();
	void consumeWordLetters();
	void restoreWordLetters();
	void removeSelectWord(const Common::String &text);
	void setParent(SidneyMapScreen *mapScreen);
	void setSidneyMgr(SidneyMgr *sidneyMgr);
	void setConfigFile(ConfigFile *file);

	static Common::String stripTranslation(const Common::String &text);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(AnagramWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static AnagramWindow *createInstance();
	static ClassInfo *initClassInfo();

private:
	Common::String _parseString;
	int32 _numCharacters;
	int32 _totalNumCharacters;
	int _curAddWord;
	bool _scramble;
	Common::String _builtString;
	int _curSelectWord;
	Common::String _words[10];
	Common::String _translation[10];
	Common::String _selectWords[161];
	bool _selectWordsStatus[161];
	int32 _finalPosns[4];
	int _curFinalChar;
	bool _finalScramble[4];
	bool _solutionInProgress;
	bool _withSUM;
	int32 _numSelect;
	SidneyControl _titleBar;
	SidneyListBox *_selectArea;
	SidneyControl _selectPanel;
	SidneyControl _phrasePanel;
	SidneyControl _bottomPanel;
	SidneyTextControl _selectLabel;
	SidneyTextControl _phraseLabel;
	SidneyButton _eraseButton;
	SidneyButton _exitButton;
	TextControl _titleText;
	TextControl _parsingText;
	StdDeque<TextControl *> _characters;
	bool _charsStatus[21];
	StdDeque<SpriteControl *> _lines;
	StdDeque<TextControl *> _instructions;
	StdDeque<TextControl *> _selectedWords;
	TextControl _builtStringText;
	int _anagramCode;
	Timer _timer;
	StdDeque<Timer *> _charTimer;
	SidneyFile *_file;
	SidneyMapScreen *_parent;
	SidneyMgr *_sidneyMgr;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_ANAGRAM_WINDOW_H
