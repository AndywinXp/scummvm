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

#ifndef GK3_INTERFACE_TEXT_CONTROLS_H
#define GK3_INTERFACE_TEXT_CONTROLS_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/graphics/surface_processors.h"
#include "gk3/interface/control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Font;
class Persist;
class Timer;

class Caption : public Control, public GNotifyTarget {
public:
	enum {
		kMaxLines = 20
	};

	Caption(const Point *lowerLeft, int width, const char *text, Font *font);
	explicit Caption(int dynamicCtor);
	~Caption() override;

	void draw(int surface, const RectList *clip) override;
	void onNotifyTarget(int code) override;

	void layoutText();
	void setLowerLeft(const Point *lowerLeft);
	void startTimer(int duration, int useTime);

	uint32 getCaptionHandle() const { return _handle; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Caption *object, Persist *persist, int version);
	static void serializeStatics(Persist *persist);
	static Caption *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	uint32 _handle;
	Common::String _text;
	Font *_font;
	int32 _numLines;
	int32 _breakOffsets[kMaxLines];
	int32 _xOffsets[kMaxLines];
	int32 _yOffset;
	int32 _width;
	Point _lowerLeft;
	Timer *_timer;
};

class CaptionMgr : public ParentControl {
public:
	enum {
		kFontColorCount = 44,
		kMaxCaptions = 3
	};

	CaptionMgr();
	explicit CaptionMgr(int dynamicCtor);
	~CaptionMgr() override;

	static Font *getOrLoadColorFont(Font *cached, const char *colorName);
	Font *getFontByColor(const char *colorName);
	Common::String getFontColorName(const char *speaker);
	void updateBackground();
	void preloadSpeakerFont(int noun);
	int addCaption(const char *text, int noun);
	int addCaption(const char *text, const char *colorName);
	void refreshCaptionsOption(bool force);
	void removeCaption(int handle);
	void removeAllCaptions();
	void startCaptionTimer(int handle, int duration, int useTime);
	bool isCaptionsEnabled() const { return _captionsEnabled; }
	void setCaptionsEnabled(bool enabled) { _captionsEnabled = enabled; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CaptionMgr *object, Persist *persist, int version);
	static CaptionMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	static char colorNameChar(const char *colorName, int index);
	bool persistCaptions(Persist *persist, const char *name, int32 kind);

	Font *_colorFonts[kFontColorCount];
	Common::Array<RefPtr<Caption> > _captions;
	ColorControl _background;
	bool _useBackground;
	bool _captionsEnabled;
	bool _cachedSoundOk;
	ConfigFile *_config;
};

class TextControl : public Control {
public:
	TextControl();
	explicit TextControl(int dynamicCtor);
	~TextControl() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;
	void hide() override;

	void setText(const char *text);
	int32 getFittingLength(const char *text, int32 length);
	void setFont(Font *font);
	void setFontByName(const char *name);
	void setCentered(bool center, int method);
	void setBlink(bool blink, uint32 rate);
	void stopBlinkAndHide();

	const Common::String &getText() const { return _text; }
	Font *getFont() const { return _font; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TextControl *object, Persist *persist, int version);
	static TextControl *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

protected:
	Common::String _text;
	int32 _borderWidth;
	Font *_font;
	bool _center;
	int _centerMethod;
	bool _blink;
	bool _blinkOn;
	uint32 _blinkStartTime;
	uint32 _blinkRate;
};

class FadingTextControl : public TextControl {
public:
	FadingTextControl();
	explicit FadingTextControl(int dynamicCtor);
	~FadingTextControl() override;

	void update(uint32 now) override;
	void draw(int surface, const RectList *clip) override;

	void startFade(uint32 fadeTime, const Notify *notify);
	void stopFade();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(FadingTextControl *object, Persist *persist, int version);
	static FadingTextControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	BlitFx _blitFx;
	uint32 _fadeTime;
	uint32 _timeLeft;
	uint32 _lastUpdate;
	Notify _notify;
	uint32 _backColor;
	float _backOpacity;
};

class TextBox : public Control {
public:
	TextBox();
	explicit TextBox(int dynamicCtor);
	~TextBox() override;

	void draw(int surface, const RectList *clip) override;

	void setup(const char *text, const Rect *rect, Font *font);
	void setText(const char *text);
	void wrapText();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TextBox *object, Persist *persist, int version);
	static TextBox *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	friend class ArcadiaYesNoBox;
	friend class EMailText;
	friend class LanguageChooser;
	friend class SidneyMessageBox;
	friend class SidneyWindow;
	friend class SolomonLayout;
	friend class TranslateWindow;
	friend class ZoomWindow;

	Font *_font;
	Common::String _textData;
	bool _center;
	int32 _numLines;
	Common::Array<int32> _breakOffsets;
	Common::Array<int32> _xOffsets;
	int32 _yOffset;
};

class TextNotifyEntry {
public:
	TextNotifyEntry();

	bool persist(Persist *persist, const char *label);

	Common::String text;
	Notify notify;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_TEXT_CONTROLS_H
