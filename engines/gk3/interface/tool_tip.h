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

#ifndef GK3_INTERFACE_TOOL_TIP_H
#define GK3_INTERFACE_TOOL_TIP_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/timer.h"
#include "gk3/interface/background_control.h"
#include "gk3/interface/tool_tip_spec.h"

namespace Gk3 {

class ClassInfo;
class Font;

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

#endif // GK3_INTERFACE_TOOL_TIP_H
