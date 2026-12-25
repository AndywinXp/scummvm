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

#include "common/config-manager.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/translation.h"
#include "gui/ThemeEval.h"
#include "gui/widget.h"
#include "gui/widgets/popup.h"

#include "zerocomico/metaengine.h"
#include "zerocomico/detection.h"
#include "zerocomico/savegame.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

namespace {

struct PopUpItem {
	const char *label;
	int value;
};

class OptionsWidget : public GUI::OptionsContainerWidget {
public:
	OptionsWidget(GuiObject *boss, const Common::String &name, const Common::String &domain);

	void load() override;
	bool save() override;

private:
	void defineLayout(GUI::ThemeEval &layouts, const Common::String &layoutName, const Common::String &overlayedLayout) const override;

	GUI::StaticTextWidget *_chapterLabel;
	GUI::PopUpWidget *_chapterPopUp;
	GUI::StaticTextWidget *_resolutionLabel;
	GUI::PopUpWidget *_resolutionPopUp;
	GUI::StaticTextWidget *_audioQualityLabel;
	GUI::PopUpWidget *_audioQualityPopUp;
	GUI::CheckboxWidget *_audioCheckbox;
};

const PopUpItem kChapterItems[] = {
	{ "Intro", 0 },
	{ "Tre uomini e un' astronave", 1 },
	{ "L' isola dei Bulgari", 2 },
	{ "Chiedimi se sono un pirata", 3 },
	{ "Tel chi l' alienun", 4 },
	{ "La piramide di Pdor...", 5 },
	{ nullptr, 0 }
};

const PopUpItem kResolutionItems[] = {
	{ "640 x 480", 0 },
	{ "800 x 600", 1 },
	{ "1024 x 768", 2 },
	{ _s("Native"), 3 },
	{ nullptr, 0 }
};

const PopUpItem kAudioQualityItems[] = {
	{ _s("High mixing quality (44100Hz 16bit)"), 0 },
	{ _s("Medium mixing quality (22050Hz 16bit)"), 1 },
	{ _s("Low mixing quality (22050Hz 8bit)"), 2 },
	{ nullptr, 0 }
};

OptionsWidget::OptionsWidget(GuiObject *boss, const Common::String &name, const Common::String &domain) : OptionsContainerWidget(boss, name, "ZeroComicoGameOptionsDialog", domain) {
	_chapterLabel = new GUI::StaticTextWidget(widgetsBoss(), _dialogLayout + ".chapter_desc", _("Start chapter:"), _("Chapter the game starts from"));
	_chapterLabel->setAlign(Graphics::kTextAlignRight);
	_chapterPopUp = new GUI::PopUpWidget(widgetsBoss(), _dialogLayout + ".chapter");

	for (const PopUpItem *item = kChapterItems; item->label; ++item) {
		_chapterPopUp->appendEntry(Common::U32String(item->label), item->value);
	}

	_resolutionLabel = new GUI::StaticTextWidget(widgetsBoss(), _dialogLayout + ".resolution_desc", _("Game resolution:"), _("Resolution the game is rendered at"));
	_resolutionLabel->setAlign(Graphics::kTextAlignRight);
	_resolutionPopUp = new GUI::PopUpWidget(widgetsBoss(), _dialogLayout + ".resolution", _("Native follows the size of the window in 4:3, from 640 x 480 up. It only works with the OpenGL renderer."));

	for (const PopUpItem *item = kResolutionItems; item->label; ++item) {
		_resolutionPopUp->appendEntry(_(item->label), item->value);
	}

	_audioQualityLabel = new GUI::StaticTextWidget(widgetsBoss(), _dialogLayout + ".audio_quality_desc", _("Audio quality:"), _("Mixing quality of the sound"));
	_audioQualityLabel->setAlign(Graphics::kTextAlignRight);
	_audioQualityPopUp = new GUI::PopUpWidget(widgetsBoss(), _dialogLayout + ".audio_quality");

	for (const PopUpItem *item = kAudioQualityItems; item->label; ++item) {
		_audioQualityPopUp->appendEntry(_(item->label), item->value);
	}

	_audioCheckbox = new GUI::CheckboxWidget(widgetsBoss(), _dialogLayout + ".audio_enabled", _("Enable audio"), _("Play music and sound effects"));
}

void OptionsWidget::defineLayout(GUI::ThemeEval &layouts, const Common::String &layoutName, const Common::String &overlayedLayout) const {
	layouts.addDialog(layoutName, overlayedLayout);
	layouts.addLayout(GUI::ThemeLayout::kLayoutVertical).addPadding(0, 0, 0, 0);

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0);
	layouts.addWidget("chapter_desc", "OptionsLabel");
	layouts.addWidget("chapter", "PopUp").closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0);
	layouts.addWidget("resolution_desc", "OptionsLabel");
	layouts.addWidget("resolution", "PopUp").closeLayout();

	layouts.addLayout(GUI::ThemeLayout::kLayoutHorizontal).addPadding(0, 0, 0, 0);
	layouts.addWidget("audio_quality_desc", "OptionsLabel");
	layouts.addWidget("audio_quality", "PopUp").closeLayout();

	layouts.addWidget("audio_enabled", "Checkbox");
	layouts.closeLayout().closeDialog();
}

void OptionsWidget::load() {
	int chapter = ConfMan.hasKey("chapter", _domain) ? ConfMan.getInt("chapter", _domain) : 0;
	int resolution = ConfMan.hasKey("resolution", _domain) ? ConfMan.getInt("resolution", _domain) : 1;
	int audioQuality = ConfMan.hasKey("audio_quality", _domain) ? ConfMan.getInt("audio_quality", _domain) : 0;
	bool audioEnabled = ConfMan.hasKey("audio_enabled", _domain) ? ConfMan.getBool("audio_enabled", _domain) : true;

	_chapterPopUp->setSelectedTag(chapter);
	_resolutionPopUp->setSelectedTag(resolution);
	_audioQualityPopUp->setSelectedTag(audioQuality);
	_audioCheckbox->setState(audioEnabled);
}

bool OptionsWidget::save() {
	ConfMan.setInt("chapter", _chapterPopUp->getSelectedTag(), _domain);
	ConfMan.setInt("resolution", _resolutionPopUp->getSelectedTag(), _domain);
	ConfMan.setInt("audio_quality", _audioQualityPopUp->getSelectedTag(), _domain);
	ConfMan.setBool("audio_enabled", _audioCheckbox->getState(), _domain);

	return true;
}

} // End of anonymous namespace

} // End of namespace ZeroComico

const char *ZeroComicoMetaEngine::getName() const {
	return "zerocomico";
}

GUI::OptionsContainerWidget *ZeroComicoMetaEngine::buildEngineOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &target) const {
	return new ZeroComico::OptionsWidget(boss, name, target);
}

Common::Error ZeroComicoMetaEngine::createInstance(OSystem *syst, Engine **engine, const ADGameDescription *desc) const {
	*engine = new ZeroComico::ZeroComicoEngine(syst, desc);
	return Common::kNoError;
}

bool ZeroComicoMetaEngine::hasFeature(MetaEngineFeature f) const {
	return
		(f == kSupportsListSaves) ||
		(f == kSupportsLoadingDuringStartup) ||
		(f == kSupportsDeleteSave) ||
		(f == kSavesSupportMetaInfo) ||
		(f == kSavesSupportThumbnail);
}

int ZeroComicoMetaEngine::getMaximumSaveSlot() const {
	return ZeroComico::SaveGame::kSlotCount - 1;
}

int ZeroComicoMetaEngine::getAutosaveSlot() const {
	return -1;
}

Common::String ZeroComicoMetaEngine::getSavegameFile(int saveGameIdx, const char *target) const {
	if (!target) {
		target = getName();
	}

	if (saveGameIdx == kSavegameFilePattern) {
		return ZeroComico::SaveGame::makeFileName(target, "Save##.sav");
	}

	return ZeroComico::SaveGame::makeFileName(target, ZeroComico::SaveGame::slotName(saveGameIdx));
}

SaveStateList ZeroComicoMetaEngine::listSaves(const char *target) const {
	Common::SaveFileManager *saveFileMan = g_system->getSavefileManager();
	SaveStateList saves;

	for (int slot = 0; slot <= getMaximumSaveSlot(); ++slot) {
		if (saveFileMan->exists(getSavegameFile(slot, target))) {
			SaveStateDescriptor descriptor = querySaveMetaInfos(target, slot);

			if (descriptor.getSaveSlot() != -1) {
				saves.push_back(descriptor);
			}
		}
	}

	return saves;
}

bool ZeroComicoMetaEngine::removeSaveState(const char *target, int slot) const {
	Common::SaveFileManager *saveFileMan = g_system->getSavefileManager();
	bool removed = saveFileMan->removeSavefile(getSavegameFile(slot, target));

	saveFileMan->removeSavefile(ZeroComico::SaveGame::makeFileName(target, ZeroComico::SaveGame::snapshotName(slot)));

	return removed;
}

SaveStateDescriptor ZeroComicoMetaEngine::querySaveMetaInfos(const char *target, int slot) const {
	Common::String fileName = getSavegameFile(slot, target);

	if (!g_system->getSavefileManager()->exists(fileName)) {
		return SaveStateDescriptor();
	}

	ZeroComico::SaveGame saveGame(nullptr);
	ZeroComico::SaveHeader header;

	saveGame.readHeader(fileName.c_str(), &header, 0);

	if (!header.valid) {
		return SaveStateDescriptor();
	}

	SaveStateDescriptor descriptor(this, slot, Common::String(header.date));

	descriptor.setThumbnail(ZeroComico::SaveGame::loadSnapshotThumbnail(ZeroComico::SaveGame::makeFileName(target, ZeroComico::SaveGame::snapshotName(slot))));

	return descriptor;
}

#if PLUGIN_ENABLED_DYNAMIC(ZEROCOMICO)
REGISTER_PLUGIN_DYNAMIC(ZEROCOMICO, PLUGIN_TYPE_ENGINE, ZeroComicoMetaEngine);
#else
REGISTER_PLUGIN_STATIC(ZEROCOMICO, PLUGIN_TYPE_ENGINE, ZeroComicoMetaEngine);
#endif
