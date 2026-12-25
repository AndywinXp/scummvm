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

#include "backends/keymapper/action.h"
#include "backends/keymapper/keymap.h"
#include "backends/keymapper/standard-actions.h"
#include "common/algorithm.h"
#include "common/base64.h"
#include "common/config-manager.h"
#include "common/memstream.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/translation.h"
#include "graphics/surface.h"
#include "image/png.h"

#include "gk3/metaengine.h"
#include "gk3/detection.h"
#include "gk3/gk3.h"
#include "gk3/engine/engine_message.h"

namespace Gk3 {

const char *const kKeymapId = "gk3-keys";

static const char *const kActionIds[kKeyBindingActionCount] = {
	"CLOSE_SCREEN", "CLOSE_ALL", "INVENTORY", "PAUSE", "PAUSE_ALT", "QUICK_SAVE", "QUICK_LOAD", "GAMMA_UP",
	"GAMMA_DOWN", "HELP", "HELP_ALT", "CONSOLE", "SKIP_ACTION", "SKIP_GLIDE", "SKIP_WALK", "SKIP_DIALOGUE",
	"SKIP_MOVIE", "CAMERA_FORWARD", "CAMERA_BACK", "CAMERA_LEFT", "CAMERA_RIGHT", "CAMERA_FORWARD_ALT", "CAMERA_BACK_ALT", "CAMERA_LEFT_ALT",
	"CAMERA_RIGHT_ALT", "CAMERA_LEVEL", "CAMERA_MOD_WALK", "CAMERA_MOD_FLY", "CAMERA_MOD_STRAFE", "CAMERA_MOD_PITCH", "CAMERA_MOD_LEVEL", "CAMERA_MOD_FAST"
};

static const char *const kActionDescriptions[kKeyBindingActionCount] = {
	_s("Close screen"), _s("Close screen and inventory"), _s("Inventory"), _s("Pause"), _s("Pause (alternate)"),
	_s("Quick save"), _s("Quick load"), _s("Increase gamma"), _s("Decrease gamma"), _s("Help"), _s("Help (alternate)"),
	_s("Open the console"), _s("Skip action"), _s("Skip camera glide"), _s("Skip walking"), _s("Skip dialogue"), _s("Skip movie"),
	_s("Camera forward"), _s("Camera back"), _s("Camera left"), _s("Camera right"),
	_s("Camera forward (alternate)"), _s("Camera back (alternate)"), _s("Camera left (alternate)"), _s("Camera right (alternate)"),
	_s("Level the camera"), nullptr, nullptr, nullptr,
	_s("Camera modifier: pitch"), _s("Camera modifier: level"), _s("Camera modifier: fast")
};

static const char *const kDefaultHardwareIds[kKeyBindingActionCount] = {
	"ESCAPE", "F2", "i", "p", "PAUSE", "F5", "F6", "EQUALS",
	"MINUS", "F1", "h", "BACKQUOTE", "ESCAPE", "ESCAPE", "ESCAPE", "ESCAPE",
	"ESCAPE", "UP", "DOWN", "LEFT", "RIGHT", "w", "s", "a",
	"d", "SPACE", nullptr, nullptr, nullptr, "LSHIFT", "LCTRL", "LALT"
};

static const int kConsoleActionIndex = 11;
static const int kUnusedActionFirst = 26;
static const int kUnusedActionLast = 28;

static const uint32 kHeaderProductId = 0x21334B47;
static const uint32 kHeaderSaveId = 0x65766153;
static const uint32 kHeaderSaveVersion = 4;
static const uint32 kHeaderSize = 232;
static const int32 kMaxHeaderString = 1 << 20;
static const int32 kMaxThumbnailSize = 8 << 20;
static const int kNumberedSlotLimit = 10000;
static const int kMaximumSlot = 19999;

} // End of namespace Gk3

GUI::OptionsContainerWidget *Gk3MetaEngine::buildEngineOptionsWidget(GUI::GuiObject *boss, const Common::String &name, const Common::String &target) const {
	return Gk3::createLauncherOptionsWidget(boss, name, target);
}

const char *Gk3MetaEngine::getName() const {
	return "gk3";
}

Common::Error Gk3MetaEngine::createInstance(OSystem *syst, Engine **engine, const ADGameDescription *desc) const {
	*engine = new Gk3::Gk3Engine(syst, desc);
	return Common::kNoError;
}

bool Gk3MetaEngine::hasFeature(MetaEngineFeature f) const {
	return f == kSupportsListSaves || f == kSupportsLoadingDuringStartup || f == kSavesSupportMetaInfo || f == kSavesSupportThumbnail || f == kSavesSupportCreationDate;
}

Common::KeymapArray Gk3MetaEngine::initKeymaps(const char *target) const {
	Common::Keymap *keymap = new Common::Keymap(Common::Keymap::kKeymapTypeGame, Gk3::kKeymapId, "Gabriel Knight 3");
	Common::Action *action;

	keymap->setPartialMatchAllowed(false);

	action = new Common::Action(Common::kStandardActionLeftClick, _("Left click"));
	action->setLeftClickEvent();
	action->addDefaultInputMapping("MOUSE_LEFT");
	action->addDefaultInputMapping("JOY_A");
	keymap->addAction(action);

	action = new Common::Action(Common::kStandardActionMiddleClick, _("Middle click"));
	action->setMiddleClickEvent();
	action->addDefaultInputMapping("MOUSE_MIDDLE");
	keymap->addAction(action);

	action = new Common::Action(Common::kStandardActionRightClick, _("Right click"));
	action->setRightClickEvent();
	action->addDefaultInputMapping("MOUSE_RIGHT");
	action->addDefaultInputMapping("JOY_B");
	keymap->addAction(action);

	bool developer = false;

	if (target && ConfMan.getActiveDomainName() == target)
		developer = ConfMan.hasKey("developer_mode") && ConfMan.getBool("developer_mode");
	else if (target)
		developer = ConfMan.hasKey("developer_mode", target) && ConfMan.getBool("developer_mode", target);

	for (int i = 0; i < Gk3::kKeyBindingActionCount; i++) {
		if (i == Gk3::kConsoleActionIndex && !developer)
			continue;

		if (i >= Gk3::kUnusedActionFirst && i <= Gk3::kUnusedActionLast)
			continue;

		action = new Common::Action(Gk3::kActionIds[i], _(Gk3::kActionDescriptions[i]));
		action->setCustomEngineActionEvent(Gk3::kKeyBindingActionBase + i);
		action->allowKbdRepeats();

		if (Gk3::kDefaultHardwareIds[i])
			action->addDefaultInputMapping(Gk3::kDefaultHardwareIds[i]);

		keymap->addAction(action);
	}

	action = new Common::Action("QUIT", _("Quit the game"));
	action->setCustomEngineActionEvent(Gk3::kCommandRequestClose);
	action->addDefaultInputMapping("C+q");
	keymap->addAction(action);

	action = new Common::Action("SCREENSHOT", _("Take a screenshot"));
	action->setKeyEvent(Common::KeyState(Common::KEYCODE_F11, Common::ASCII_F11));
	action->addDefaultInputMapping("F11");
	keymap->addAction(action);

	return Common::Keymap::arrayOf(keymap);
}

bool Gk3MetaEngine::readBinarySaveHeader(Common::SeekableReadStream *stream, Gk3::SaveHeaderInfo *info) {
	if (stream->readUint32LE() != Gk3::kHeaderProductId)
		return false;

	if (stream->readUint32LE() != Gk3::kHeaderSaveId)
		return false;

	if (stream->readUint32LE() != Gk3::kHeaderSaveVersion || stream->readUint32LE() != Gk3::kHeaderSize)
		return false;

	stream->readUint32LE();
	info->build = stream->readUint32LE();

	int32 length = stream->readSint32LE();
	if (length < 0 || length > Gk3::kMaxHeaderString || !stream->skip(length + 1))
		return false;

	stream->skip(20);

	for (int i = 0; i < 8; i++)
		info->timestamp[i] = stream->readUint16LE();

	stream->skip(164);

	if (stream->readUint32LE() != 1)
		return false;

	stream->skip(5);

	Common::String *strings[3] = { &info->description, &info->location, &info->timeBlock };

	for (int i = 0; i < 3; i++) {
		length = stream->readSint32LE();
		if (stream->err() || stream->eos() || length < 0 || length > Gk3::kMaxHeaderString)
			return false;

		Common::Array<char> text(length + 1);
		if (stream->read(text.data(), length + 1) != (uint32)(length + 1))
			return false;

		*strings[i] = Common::String(text.data(), length);
	}

	info->score = stream->readSint32LE();
	info->maxScore = stream->readSint32LE();
	stream->readSint32LE();

	int32 thumbnailSize = stream->readSint32LE();
	if (stream->err() || stream->eos())
		return false;

	if (thumbnailSize > 0 && thumbnailSize <= Gk3::kMaxThumbnailSize) {
		info->thumbnail.resize(thumbnailSize);
		if (stream->read(info->thumbnail.data(), thumbnailSize) != (uint32)thumbnailSize)
			info->thumbnail.clear();
	}

	return true;
}

bool Gk3MetaEngine::readTextSaveHeader(Common::SeekableReadStream *stream, Gk3::SaveHeaderInfo *info) {
	Common::String section;
	Common::String encoded;
	int32 thumbnailSize = 0;
	bool validSaveId = false;
	int32 lines = 0;

	while (!stream->eos() && !stream->err() && lines++ < 20000) {
		Common::String line = stream->readLine();

		if (line.empty())
			continue;

		if (line[0] == '[') {
			if (section.hasPrefix("Binary:PersistHeader:") || (section.hasPrefix("Instance:PersistHeader:") && !line.hasPrefix("[Binary:PersistHeader:")))
				break;

			section = line.substr(1, line.size() - 2);
			continue;
		}

		if (section.hasPrefix("Binary:PersistHeader:")) {
			if (line[0] == '=')
				encoded += line.substr(1);

			continue;
		}

		uint32 separator = line.find(" = ");
		if (separator == Common::String::npos)
			continue;

		Common::String key = line.substr(0, separator);
		Common::String value = line.substr(separator + 3);

		if (section == "Header") {
			if (key == "Save ID")
				validSaveId = value == "'evaS'";
			else if (key == "Executable Build")
				info->build = atoi(value.c_str());
			else if (key == "Timestamp")
				parseTextTimestamp(value, info);
		} else if (section.hasPrefix("Instance:PersistHeader:")) {
			if (key == "User Description")
				info->description = value;
			else if (key == "Location")
				info->location = value;
			else if (key == "TimeBlock")
				info->timeBlock = value;
			else if (key == "Score")
				info->score = atoi(value.c_str());
			else if (key == "Max Score")
				info->maxScore = atoi(value.c_str());
			else if (key == "Thumbnail-size")
				thumbnailSize = atoi(value.c_str());
		}
	}

	if (!validSaveId)
		return false;

	if (thumbnailSize > 0 && thumbnailSize <= Gk3::kMaxThumbnailSize && !encoded.empty()) {
		Common::ScopedPtr<Common::MemoryReadStream> decoded(Common::b64DecodeStream(encoded, thumbnailSize));

		if (decoded && decoded->size() == thumbnailSize) {
			info->thumbnail.resize(thumbnailSize);
			decoded->read(info->thumbnail.data(), thumbnailSize);
		}
	}

	return true;
}

void Gk3MetaEngine::parseTextTimestamp(const Common::String &value, Gk3::SaveHeaderInfo *info) {
	static const char *const kFieldNames[8] = {
		"wYear=", "wMonth=", "wDayOfWeek=", "wDay=", "wHour=", "wMinute=", "wSecond=", "wMilliseconds="
	};

	for (int i = 0; i < 8; i++) {
		uint32 position = value.find(kFieldNames[i]);

		if (position != Common::String::npos)
			info->timestamp[i] = atoi(value.c_str() + position + strlen(kFieldNames[i]));
	}
}

bool Gk3MetaEngine::readSaveHeader(Common::SeekableReadStream *stream, Gk3::SaveHeaderInfo *info) {
	uint32 productId = stream->readUint32LE();
	uint32 saveId = stream->readUint32LE();

	if (!stream->seek(0))
		return false;

	if (productId == Gk3::kHeaderProductId && saveId == Gk3::kHeaderSaveId)
		return readBinarySaveHeader(stream, info);

	return readTextSaveHeader(stream, info);
}

Common::StringArray Gk3MetaEngine::listSaveFiles(const Common::String &target) {
	Common::String prefix = target + "-";
	Common::StringArray all = g_system->getSavefileManager()->listSavefiles(prefix + "*.gk3");
	Common::StringArray files;
	const Common::ConfigManager::DomainMap &domains = ConfMan.getGameDomains();

	for (uint32 i = 0; i < all.size(); i++) {
		bool foreign = false;

		for (Common::ConfigManager::DomainMap::const_iterator domain = domains.begin(); domain != domains.end(); ++domain) {
			if (domain->_key != target && domain->_key.hasPrefixIgnoreCase(prefix) && all[i].hasPrefixIgnoreCase(domain->_key + "-"))
				foreign = true;
		}

		if (foreign || all[i].substr(prefix.size()).equalsIgnoreCase("restart-temp.gk3"))
			continue;

		files.push_back(all[i]);
	}

	Common::sort(files.begin(), files.end());
	return files;
}

int Gk3MetaEngine::getNumberedSlot(const Common::String &baseName) {
	if (baseName.size() != 12 || !baseName.hasPrefixIgnoreCase("save") || !baseName.hasSuffixIgnoreCase(".gk3"))
		return -1;

	for (uint32 i = 4; i < 8; i++) {
		if (baseName[i] < '0' || baseName[i] > '9')
			return -1;
	}

	return atoi(baseName.substr(4, 4).c_str());
}

int Gk3MetaEngine::getSlotOfFile(const Common::String &target, const Common::String &fileName, const Common::StringArray &files) {
	int numbered = getNumberedSlot(fileName.substr(target.size() + 1));
	int plainCount = 0;

	if (numbered >= 0)
		return numbered;

	for (uint32 i = 0; i < files.size(); i++) {
		if (files[i] == fileName)
			return Gk3::kNumberedSlotLimit + plainCount;

		if (getNumberedSlot(files[i].substr(target.size() + 1)) < 0)
			plainCount++;
	}

	return -1;
}

Common::String Gk3MetaEngine::getFileOfSlot(const Common::String &target, int slot) {
	Common::StringArray files = listSaveFiles(target);

	for (uint32 i = 0; i < files.size(); i++) {
		if (getSlotOfFile(target, files[i], files) == slot)
			return files[i];
	}

	return Common::String();
}

Common::String Gk3MetaEngine::getSavegameFile(int saveGameIdx, const char *target) const {
	Common::String name = target ? target : getName();

	if (saveGameIdx == kSavegameFilePattern)
		return name + "-*.gk3";

	Common::String file = getFileOfSlot(name, saveGameIdx);
	if (file.empty())
		file = Common::String::format("%s-save%04d.gk3", name.c_str(), saveGameIdx);

	return file;
}

int Gk3MetaEngine::getMaximumSaveSlot() const {
	return Gk3::kMaximumSlot;
}

int Gk3MetaEngine::getAutosaveSlot() const {
	return -1;
}

SaveStateDescriptor Gk3MetaEngine::querySaveMetaInfos(const char *target, int slot) const {
	Common::String name = target;
	Common::String fileName = getFileOfSlot(name, slot);

	if (fileName.empty())
		return SaveStateDescriptor();

	return describeSave(name, fileName, slot);
}

SaveStateDescriptor Gk3MetaEngine::describeSave(const Common::String &name, const Common::String &fileName, int slot) const {
	Common::ScopedPtr<Common::InSaveFile> file(g_system->getSavefileManager()->openRawFile(fileName));
	Gk3::SaveHeaderInfo info;

	if (!file || !readSaveHeader(file.get(), &info))
		return SaveStateDescriptor();

	Common::String description = info.description;
	if (description.empty())
		description = fileName.substr(name.size() + 1, fileName.size() - name.size() - 5);

	SaveStateDescriptor descriptor(this, slot, description);

	descriptor.setWriteProtectedFlag(true);
	descriptor.setDeletableFlag(false);

	if (info.timestamp[0] != 0) {
		descriptor.setSaveDate(info.timestamp[0], info.timestamp[1], info.timestamp[3]);
		descriptor.setSaveTime(info.timestamp[4], info.timestamp[5]);
	}

	if (!info.thumbnail.empty()) {
		Common::MemoryReadStream in(info.thumbnail.data(), info.thumbnail.size());
		Image::PNGDecoder decoder;
		Graphics::PixelFormat format = g_system->getOverlayFormat();

		if (format.bytesPerPixel >= 1 && decoder.loadStream(in))
			descriptor.setThumbnail(decoder.getSurface()->convertTo(format));
	}

	return descriptor;
}

SaveStateList Gk3MetaEngine::listSaves(const char *target) const {
	Common::String name = target;
	Common::StringArray files = listSaveFiles(name);
	SaveStateList saves;

	int plainCount = 0;

	for (uint32 i = 0; i < files.size(); i++) {
		int slot = getNumberedSlot(files[i].substr(name.size() + 1));

		if (slot < 0)
			slot = Gk3::kNumberedSlotLimit + plainCount++;

		SaveStateDescriptor descriptor = describeSave(name, files[i], slot);

		if (descriptor.getSaveSlot() != -1)
			saves.push_back(descriptor);
	}

	Common::sort(saves.begin(), saves.end(), SaveStateDescriptorSlotComparator());
	return saves;
}

#if PLUGIN_ENABLED_DYNAMIC(GK3)
REGISTER_PLUGIN_DYNAMIC(GK3, PLUGIN_TYPE_ENGINE, Gk3MetaEngine);
#else
REGISTER_PLUGIN_STATIC(GK3, PLUGIN_TYPE_ENGINE, Gk3MetaEngine);
#endif
