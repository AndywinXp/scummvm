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

#ifndef GK3_SIDNEY_LINK_WINDOW_H
#define GK3_SIDNEY_LINK_WINDOW_H

#include "gk3/base/g_notify_target.h"
#include "gk3/interface/multi_line_edit_box.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/interface/text_control.h"
#include "gk3/sidney/sidney_control.h"
#include "gk3/sidney/sidney_text_control.h"

namespace Gk3 {

class ClassInfo;
class ConfigFile;
class Persist;
class SidneyFile;
class SidneyMgr;
class SidneySuspectsScreen;
class SidneyWindow;

class LinkWindow : public ParentControl, public GNotifyTarget {
public:
	LinkWindow();
	explicit LinkWindow(int dynamicCtor);
	~LinkWindow() override;

	void onNotifyTarget(int code) override;
	void draw(int surface, const RectList *clip) override;

	void setupProfile(int profile);
	void addLink(SidneyFile *file);
	void removeCurrentLink();
	bool isSharedLicenseLinkedElsewhere(int fileType);
	bool isSharedParchmentLinkedElsewhere(int fileType);
	bool isCorrectLink();
	bool hasLinkOfType(int fileType);
	bool hasFingerprintLink();
	int getFingerprintLinkType();
	void selectLinkOfType(int fileType);
	void setParent(SidneySuspectsScreen *parent);

	static void awardLinkScore(int fileType);
	static int getLicenseProfileNumber(int fileType);
	static void setVehicleIdentifiedFlag(int profile, int fileType);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(LinkWindow *object, Persist *persist, int version);
	static void *operator new(size_t size);
	static LinkWindow *createInstance();
	static ClassInfo *initClassInfo();

	static const char *const kFileTypeNames[38];

private:
	SidneyWindow *_files[6];
	int _profile;
	int _curFile;
	int _lastFile;
	int _curFileType;
	SpriteControl _printSprite;
	SidneyControl _headerPanel;
	SidneyControl _bodyPanel;
	SidneyControl _footerPanel;
	SidneyControl _printPanel;
	TextControl _nameLabel;
	TextControl _nationalityLabel;
	TextControl _vehicleLabel;
	SidneyTextControl _nameText;
	SidneyTextControl _nationalityText;
	SidneyTextControl _vehicleText;
	TextControl _vehicleIdText;
	SidneyTextControl _notesLabel;
	MultiLineEditBox _notesEditBox;
	SidneyMgr *_sidneyMgr;
	SidneySuspectsScreen *_parent;
	ConfigFile *_sidneyFile;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_LINK_WINDOW_H
