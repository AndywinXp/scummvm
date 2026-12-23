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

#ifndef GK3_INTERFACE_CAPTION_MGR_H
#define GK3_INTERFACE_CAPTION_MGR_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/interface/caption.h"
#include "gk3/interface/color_control.h"
#include "gk3/interface/parent_control.h"
#include "gk3/ref_ptr.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Font;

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

} // End of namespace Gk3

#endif // GK3_INTERFACE_CAPTION_MGR_H
