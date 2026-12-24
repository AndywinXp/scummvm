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

#ifndef GK3_METAENGINE_H
#define GK3_METAENGINE_H

#include "engines/advancedDetector.h"

namespace Gk3 {

enum {
	kKeyBindingActionCount = 32,
	kKeyBindingActionBase = 41000
};

extern const char *const kKeymapId;

GUI::OptionsContainerWidget *createLauncherOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &domain);

struct SaveHeaderInfo {
	SaveHeaderInfo() : build(0), score(0), maxScore(0) {
		for (int i = 0; i < 8; i++)
			timestamp[i] = 0;
	}

	uint32 build;
	uint16 timestamp[8];
	int32 score;
	int32 maxScore;
	Common::String description;
	Common::String location;
	Common::String timeBlock;
	Common::Array<byte> thumbnail;
};

} // End of namespace Gk3

class Gk3MetaEngine : public AdvancedMetaEngine<ADGameDescription> {
public:
	const char *getName() const override;

	GUI::OptionsContainerWidget *buildEngineOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &target) const override;

	Common::Error createInstance(OSystem *syst, Engine **engine, const ADGameDescription *desc) const override;

	bool hasFeature(MetaEngineFeature f) const override;
	Common::KeymapArray initKeymaps(const char *target) const override;
	SaveStateList listSaves(const char *target) const override;
	SaveStateDescriptor querySaveMetaInfos(const char *target, int slot) const override;
	Common::String getSavegameFile(int saveGameIdx, const char *target = nullptr) const override;
	int getMaximumSaveSlot() const override;
	int getAutosaveSlot() const override;

	static Common::StringArray listSaveFiles(const Common::String &target);
	static int getNumberedSlot(const Common::String &baseName);
	static int getSlotOfFile(const Common::String &target, const Common::String &fileName, const Common::StringArray &files);
	static Common::String getFileOfSlot(const Common::String &target, int slot);
	static bool readSaveHeader(Common::SeekableReadStream *stream, Gk3::SaveHeaderInfo *info);

private:
	SaveStateDescriptor describeSave(const Common::String &name, const Common::String &fileName, int slot) const;
	static bool readBinarySaveHeader(Common::SeekableReadStream *stream, Gk3::SaveHeaderInfo *info);
	static bool readTextSaveHeader(Common::SeekableReadStream *stream, Gk3::SaveHeaderInfo *info);
	static void parseTextTimestamp(const Common::String &value, Gk3::SaveHeaderInfo *info);
};

#endif // GK3_METAENGINE_H
