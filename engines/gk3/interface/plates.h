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

#ifndef GK3_INTERFACE_PLATES_H
#define GK3_INTERFACE_PLATES_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/timers.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cycler_control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"

namespace Gk3 {

class ClassInfo;
class Font;
class HotSpotSpec;
class Persist;
class PlateSpec;
class SpecBase;

class Plate : public CyclerControl {
public:
	explicit Plate(const PlateSpec &spec);
	explicit Plate(const HotSpotSpec &spec);
	explicit Plate(int dynamicCtor);
	~Plate() override;

	bool isPixelOpaque(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;

	void setFromSpec(const SpecBase *spec);

	const Common::String &getName() const { return _name; }
	int getNoun() const { return _noun; }
	int getDefaultVerb() const { return _defVerb; }
	int getType() const { return _type; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Plate *object, Persist *persist, int version);
	static Plate *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Common::String _name;
	int _noun;
	int _defVerb;
	int _type;
};

class PlateSpec : public SpecBase {
public:
	PlateSpec();
	PlateSpec(const PlateSpec &other);

	PlateSpec &operator=(const PlateSpec &other);
	bool operator==(const PlateSpec &other) const;

	Common::String toString() const;
	bool persist(Persist *persist, const char *label);
	bool persistFields(Persist *persist);

	bool hidden;
	Point pos;
	int cycleType;
	int32 frameCount;
	int32 frameRate;
	bool startAnim;
};

class TitleBar : public ParentControl, public GNotifyTarget {
public:
	TitleBar();
	explicit TitleBar(int dynamicCtor);
	~TitleBar() override;

	void onNotifyTarget(int code) override;

	void init(const char *text, const Rect *rect, Font *font, Control *owner, int closeMessage, GNotifyTarget *target);
	void setText(const char *text);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TitleBar *object, Persist *persist, int version);
	static TitleBar *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

protected:
	Control *_parentControl;
	GNotifyTarget *_target;
	ColorControl _background;
	Button _closeButton;
	TextBox _caption;
};

class ToolTipSpec {
public:
	ToolTipSpec();
	ToolTipSpec(const ToolTipSpec &other);
	explicit ToolTipSpec(int dynamicCtor);
	~ToolTipSpec();

	ToolTipSpec &operator=(const ToolTipSpec &other);

	void clear();
	bool hasSameFontAndText(const ToolTipSpec *other) const;
	bool hasText() const;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ToolTipSpec *object, Persist *persist, int version);
	static ToolTipSpec *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	Font *_font;
	Common::String _text;
	Font *_debugFont;
	Common::String _extraText;
};

class ToolTip : public BackgroundControl, public GNotifyTarget {
public:
	ToolTip();
	explicit ToolTip(int dynamicCtor);
	~ToolTip() override;

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	int onMouseMove(const Point *point) override;
	void setVisible(bool visible) override;
	void draw(int surface, const RectList *clip) override;
	void onEnable(int value) override;
	void onDisable(int value) override;
	void onNotifyTarget(int code) override;

	void loadDefaultSpec(bool force);
	void loadSpec(const char *name, bool force);
	void setSpec(const ToolTipSpec *spec);
	void resetSpec();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ToolTip *object, Persist *persist, int version);
	static ToolTip *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	enum {
		kQuickShowTimerCode = 1,
		kShowTimerCode = 2,
		kHideTimerCode = 3
	};

	void initTimerNotifies();
	void positionNearCursor();

	Timer _quickShowTimer;
	Timer _showTimer;
	Timer _hideTimer;
	Font *_font;
	Common::String _name;
	uint32 _borderColor;
	Rect _textBorder;
	bool _enabled;
	ToolTipSpec _spec;
	Point _lastMouse;
	const ToolTipSpec *_appliedSpec;
	bool _quick;
	Font *_debugFont;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_PLATES_H
