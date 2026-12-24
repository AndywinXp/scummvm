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
#include "gk3/base/notify_targets.h"
#include "gk3/engine/render_options.h"
#include "gk3/game/camera.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/host/mouse.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/buttons.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/list_controls.h"
#include "gk3/interface/options_bars.h"
#include "gk3/interface/rc_bar.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const float kGammaSliderScale = 2.0794415f;
static const Point kSupportedResolutions[3] = { Point(640, 480), Point(800, 600), Point(1024, 768) };
static const int32 kResolutionMemorySoftware[3] = { 2, 2, 4 };
static const int32 kResolutionMemoryHardware[3] = { 2, 4, 8 };

GameOptionsBar::GameOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _spec(spec), _glide(nullptr), _captions(nullptr) {
	ClassInfo::registerObject("GameOptionsBar", this);

	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->gameOptBackSprite);
	_buttons.setOwnsItems(true);

	Point position(_rect.left, _rect.top);

	for (int i = 0; i < 3; i++) {
		ButtonSpec buttonSpec = _spec->gameOptButtons[i];
		Button *button;

		if (buttonSpec.notifyCode == 0) {
			_glide = new ToggleButton(false);
			button = _glide;
		} else if (buttonSpec.notifyCode == 1) {
			_captions = new ToggleButton(false);
			button = _captions;
		} else {
			button = new Button();
		}

		buttonSpec.position.x += position.x;
		buttonSpec.position.y += position.y;
		button->initFromSpecHandles(&buttonSpec, this);
		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::gameOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::gameOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}

	if (g_engine->getApp()->getCamera()->getSmoothMotion())
		_glide->toggle();

	if (g_engine->getApp()->getLayerMgr()->getCaptionMgr()->isCaptionsEnabled())
		_captions->toggle();
}

GameOptionsBar::GameOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _spec(), _glide(nullptr), _captions(nullptr) {
	ClassInfo::registerObject("GameOptionsBar", this);
}

GameOptionsBar::~GameOptionsBar() {
	ClassInfo::unregisterObject("GameOptionsBar", this);
}

ClassInfo *GameOptionsBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("GameOptionsBar", 2, 244, 500, reinterpret_cast<CreateInstanceFunction>(&GameOptionsBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&GameOptionsBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *GameOptionsBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GameOptionsBar", kInstanceKindHeap);
}

void GameOptionsBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

GameOptionsBar *GameOptionsBar::createInstance() {
	return new GameOptionsBar(0);
}

void GameOptionsBar::serializeFieldsCallback(GameOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GameOptionsBar::serializeFields(Persist *persist, int version) {
	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	persist->persistButtonPtrArray("mButtons", &_buttons, false);
	persist->persistInstanceReference("mpGlide", (void **)&_glide, ClassInfo::findByName("ToggleButton"));
	persist->persistInstanceReference("mpCaptions", (void **)&_captions, ClassInfo::findByName("ToggleButton"));
}

void GameOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void GameOptionsBar::hide() {
	setVisible(false);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);
}

void GameOptionsBar::onNotifyTarget(int code) {
	if (code == 0)
		onGlideToggled();
	else if (code == 1)
		onCaptionsToggled();
	else if (code == 2)
		openControlsLayer();
}

void GameOptionsBar::onGlideToggled() {
	bool value = !_glide->isDown();

	g_engine->getApp()->getCamera()->setSmoothMotion(value);
	g_engine->getRegistry()->setCameraGlide(value);
}

void GameOptionsBar::onCaptionsToggled() {
	bool value = !_captions->isDown();

	g_engine->getApp()->getLayerMgr()->getCaptionMgr()->setCaptionsEnabled(value);
	g_engine->getRegistry()->setCaptions(value);
	g_engine->mirrorCaptions(value);
}

void GameOptionsBar::refreshCaptionsButton() {
	bool enabled = g_engine->getApp()->getLayerMgr()->getCaptionMgr()->isCaptionsEnabled();

	if (_captions && _captions->isDown() == enabled) {
		_captions->toggle();
		_captions->invalidate();
	}
}

void GameOptionsBar::openControlsLayer() {
	Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

	g_engine->postNotify(&notify);
	g_engine->getApp()->getLayerMgr()->push(2, 1);
}

GraphicsOptionsBar::GraphicsOptionsBar(RefPtr<RCBarData> spec) : ParentControl(), GNotifyTarget(), _advancedGraphics(spec), _spec(spec), _selectionBox(nullptr), _slider(nullptr), _gammaText(nullptr), _incremental(nullptr) {
	ClassInfo::registerObject("GraphicsOptionsBar", this);

	Point origin(0, g_engine->getScreenHeight());

	setSprite(&origin, _spec->graphicsOptBackSprite);
	_sparseRects = true;
	_buttons.setOwnsItems(true);

	Point barPosition(_rect.left, _rect.top);

	if (g_engine->isSoftwareRenderer() || g_engine->hasGammaControl()) {
		_slider = new SpriteControl();
		addChildLast(_slider, true);
		_slider->setCursor(g_engine->getApp()->getCursorMgr()->getSpec("c_zoom", 0));
		_slider->setSprite(&origin, _spec->optSliderSprite);

		Point sliderPosition(_spec->gammaSliderMin.x + barPosition.x, barPosition.y + _spec->gammaSliderMin.y);

		_slider->moveTo(&sliderPosition);
		_slider->setVisible(true);
		_gammaText = nullptr;
	} else {
		_gammaText = new SpriteControl();

		Point textPosition(barPosition.x + _spec->gammaTextPos.x, barPosition.y + _spec->gammaTextPos.y);

		_gammaText->setSprite(&textPosition, _spec->gammaTextDisabled);
		_gammaText->setVisible(true);
		addChildLast(_gammaText, true);
		_slider = nullptr;
	}

	addChildLast(&_advancedGraphics, true);
	_sliderDrag.setControl(this);
	_sliderDrag.setUseMouseSmoothing(false);

	for (int i = 0; i < 4; i++) {
		ButtonSpec buttonSpec = _spec->graphicsOptButtons[i];
		Button *button;

		if (buttonSpec.notifyCode == 2) {
			_incremental = new ToggleButton(false);
			button = _incremental;
		} else {
			button = new Button();
		}

		buttonSpec.position.x += barPosition.x;
		buttonSpec.position.y += barPosition.y;
		button->initFromSpecHandles(&buttonSpec, this);
		button->setToolTipFromConfig((Common::String("tb_") + RCBarData::graphicsOptionsBarButtonNames[i]).c_str());

		if (Gk3Engine::isDeveloperMode()) {
			button->setToolTipExtraText(RCBarData::graphicsOptionsBarButtonNames[i]);
			button->invalidateToolTip();
		}

		_buttons.add(button);
		addChildLast(button, true);
	}

	Point incrementalPosition(barPosition.x + _spec->incrementalTextPos.x, barPosition.y + _spec->incrementalTextPos.y);

	if ((g_engine->getDisplayFlags() & 1) != 0) {
		_incrementalText.setSprite(&incrementalPosition, _spec->incrementalEnabled);

		if (g_engine->getIncrementalRendering())
			_incremental->toggle();
	} else {
		_incrementalText.setSprite(&incrementalPosition, _spec->incrementalDisabled);
		_incremental->setActive(false);
	}

	_incrementalText.setVisible(true);
	addChildLast(&_incrementalText, true);
	addChildLast(&_driverText, true);
	_driverText.setFont(g_engine->getFontMgr()->getFont("f_arial_t8"));
	setDriverText(g_engine->getRasterizerChoiceIndex());
	_driverText.setVisible(true);
	addChildLast(&_resolutionText, true);
	_resolutionText.setFont(g_engine->getFontMgr()->getFont("f_arial_t8"));
	setResolutionText(g_engine->getScreenSize()->x, g_engine->getScreenSize()->y);
	_resolutionText.setVisible(true);
	syncGammaSlider();
}

GraphicsOptionsBar::GraphicsOptionsBar(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _advancedGraphics(dynamicCtor), _spec(), _incrementalText(dynamicCtor), _sliderDrag(dynamicCtor), _driverText(dynamicCtor), _resolutionText(dynamicCtor), _selectionBox(nullptr), _slider(nullptr), _gammaText(nullptr), _incremental(nullptr) {
	ClassInfo::registerObject("GraphicsOptionsBar", this);
}

GraphicsOptionsBar::~GraphicsOptionsBar() {
	ClassInfo::unregisterObject("GraphicsOptionsBar", this);

	removeChild(&_incrementalText);

	if (_slider) {
		removeChild(_slider);
		delete _slider;
		_slider = nullptr;
	}

	if (_gammaText) {
		removeChild(_gammaText);
		delete _gammaText;
		_gammaText = nullptr;
	}

	removeChild(&_advancedGraphics);
	removeChild(&_driverText);
	removeChild(&_resolutionText);

	if (_selectionBox) {
		InterfaceMgr::getTopOrPendingLayer()->removeChild(_selectionBox);
		delete _selectionBox;
	}
}

ClassInfo *GraphicsOptionsBar::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("GraphicsOptionsBar", 5, 1088, 500, reinterpret_cast<CreateInstanceFunction>(&GraphicsOptionsBar::createInstance), reinterpret_cast<PersistCallbackFunction>(&GraphicsOptionsBar::serializeFieldsCallback), nullptr, 2, parents);
}

void *GraphicsOptionsBar::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GraphicsOptionsBar", kInstanceKindHeap);
}

void GraphicsOptionsBar::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

GraphicsOptionsBar *GraphicsOptionsBar::createInstance() {
	return new GraphicsOptionsBar(0);
}

void GraphicsOptionsBar::serializeFieldsCallback(GraphicsOptionsBar *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GraphicsOptionsBar::serializeFields(Persist *persist, int version) {
	SRepRttiBase *specBlock = _spec.getBlock();
	persist->persistInstanceReference("mSpec", (void **)&specBlock, ClassInfo::findByName("SRepRttiBase"));
	_spec.setBlock(specBlock);
	persist->persistButtonPtrArray("mButtons", &_buttons, false);
	persist->persistInstanceReference("mpIncremental", (void **)&_incremental, ClassInfo::findByName("ToggleButton"));
	persist->persistInstanceReference("mpSelectionBox", (void **)&_selectionBox, ClassInfo::findByName("SelectionDisplayBox"));

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "GraphicsOptionsBar");

	persist->persistInstanceReference("mpSlider", (void **)&_slider, ClassInfo::findByName("SpriteControl"));
	persist->persistInstanceReference("mpGammaText", (void **)&_gammaText, ClassInfo::findByName("SpriteControl"));

	if (Gk3Engine::isDeveloperMode()) {
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "GraphicsOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "AdvancedGraphicsOptionsBar", "GraphicsOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "GraphicsOptionsBar");
		persist->comment("member: type=%s, owner type=%s", "TextControl", "GraphicsOptionsBar");
	}
}

void GraphicsOptionsBar::closeSelectionBox() {
	InterfaceMgr::getTopOrPendingLayer()->removeChild(_selectionBox);
	delete _selectionBox;
	_selectionBox = nullptr;
}

void GraphicsOptionsBar::moveTo(const Point *position) {
	ParentControl::moveTo(position);

	Point advancedPosition(_rect.left, _rect.top + g_engine->getSpriteSize(getSpriteHandle())->y);

	_advancedGraphics.moveTo(&advancedPosition);
}

void GraphicsOptionsBar::show() {
	setVisible(true);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, _rect.bottom - _rect.top + (bar->getRect().bottom - bar->getRect().top));

	bar->setSize(&size);
}

void GraphicsOptionsBar::hide() {
	setVisible(false);

	Control *bar = RCBarPopper::getInstance()->getRCBar();
	Point size(bar->getRect().right - bar->getRect().left, bar->getRect().bottom - bar->getRect().top - (_rect.bottom - _rect.top));

	bar->setSize(&size);

	if (_advancedGraphics.isVisible())
		_advancedGraphics.hide();
}

void GraphicsOptionsBar::syncGammaSlider() {
	if (_slider)
		setSliderGamma(g_engine->getRenderOptions()->getGamma());
}

float GraphicsOptionsBar::dragGammaSlider(int deltaX) {
	float gamma = setSliderPosition(deltaX + _slider->getRect().left);

	if (g_engine->hasGammaControl())
		g_engine->getRenderOptions()->setGamma(gamma, false);

	g_engine->getRegistry()->setGamma(gamma);
	return gamma;
}

float GraphicsOptionsBar::setSliderPosition(int x) {
	int left = _rect.left + _spec->gammaSliderMin.x;
	int right = _rect.left + _spec->gammaSliderMax.x;
	Point position(x, _slider->getRect().top);

	if (x >= left) {
		if (x > right)
			position.x = right;
	} else {
		position.x = left;
	}

	_slider->moveTo(&position);

	if (right == left) {
		warning("GraphicsOptionsBar::setSliderPosition(): the slider has no range");
		return 0.5f;
	}

	return (float)((double)(position.x - left) / (double)(right - left) * kGammaSliderScale + 0.5);
}

void GraphicsOptionsBar::setSliderGamma(float gamma) {
	int32 range = _spec->gammaSliderMax.x - _spec->gammaSliderMin.x;
	int32 offset = (int32)(int64)((gamma - 0.5) / kGammaSliderScale * (double)range);

	setSliderPosition(offset + _spec->gammaSliderMin.x + _rect.left);
}

int GraphicsOptionsBar::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (!result && _slider)
		return _slider->containsPoint(point) != 0;

	return result;
}

void GraphicsOptionsBar::onEvent(int id) {
	_sliderDrag.onCaptureLost(id);

	if (id == 1130)
		syncGammaSlider();
}

int GraphicsOptionsBar::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int result = forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	if (!result && _slider && _slider->containsPoint(delta)) {
		RCBarPopper::getInstance()->getRCBar()->hideMouseTrap();
		_sliderDrag.start();
		return 1;
	}

	return result;
}

int GraphicsOptionsBar::onDrag(const Point *point, const Point *delta, int buttons) {
	if (!_sliderDrag.hasCapture())
		return forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);

	dragGammaSlider(delta->x);
	return 1;
}

int GraphicsOptionsBar::onDragEnd(const Point *point, int buttons) {
	if (!_sliderDrag.hasCapture())
		return forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);

	_sliderDrag.stop(false);
	RCBarPopper::getInstance()->getRCBar()->showMouseTrap();
	GMouse::instance();

	const Rect &sliderRect = _slider->getRect();
	Point mouse((sliderRect.left + sliderRect.right) / 2, (sliderRect.top + sliderRect.bottom) / 2);

	g_engine->setMousePosition(&mouse);
	g_engine->getRenderOptions()->setGamma(g_engine->getRegistry()->getGamma(), false);
	return 1;
}

void GraphicsOptionsBar::onDisable(int time) {
	_isActive = false;
	_sliderDrag.stop(false);
}

void GraphicsOptionsBar::update(uint32 now) {
	_sliderDrag.recenterMouse(now);
}

void GraphicsOptionsBar::onNotifyTarget(int code) {
	if ((code & 0x100) != 0) {
		closeSelectionBox();

		Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

		g_engine->postNotify(&notify);

		int32 choice = code - 256;
		if (choice != g_engine->getRasterizerChoiceIndex()) {
			setDriverText(choice);
			g_engine->selectRasterizerChoice(choice);
		}
	} else if ((code & 0x200) != 0) {
		closeSelectionBox();

		Notify notify(static_cast<GNotifyTarget *>(RCBarPopper::getInstance()), -111);

		g_engine->postNotify(&notify);

		if (code - 512 == g_engine->getResolutionCount()) {
			if (!g_engine->isNativeResolution()) {
				g_engine->selectNativeResolution();
				setResolutionText(g_engine->getScreenSize()->x, g_engine->getScreenSize()->y);
			}
		} else {
			Point resolution = g_engine->getResolution(code - 512);
			if (g_engine->getScreenWidth() != resolution.x || g_engine->isNativeResolution()) {
				g_engine->selectResolution(resolution.x, resolution.y);
				setResolutionText(resolution.x, resolution.y);
			}
		}
	} else if (code) {
		switch (code) {
		case 1:
			toggleResolutionPopup();
			break;
		case 2:
			onIncrementalToggled();
			break;
		case 3:
			toggleAdvancedPanel();
			break;
		case 106:
			closeSelectionBox();
			break;
		default:
			break;
		}
	} else {
		toggleDriverPopup();
	}
}

void GraphicsOptionsBar::setDriverText(int32 choice) {
	if (choice < 0 || choice >= g_engine->getRasterizerChoiceCount())
		return;

	int32 margin = _driverText.getFont()->getLineExtra() + g_engine->getSpriteSize(g_engine->getSprite("rc_box_side", 0, 0))->x;
	Button *button = static_cast<Button *>(*_buttons.elementAt(0));
	Rect rect(margin + _rect.left + _spec->driverBoxPos.x, button->getRect().top, button->getRect().left - margin, _rect.top + _spec->driverBoxPos.y);

	_driverText.setText(g_engine->getRasterizerChoiceName(choice).c_str());
	_driverText.setRect(&rect);
	_driverText.setCentered(true, 1);
}

void GraphicsOptionsBar::setResolutionText(int32 width, int32 height) {
	if (g_engine->isNativeResolution())
		_resolutionText.setText("Native");
	else
		_resolutionText.setText(Common::String::format("%d x %d", width, height).c_str());

	int32 margin = _driverText.getFont()->getLineExtra() + g_engine->getSpriteSize(g_engine->getSprite("rc_box_side", 0, 0))->x;
	Button *button = static_cast<Button *>(*_buttons.elementAt(1));
	Rect rect(margin + _rect.left + _spec->resolutionBoxPos.x, button->getRect().top, button->getRect().left - margin, _rect.top + _spec->resolutionBoxPos.y);

	_resolutionText.setRect(&rect);
	_resolutionText.setCentered(true, 1);
}

void GraphicsOptionsBar::toggleDriverPopup() {
	if (_selectionBox) {
		closeSelectionBox();
		return;
	}

	Notify abortNotify(static_cast<GNotifyTarget *>(this), 106);

	_selectionBox = new SelectionDisplayBox(_rect.left + _spec->driverBoxPos.x, _spec->driverBoxPos.y + _rect.top, _spec->driverBoxSize.x, _spec->driverBoxSize.y, &abortNotify);

	for (int32 i = 0; i < g_engine->getRasterizerChoiceCount(); i++) {
		TextNotifyEntry entry;

		entry.text = g_engine->getRasterizerChoiceName(i);
		entry.notify = Notify(static_cast<GNotifyTarget *>(this), i + 256);
		_selectionBox->addItem(entry);
	}

	InterfaceMgr::getTopOrPendingLayer()->addChildFirst(_selectionBox, true);
	_selectionBox->setVisible(true);
}

bool GraphicsOptionsBar::isResolutionAvailable(int32 width, int32 height) {
	const int32 *memory = g_engine->isSoftwareRenderer() ? kResolutionMemorySoftware : kResolutionMemoryHardware;

	for (int i = 0; i < 3; i++) {
		if (kSupportedResolutions[i].x == width && kSupportedResolutions[i].y == height && memory[i] <= g_engine->getFrameBufferMegabytes())
			return true;
	}

	return false;
}

void GraphicsOptionsBar::toggleResolutionPopup() {
	if (_selectionBox) {
		closeSelectionBox();
		return;
	}

	Notify abortNotify(static_cast<GNotifyTarget *>(this), 106);

	int32 extraHeight = 0;

	if (g_engine->isNativeResolutionAvailable()) {
		Font *font = g_engine->getFontMgr()->getFont("f_arial_t8");

		extraHeight = font->getLineHeight() + font->getLineExtra();
	}

	_selectionBox = new SelectionDisplayBox(_spec->resolutionBoxPos.x + _rect.left, _spec->resolutionBoxPos.y + _rect.top, _spec->resolutionBoxSize.x, _spec->resolutionBoxSize.y + extraHeight, &abortNotify);

	for (int32 i = 0; i < g_engine->getResolutionCount(); i++) {
		Point resolution = g_engine->getResolution(i);
		if (isResolutionAvailable(resolution.x, resolution.y)) {
			TextNotifyEntry entry;

			entry.text = Common::String::format("%d x %d", resolution.x, resolution.y);
			entry.notify = Notify(static_cast<GNotifyTarget *>(this), i + 512);
			_selectionBox->addItem(entry);
		}
	}

	if (extraHeight) {
		TextNotifyEntry entry;

		entry.text = "Native";
		entry.notify = Notify(static_cast<GNotifyTarget *>(this), g_engine->getResolutionCount() + 512);
		_selectionBox->addItem(entry);
	}

	InterfaceMgr::getTopOrPendingLayer()->addChildFirst(_selectionBox, true);
	_selectionBox->setVisible(true);
}

void GraphicsOptionsBar::onIncrementalToggled() {
	g_engine->setIncrementalRendering(!_incremental->isDown(), true);
}

void GraphicsOptionsBar::toggleAdvancedPanel() {
	if (_advancedGraphics.isVisible()) {
		_advancedGraphics.hide();
	} else {
		_advancedGraphics.updateLodSlider();
		_advancedGraphics.show();
		GMouse::instance();

		Point mouse;

		g_engine->getMousePosition(&mouse);

		for (int32 i = 0; i < _buttons.getCount(); i++)
			static_cast<Button *>(*_buttons.elementAt(i))->onMouseMove(&mouse);
	}
}

} // End of namespace Gk3
