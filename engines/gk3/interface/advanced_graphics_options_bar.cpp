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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/engine/g_render_options.h"
#include "gk3/game/generics.h"
#include "gk3/game/scene.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/host/g_mouse.h"
#include "gk3/host/registry.h"
#include "gk3/interface/advanced_graphics_options_bar.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layer.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/rc_bar_popper.h"
#include "gk3/interface/selection_display_box.h"
#include "gk3/interface/toggle_button.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const float kLodSliderScale = 1.3862944f;

AdvancedGraphicsOptionsBar::AdvancedGraphicsOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _spec(spec), _mipMap(nullptr), _interpolation(nullptr), _triLinear(nullptr), _selectionBox(nullptr) {
	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->advGraphOptBackSprite);
	_buttons.setOwnsItems(true);

	Point barPosition(_rect.left, _rect.top);

	addChildLast(&_lodSliderKnob, true);
	_lodSliderKnob.setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
	_lodSliderKnob.setSprite(&origin, _spec->optSliderSprite);

	Point knobPosition(barPosition.x + _spec->detailSliderMin.x, barPosition.y + _spec->detailSliderMin.y);

	_lodSliderKnob.moveTo(&knobPosition);
	_lodSliderKnob.setVisible(true);
	_lockedDragUtil.setControl(this);
	_lockedDragUtil.setUseMouseSmoothing(false);

	for (int i = 0; i < 5; i++) {
		ButtonSpec buttonSpec = _spec->advGraphOptButtons[i];
		Button *button = nullptr;

		if (buttonSpec.notifyCode >= 0 && buttonSpec.notifyCode <= 1) {
			button = new Button();
		} else if (buttonSpec.notifyCode == 2) {
			_mipMap = new ToggleButton(false);
			button = _mipMap;
		} else if (buttonSpec.notifyCode == 3) {
			_interpolation = new ToggleButton(false);
			button = _interpolation;
		} else if (buttonSpec.notifyCode == 4) {
			_triLinear = new ToggleButton(false);
			button = _triLinear;
		}

		buttonSpec.position.x += barPosition.x;
		buttonSpec.position.y += barPosition.y;
		button->initFromSpecHandles(&buttonSpec, this);
		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::advancedGraphicsOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::advancedGraphicsOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}

	Point mipPosition(barPosition.x + _spec->advGraphOptMipMapTextPos.x, barPosition.y + _spec->advGraphOptMipMapTextPos.y);
	SpriteControl *mipText = new SpriteControl(&mipPosition, _spec->advGraphOptMipMapDisabled);

	_mipMap->setActive(false);
	_textSprites.push_back(mipText);
	mipText->setVisible(true);
	addChildLast(mipText, true);

	Point filteringPosition(barPosition.x + _spec->advGraphOptFilteringTextPos.x, barPosition.y + _spec->advGraphOptFilteringTextPos.y);
	SpriteControl *filteringText = new SpriteControl(&filteringPosition, _spec->advGraphOptFilteringDisabled);

	_triLinear->setActive(false);
	_textSprites.push_back(filteringText);
	filteringText->setVisible(true);
	addChildLast(filteringText, true);

	Point interpolationPosition(barPosition.x + _spec->advGraphOptInterpolationTextPos.x, barPosition.y + _spec->advGraphOptInterpolationTextPos.y);
	SpriteControl *interpolationText = new SpriteControl(&interpolationPosition, _spec->advGraphOptInterpolationEnabled);

	_textSprites.push_back(interpolationText);
	interpolationText->setVisible(true);
	addChildLast(interpolationText, true);

	Point lodPosition(barPosition.x + _spec->advGraphOptLODTextPos.x, barPosition.y + _spec->advGraphOptLODTextPos.y);
	SpriteControl *lodText = new SpriteControl(&lodPosition, _spec->advGraphOptLODEnabled);

	_textSprites.push_back(lodText);
	lodText->setVisible(true);
	addChildLast(lodText, true);
	addChildLast(&_qualityText, true);
	_qualityText.setFont(g_engine->getFontMgr()->getFont("f_arial_t8"));

	Registry *registry = g_engine->getRegistry();
	Button *qualityButton = static_cast<Button *>(*_buttons.elementAt(0));
	Rect qualityRect(barPosition.x + _spec->advGraphOptQualBoxPos.x, qualityButton->getRect().top, qualityButton->getRect().left, barPosition.y + _spec->advGraphOptQualBoxPos.y);
	int quality = registry->getSurfaceQuality();
	if (quality == 0)
		_qualityText.setText(Gk3Engine::getExeString(0x5A3E).c_str());
	else if (quality == 1)
		_qualityText.setText(Gk3Engine::getExeString(0x5A3F).c_str());
	else if (quality == 2)
		_qualityText.setText(Gk3Engine::getExeString(0x5A40).c_str());

	_qualityText.setRect(&qualityRect);
	_qualityText.setCentered(true, 1);
	_qualityText.setVisible(true);

	if (registry->getInterpolation())
		_interpolation->toggle();

	addChildLast(&_lightingText, true);
	_lightingText.setFont(g_engine->getFontMgr()->getFont("f_arial_t8"));

	Button *lightingButton = static_cast<Button *>(*_buttons.elementAt(1));
	Rect lightingRect(barPosition.x + _spec->advGraphOptLightingBoxPos.x, lightingButton->getRect().top, lightingButton->getRect().left, barPosition.y + _spec->advGraphOptLightingBoxPos.y);

	if (registry->getModelShadeMode() == 5)
		_lightingText.setText(Gk3Engine::getExeString(0x5A43).c_str());
	else if (registry->getSceneShadeMode() == 4)
		_lightingText.setText(Gk3Engine::getExeString(0x5A42).c_str());
	else
		_lightingText.setText(Gk3Engine::getExeString(0x5A41).c_str());

	_lightingText.setRect(&lightingRect);
	_lightingText.setCentered(true, 1);
	_lightingText.setVisible(true);
	updateLodSlider();
}

AdvancedGraphicsOptionsBar::AdvancedGraphicsOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _spec(), _lodSliderKnob(dynamicCtor), _lockedDragUtil(dynamicCtor), _qualityText(dynamicCtor), _lightingText(dynamicCtor), _mipMap(nullptr), _interpolation(nullptr), _triLinear(nullptr), _selectionBox(nullptr) {
}

AdvancedGraphicsOptionsBar::~AdvancedGraphicsOptionsBar() {
	removeChild(&_qualityText);
	removeChild(&_lodSliderKnob);
	removeChild(&_lightingText);

	if (_selectionBox) {
		InterfaceMgr::getTopOrPendingLayer()->removeChild(_selectionBox);
		delete _selectionBox;
	}

	for (uint32 i = 0; i < _textSprites.size(); i++)
		delete _textSprites[i];

	_textSprites.clear();
}

AdvancedGraphicsOptionsBar *AdvancedGraphicsOptionsBar::createInstance() {
	return new AdvancedGraphicsOptionsBar(0);
}

void AdvancedGraphicsOptionsBar::serializeFieldsCallback(AdvancedGraphicsOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void AdvancedGraphicsOptionsBar::serializeFields(Persist *persist, int version) {
	persist->persistPtrArray("mButtons", &_buttons, 0);
	persist->persistInstanceReference("mpMipMap", (void **)&_mipMap, ClassInfo::findByName("ToggleButton"));
	persist->persistInstanceReference("mpInterpolation", (void **)&_interpolation, ClassInfo::findByName("ToggleButton"));
	persist->persistInstanceReference("mpTriLinear", (void **)&_triLinear, ClassInfo::findByName("ToggleButton"));
	persist->persistPointerDeque("mTextSprites", &_textSprites, false, "SpriteControl");

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "AdvancedGraphicsOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "AdvancedGraphicsOptionsBar");
	}

	persist->persistInstanceReference("mpSelectionBox", (void **)&_selectionBox, ClassInfo::findByName("SelectionDisplayBox"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "TextControl", "AdvancedGraphicsOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "AdvancedGraphicsOptionsBar");
	}
}

void AdvancedGraphicsOptionsBar::closeSelectionBox() {
	InterfaceMgr::getTopOrPendingLayer()->removeChild(_selectionBox);
	delete _selectionBox;
	_selectionBox = nullptr;
}

void AdvancedGraphicsOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void AdvancedGraphicsOptionsBar::hide() {
	setVisible(false);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);
}

int32 AdvancedGraphicsOptionsBar::valueToLogPercent(float value) {
	return (int32)((log((double)value) - log(1.0)) / kLodSliderScale * 100.0);
}

void AdvancedGraphicsOptionsBar::updateLodSlider() {
	setSliderPercent(valueToLogPercent(g_engine->getRenderOptions()->getLodScale()));
}

int AdvancedGraphicsOptionsBar::dragLodSlider(int deltaX) {
	int percent = setSliderPosition(deltaX + _lodSliderKnob.getRect().left);

	g_engine->getRenderOptions()->setLodScale((float)Gk3Engine::logPercentToValue(percent));
	g_engine->getRegistry()->setLod(percent);
	return percent;
}

int AdvancedGraphicsOptionsBar::setSliderPosition(int x) {
	int left = _rect.left + _spec->detailSliderMin.x;
	int right = _rect.left + _spec->detailSliderMax.x;
	Point position(x, _lodSliderKnob.getRect().top);

	if (x >= left) {
		if (x > right)
			position.x = right;
	} else {
		position.x = left;
	}

	_lodSliderKnob.moveTo(&position);

	if (right == left) {
		warning("AdvancedGraphicsOptionsBar::setSliderPosition(): the slider has no range");
		return 0;
	}

	return 100 * (position.x - left) / (right - left);
}

int AdvancedGraphicsOptionsBar::setSliderPercent(int percent) {
	return setSliderPosition(percent * (_spec->detailSliderMax.x - _spec->detailSliderMin.x) / 100 + _spec->detailSliderMin.x + _rect.left);
}

int AdvancedGraphicsOptionsBar::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (!result)
		return _lodSliderKnob.containsPoint(point);

	return result;
}

void AdvancedGraphicsOptionsBar::onEvent(int id) {
	_lockedDragUtil.onCaptureLost(id);
}

int AdvancedGraphicsOptionsBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!result && _lodSliderKnob.containsPoint(delta)) {
		RCBarPopper::getInstance()->getRCBar()->hideMouseTrap();
		_lockedDragUtil.start();
		return 1;
	}

	return result;
}

int AdvancedGraphicsOptionsBar::onDrag(const Point *point, const Point *delta, int buttons) {
	if (!_lockedDragUtil.hasCapture())
		return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);

	dragLodSlider(delta->x);
	return 1;
}

int AdvancedGraphicsOptionsBar::onDragEnd(const Point *point, int buttons) {
	if (!_lockedDragUtil.hasCapture())
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);

	_lockedDragUtil.stop(false);
	RCBarPopper::getInstance()->getRCBar()->showMouseTrap();
	GMouse::instance();

	const Rect &knob = _lodSliderKnob.getRect();
	Point mouse((knob.left + knob.right) / 2, (knob.top + knob.bottom) / 2);

	g_engine->setMousePosition(&mouse);
	return 1;
}

void AdvancedGraphicsOptionsBar::onDisable(int time) {
	_isActive = false;
	_lockedDragUtil.stop(false);
}

void AdvancedGraphicsOptionsBar::update(uint32 now) {
	_lockedDragUtil.recenterMouse(now);
}

void AdvancedGraphicsOptionsBar::onNotifyTarget(int code) {
	Registry *registry = g_engine->getRegistry();
	GRenderOptions *renderOptions = g_engine->getRenderOptions();
	Generics *generics = g_engine->getApp()->getGenerics();

	switch (code) {
	case 0:
		toggleQualityPopup();
		return;
	case 1:
		toggleLightingPopup();
		return;
	case 2:
		onMipMappingToggled();
		return;
	case 3:
		onInterpolationToggled();
		return;
	case 4:
		onFilteringToggled();
		return;
	case 100:
	case 101:
	case 102: {
		int quality = code - 100;
		if (registry->getSurfaceQuality() != quality) {
			Rect textRect = _qualityText.getRect();

			generics->setSurfaceQuality(quality);
			_qualityText.setText(Gk3Engine::getExeString(0x5A3E + quality).c_str());
			_qualityText.setRect(&textRect);
			_qualityText.setCentered(true, 1);
		}

		break;
	}
	case 103:
		if (registry->getSceneShadeMode() != 3) {
			Rect textRect = _lightingText.getRect();

			_lightingText.setText(Gk3Engine::getExeString(0x5A41).c_str());
			_lightingText.setRect(&textRect);
			_lightingText.setCentered(true, 1);
			renderOptions->setModelShadeMode(3);
			registry->setModelShadeMode(3);
			renderOptions->setSceneShadeMode(3);
			registry->setSceneShadeMode(3);
		}

		break;
	case 104:
		if (registry->getSceneShadeMode() != 4 || registry->getModelShadeMode() != 3) {
			Rect textRect = _lightingText.getRect();

			_lightingText.setText(Gk3Engine::getExeString(0x5A42).c_str());
			_lightingText.setRect(&textRect);
			_lightingText.setCentered(true, 1);
			renderOptions->setModelShadeMode(3);
			registry->setModelShadeMode(3);
			renderOptions->setSceneShadeMode(4);
			registry->setSceneShadeMode(4);
		}

		break;
	case 105:
		if (registry->getModelShadeMode() != 5) {
			Rect textRect = _lightingText.getRect();

			_lightingText.setText(Gk3Engine::getExeString(0x5A43).c_str());
			_lightingText.setRect(&textRect);
			_lightingText.setCentered(true, 1);
			renderOptions->setModelShadeMode(5);
			registry->setModelShadeMode(5);
			renderOptions->setSceneShadeMode(4);
			registry->setSceneShadeMode(4);
		}

		break;
	case 106:
		break;
	default:
		return;
	}

	closeSelectionBox();
}

void AdvancedGraphicsOptionsBar::toggleQualityPopup() {
	if (_selectionBox) {
		closeSelectionBox();
		return;
	}

	Notify abortNotify(static_cast<GNotifyTarget *>(this), 106);

	_selectionBox = new SelectionDisplayBox(_rect.left + _spec->advGraphOptQualBoxPos.x, _rect.top + _spec->advGraphOptQualBoxPos.y, _spec->advGraphOptQualBoxSize.x, _spec->advGraphOptQualBoxSize.y, &abortNotify);

	for (int i = 0; i < 3; i++) {
		TextNotifyEntry entry;

		entry.text = Gk3Engine::getExeString(0x5A3E + i);
		entry.notify = Notify(static_cast<GNotifyTarget *>(this), 100 + i);
		_selectionBox->addItem(entry);
	}

	InterfaceMgr::getTopOrPendingLayer()->addChildFirst(_selectionBox, true);
	_selectionBox->setVisible(true);
}

void AdvancedGraphicsOptionsBar::toggleLightingPopup() {
	if (_selectionBox) {
		closeSelectionBox();
		return;
	}

	Notify abortNotify(static_cast<GNotifyTarget *>(this), 106);

	_selectionBox = new SelectionDisplayBox(_rect.left + _spec->advGraphOptLightingBoxPos.x, _rect.top + _spec->advGraphOptLightingBoxPos.y, _spec->advGraphOptLightingBoxSize.x, _spec->advGraphOptLightingBoxSize.y, &abortNotify);

	for (int i = 0; i < 3; i++) {
		TextNotifyEntry entry;

		entry.text = Gk3Engine::getExeString(0x5A41 + i);
		entry.notify = Notify(static_cast<GNotifyTarget *>(this), 103 + i);
		_selectionBox->addItem(entry);
	}

	InterfaceMgr::getTopOrPendingLayer()->addChildFirst(_selectionBox, true);
	_selectionBox->setVisible(true);
}

void AdvancedGraphicsOptionsBar::onMipMappingToggled() {
	bool value = !_mipMap->isDown();

	g_engine->getRegistry()->setMipMapping(value);

	if (value)
		g_engine->setEngineFlags(g_engine->getEngineFlags() & ~0x10000u);
	else
		g_engine->setEngineFlags(g_engine->getEngineFlags() | 0x10000u);

	if (g_engine->getCurrentScene())
		g_engine->getCurrentScene()->invalidateViewport();
	else
		warning("AdvancedGraphicsOptionsBar::onMipMappingToggled(): no current scene");
}

void AdvancedGraphicsOptionsBar::onInterpolationToggled() {
	bool value = !_interpolation->isDown();

	g_engine->getApp()->getGenerics()->setInterpolationEnabled(value);
	g_engine->getRegistry()->setInterpolation(value);
}

void AdvancedGraphicsOptionsBar::onFilteringToggled() {
	bool value = !_triLinear->isDown();
	GRenderOptions *renderOptions = g_engine->getRenderOptions();

	g_engine->getRegistry()->setTrilinearFiltering(value);

	if (value)
		renderOptions->setFlags(renderOptions->getFlags() | 1);
	else
		renderOptions->setFlags(renderOptions->getFlags() & ~1u);

	if (g_engine->getCurrentScene())
		g_engine->getCurrentScene()->invalidateViewport();
	else
		warning("AdvancedGraphicsOptionsBar::onFilteringToggled(): no current scene");
}

} // End of namespace Gk3
