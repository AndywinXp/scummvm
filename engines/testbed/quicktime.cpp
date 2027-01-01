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

#include "audio/audiostream.h"
#include "audio/mididrv.h"
#include "audio/mixer.h"
#include "common/events.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/str-array.h"
#include "engines/engine.h"
#include "engines/util.h"
#include "graphics/blit.h"
#include "graphics/cursorman.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "graphics/paletteman.h"
#include "gui/browser.h"
#include "gui/dialog.h"
#include "gui/widget.h"
#include "gui/widgets/list.h"

#include "video/quicktime/api.h"
#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/decoder.h"
#include "video/quicktime/legacy/data_reference.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/runtime.h"
#include "video/quicktime/vr/player.h"

#include "testbed/quicktime.h"

namespace Testbed {

namespace {

struct ReleaseEntry {
	const char *name;
	QuickTime::Version version;
};

const ReleaseEntry kReleases[] = {
	{"QuickTime 1.1", QuickTime::kVersion1_1},
	{"QuickTime 2.01", QuickTime::kVersion2_01},
	{"QuickTime 2.12", QuickTime::kVersion2_12},
	{"QuickTime 3.0", QuickTime::kVersion3_0},
	{"QuickTime 4.1.2", QuickTime::kVersion4_12},
	{"QuickTime 5.0.2", QuickTime::kVersion5_02}
};

struct DisplayEntry {
	const char *name;
	const char *shortName; // what fits in a button
	uint depth;
	QuickTime::DisplayModel::PaletteMode paletteMode;
	QuickTime::DisplayModel::Dither dither;
};

const DisplayEntry kDisplays[] = {
	{"1 bit", "1 bit", 1, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"2 bits", "2 bits", 2, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"4 bits", "4 bits", 4, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"8 bits, system palette", "8 bits, system palette", 8, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"8 bits, palette of the movie", "8 bits, movie palette", 8, QuickTime::DisplayModel::kPaletteMovie, QuickTime::DisplayModel::kDitherAuto},
	{"15 bits", "15 bits", 15, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"16 bits", "16 bits", 16, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"24 bits", "24 bits", 24, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"32 bits", "32 bits", 32, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto}
};

QuickTime::DisplayModel displayModel(const DisplayEntry &entry) {
	QuickTime::DisplayModel model = QuickTime::DisplayModel::forDepth(entry.depth);
	model.paletteMode = entry.paletteMode;
	model.dither = entry.dither;
	return model;
}

/** What the user chose, kept from one test to the next. */
struct Choices {
	Common::FSNode movie;
	Common::FSNode packDirectory;
	Common::FSNode moviesDirectory;
	uint release;
	uint display;
	bool noAutoRateAdjust;

	Choices() : release(2), display(ARRAYSIZE(kDisplays) - 1), noAutoRateAdjust(false) {}
};

Choices &choices() {
	static Choices choice;
	return choice;
}

// The display of the choices; an index that the table does not have goes to the last entry
const DisplayEntry &displayEntry() {
	return kDisplays[MIN<uint>(choices().display, ARRAYSIZE(kDisplays) - 1)];
}

/**
 * A list of strings with Ok and Cancel; the result is the number of the chosen
 * entry plus one, or zero.
 */
class ChoiceDialog : public GUI::Dialog {
public:
	ChoiceDialog(const Common::U32String &title, const Common::U32StringArray &items, int selected) : GUI::Dialog(40, 30, 400, 240, true) {
		new GUI::StaticTextWidget(this, 10, 8, 380, 16, true, title, Graphics::kTextAlignCenter);
		_list = new GUI::ListWidget(this, 10, 30, 380, 160, true);
		_list->setEditable(false);
		_list->setNumberingMode(GUI::kListNumberingOff);
		_list->setList(items);
		_list->setSelected(selected);
		new GUI::ButtonWidget(this, 100, 202, 80, 24, true, Common::U32String("OK"), Common::U32String(), GUI::kOKCmd);
		new GUI::ButtonWidget(this, 220, 202, 80, 24, true, Common::U32String("Cancel"), Common::U32String(), GUI::kCloseCmd);
	}

	void handleCommand(GUI::CommandSender *sender, uint32 cmd, uint32 data) override {
		if (cmd == GUI::kOKCmd || cmd == GUI::kListItemActivatedCmd) {
			setResult(_list->getSelected() + 1);
			close();
		} else {
			GUI::Dialog::handleCommand(sender, cmd, data);
		}
	}

private:
	GUI::ListWidget *_list;
};

int chooseFromList(const char *title, const Common::U32StringArray &items, int current) {
	ChoiceDialog dialog(Common::U32String(title), items, current);
	int result = dialog.runModal();
	return result > 0 ? result - 1 : -1;
}

/** Asks the user for the movie of the session. */
bool chooseMovie() {
	GUI::BrowserDialog browser(Common::U32String("Select a movie file"), false);
	if (browser.runModal() <= 0)
		return false;

	choices().movie = browser.getResult();
	return true;
}

bool chooseRelease() {
	Common::U32StringArray names;
	for (uint i = 0; i < ARRAYSIZE(kReleases); i++)
		names.push_back(Common::U32String(kReleases[i].name));

	int selected = chooseFromList("Release of QuickTime to reproduce", names, choices().release);
	if (selected < 0)
		return false;

	choices().release = selected;
	return true;
}

bool chooseDisplay() {
	Common::U32StringArray names;
	for (uint i = 0; i < ARRAYSIZE(kDisplays); i++)
		names.push_back(Common::U32String(kDisplays[i].name));

	int selected = chooseFromList("Display to simulate", names, MIN<uint>(choices().display, ARRAYSIZE(kDisplays) - 1));
	if (selected < 0)
		return false;

	choices().display = selected;
	return true;
}

/**
 * Says in a line what an interactive test does and asks for the movie when none
 * was chosen yet; the buttons of the test change the rest while it runs. False
 * when the user gives up.
 */
bool askSession(const char *testName, const Common::String &info) {
	Testsuite::clearScreen();
	Common::Point pt(0, 100);
	Testsuite::writeOnScreen(testName, pt);

	if (Testsuite::handleInteractiveInput(info, "OK", "Skip", kOptionRight)) {
		Testsuite::logPrintf("Info! Skipping test : %s\n", testName);
		return false;
	}

	if (!choices().movie.exists() && !chooseMovie()) {
		Testsuite::logPrintf("Info! Skipping test : %s, nothing was chosen\n", testName);
		return false;
	}

	return true;
}

/**
 * The movie of an automatic test: the one of the session, asked for only when
 * somebody can answer.
 */
bool automaticMovie() {
	if (choices().movie.exists())
		return true;

	if (!ConfParams.isSessionInteractive())
		return false;

	return chooseMovie();
}

const ReleaseEntry &release() {
	return kReleases[choices().release];
}

QuickTime::DisplayModel display() {
	return displayModel(displayEntry());
}

QuickTime::Runtime *createRuntime(QuickTime::Version version, const QuickTime::Options &options) {
	QuickTime::Runtime *runtime = QuickTime::Runtime::create(version, options);

	if (!runtime)
		Testsuite::logPrintf("Info! QuickTime release %d is not available in this build\n", (int)version);

	return runtime;
}

// The resource pack of the library, which ScummVM keeps with its data files: the pictures of the
// controller and the tables of the wavetable synthesizer of the music; 0 when it is not there
QuickTime::ResourcePack *resourcePack() {
	static Common::ScopedPtr<QuickTime::ResourcePack> pack;
	static bool tried = false;

	if (!tried) {
		tried = true;
		pack.reset(QuickTime::ResourcePack::open(Common::Path("quicktime.dat")));
	}

	return pack.get();
}

QuickTime::Options chosenOptions(const QuickTime::DisplayModel &model) {
	QuickTime::Options options;
	options.resources = resourcePack();
	options.display = model;
	options.ini.soundDisableAutoRateAdjust = choices().noAutoRateAdjust;
	options.mixer = g_system->getMixer();
	options.moviePath = choices().movie.getPath();
	return options;
}

// The General MIDI device for the music of the releases that have no instrument bank to play it
// with; it is closed after the runtimes that use it
class MidiDevice {
public:
	MidiDevice() : _driver(nullptr) {
		const MidiDriver::DeviceHandle handle = MidiDriver::detectDevice(MDT_MIDI | MDT_ADLIB | MDT_PREFER_GM);

		if (!handle) {
			report("no MIDI device was found, the music of the older releases is silent");
			return;
		}

		const Common::String device = MidiDriver::getDeviceString(handle, MidiDriver::kDeviceName);
		const Common::String driver = MidiDriver::getDeviceString(handle, MidiDriver::kDriverId);
		const MusicType type = MidiDriver::getMusicType(handle);
		_name = Common::String::format("%s (driver %s)", device.c_str(), driver.c_str());
		_driver = MidiDriver::createMidi(handle);

		if (!_driver) {
			report(Common::String::format("the MIDI device %s could not be created, the music of the older releases is silent", _name.c_str()));
			return;
		}

		const int error = _driver->open();

		if (error != 0) {
			report(Common::String::format("the MIDI device %s could not be opened (error %d), the music of the older releases is silent", _name.c_str(), error));
			delete _driver;
			_driver = nullptr;
			return;
		}

		if (type == MT_NULL)
			report(Common::String::format("MIDI device %s, it plays nothing", _name.c_str()));
		else if (type < MT_GM)
			report(Common::String::format("MIDI device %s, it is not a General MIDI device and may play the music wrongly", _name.c_str()));
		else
			report(Common::String::format("MIDI device %s", _name.c_str()));
	}

	~MidiDevice() {
		if (_driver) {
			_driver->close();
			delete _driver;
		}
	}

	MidiDriver_BASE *driver() const { return _driver; }
	const Common::String &name() const { return _name; }

private:
	// The line goes to the log of the test and to the log of the program
	static void report(const Common::String &text) {
		Testsuite::logPrintf("Info! QuickTime music: %s\n", text.c_str());
		warning("QuickTime music: %s", text.c_str());
	}

	MidiDriver *_driver;
	Common::String _name;
};

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(0) {}
	uint32 millis() override { return _now; }
	void advance(uint32 millis) { _now += millis; }

private:
	uint32 _now;
};

// A picture with no pixels is what a release gives for a movie that it cannot show
bool hasPixels(const Graphics::Surface *surface) {
	return surface && surface->w > 0 && surface->h > 0 && surface->getPixels() != nullptr;
}

// The box of a movie
Common::Rect movieBox(QuickTime::Runtime &runtime, QuickTime::Movie *movie) {
	Common::Rect box;
	runtime.api().getMovieBox(movie, &box);
	return box;
}

// A movie without a picture plays when it has a track that makes sound or music
bool playsSound(QuickTime::Runtime &runtime, QuickTime::Movie *movie) {
	QuickTime::Api &api = runtime.api();

	// QuickTime 1.1 has no track calls: its movie gives its own tracks
	const bool byApi = runtime.version() >= QuickTime::kVersion2_01;
	const uint count = byApi ? api.getMovieTrackCount(movie) : movie->trackCount();

	for (uint i = 0; i < count; i++) {
		const QuickTime::Media *media = byApi ? api.getTrackMedia(api.getMovieIndTrack(movie, i + 1)) : movie->track(i);

		if (!media)
			continue;

		const QuickTime::OSType type = media->mediaType();

		if (type == MKTAG('s', 'o', 'u', 'n') || type == MKTAG('m', 'u', 's', 'i'))
			return true;
	}

	return false;
}

/**
 * The screen of the test: true colour, whatever the display model is; the
 * frames of the model are converted to it. Under the picture there are the
 * status line, the three buttons that change the release, the display and the
 * movie, and the controls of the test.
 */
class Presenter {
public:
	enum {
		kButtonRelease,
		kButtonDisplay,
		kButtonMovie,
		kButtonApi,
		kButtons,
		kActionColumns = 4,
		kActionRows = 4
	};

	Presenter() : _ready(false), _width(0), _height(0), _bottom(0), _lineHeight(0), _buttonTop(0), _buttonHeight(0), _actionTop(0), _actionHeight(0),
			_statusTop(0), _lastWidth(0), _lastHeight(0), _noticeEnd(0), _mouseWasVisible(false), _screenWidth(0), _screenHeight(0), _pending(false) {
		for (int i = 0; i < kButtons; i++)
			_enabled[i] = true;

		g_system->getPaletteManager()->grabPalette(_savedPalette, 0, 256);
	}

	~Presenter() {
		if (!_ready)
			return;

		CursorMan.popCursor();
		CursorMan.popCursorPalette();
		CursorMan.showMouse(_mouseWasVisible);
		initGraphics(320, 200);
		g_system->getPaletteManager()->setPalette(_savedPalette, 0, 256);
		_converted.free();
	}

	// Sets what a button says: the caption and the value that is chosen. A button that is not
	// enabled is drawn dimmed and does nothing
	void setButton(int index, const char *caption, const Common::String &value, bool enabled) {
		_caption[index] = caption;
		_value[index] = value;
		_enabled[index] = enabled;
	}

	// Opens the screen for a picture of the given size, or sets it up again for another size (the
	// buttons are drawn as they were set)
	bool open(int width, int height) {
		const Common::List<Graphics::PixelFormat> formats = g_system->getSupportedFormats();
		Graphics::PixelFormat format;
		bool found = false;

		// A 32 bit format when the backend has one: the frames of the 32 bit display need no
		// conversion then
		for (Common::List<Graphics::PixelFormat>::const_iterator it = formats.begin(); it != formats.end() && !found; ++it) {
			if (it->bytesPerPixel == 4) {
				format = *it;
				found = true;
			}
		}

		for (Common::List<Graphics::PixelFormat>::const_iterator it = formats.begin(); it != formats.end() && !found; ++it) {
			if (it->bytesPerPixel > 1) {
				format = *it;
				found = true;
			}
		}

		if (!found)
			return false;

		_format = format;

		// Under the picture there are the line of the status of the test, the buttons and the
		// controls of the test
		const Graphics::Font &font = *FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
		_lineHeight = font.getFontHeight() + 2;
		_buttonTop = 4;
		_buttonHeight = 2 * font.getFontHeight() + 8;
		_actionTop = _buttonTop + _buttonHeight + 6;
		_actionHeight = font.getFontHeight() + 6;
		_statusTop = _actionTop + kActionRows * (_actionHeight + 3) + 3;
		_width = MAX(width, 640);
		_bottom = _statusTop + _lineHeight + 4;
		_height = MAX(height + _bottom, 400);

		// The backend sets its screen up again at every call, which takes long on some of them: it
		// is only called when the size or the format changed
		if (!_ready || _screenWidth != _width || _screenHeight != _height || _screenFormat != _format) {
			initGraphics(_width, _height, &_format);
			_screenWidth = _width;
			_screenHeight = _height;
			_screenFormat = _format;
		}

		const bool first = !_ready;
		_ready = true;
		_lastWidth = 0;
		_lastHeight = 0;
		_lastPosition = Common::Point();
		g_system->fillScreen(_format.RGBToColor(0, 0, 0));

		if (first)
			showMouse();

		drawButtons(font);
		drawActions();
		drawNote();
		return true;
	}

	void show(const Graphics::Surface *frame, const byte *palette) {
		if (!hasPixels(frame))
			return;

		const Graphics::Surface *surface = convert(frame, palette);

		// A picture of another size (the controller was shown or hidden) is centred in another
		// place, and the one before has to go from the screen
		if (surface->w != _lastWidth || surface->h != _lastHeight) {
			g_system->fillScreen(Common::Rect(0, 0, _width, _height - _bottom), _format.RGBToColor(0, 0, 0));
			_lastWidth = surface->w;
			_lastHeight = surface->h;
			drawNote();
		}

		const Common::Point corner = position(surface);
		int x = corner.x;
		int y = corner.y;
		g_system->copyRectToScreen(surface->getPixels(), surface->pitch, x, y, MIN<int>(surface->w, _width - x), MIN<int>(surface->h, _height - _bottom - y));
		_pending = true;
		_lastPosition = corner;
	}

	// Shows what show() and status() drew; they leave it to the loop of the test, which presents
	// the screen once for each picture
	void present() {
		if (!_pending)
			return;

		_pending = false;
		g_system->updateScreen();
	}

	// Where the top left corner of a picture is on the screen when it is shown
	Common::Point position(const Graphics::Surface *frame) const {
		return Common::Point(MAX<int>((_width - frame->w) / 2, 0), MAX<int>((_height - _bottom - frame->h) / 2, 0));
	}

	Common::Point lastPosition() const { return _lastPosition; }

	// A line over the middle of the picture area, for a movie that has no picture; it is drawn when
	// the screen is opened or cleared
	void setNote(const Common::String &text) { _note = text; }

	// Takes the picture off the screen
	void clearPicture() {
		if (!_ready || (_lastWidth == 0 && _lastHeight == 0))
			return;

		g_system->fillScreen(Common::Rect(0, 0, _width, _height - _bottom), _format.RGBToColor(0, 0, 0));
		_lastWidth = 0;
		_lastHeight = 0;
		drawNote();
	}

	// The text of the status line; a notice that is still on hides it
	void status(const Common::String &text) {
		if (!_ready)
			return;

		const Graphics::Font &font = *FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
		const Common::String &line = g_system->getMillis() < _noticeEnd ? _notice : text;
		const Common::Rect rect(0, _height - _bottom + _statusTop, _width, _height - _bottom + _statusTop + font.getFontHeight());
		g_system->fillScreen(rect, _format.RGBToColor(0, 0, 0));
		Graphics::Surface *screen = g_system->lockScreen();
		font.drawString(screen, line, rect.left, rect.top, screen->w, _format.RGBToColor(255, 255, 255), Graphics::kTextAlignCenter);
		g_system->unlockScreen();
		_pending = true;
	}

	// Puts a message on the status line for a few seconds
	void notice(const Common::String &text) {
		_notice = text;
		_noticeEnd = g_system->getMillis() + 5000;
		status(text);
		present();
	}

	// An image that the movie leaves to the host, at a place given from the corner of the picture:
	// it may lie over the buttons and is cut by the screen only
	void drawImage(const Common::Rect &rect, Common::Array<uint32> &pixels) {
		if (!_ready || rect.isEmpty() || pixels.size() < (uint)(rect.width() * rect.height()))
			return;

		Graphics::Surface source;
		source.init(rect.width(), rect.height(), rect.width() * 4, pixels.begin(), Graphics::PixelFormat::createFormatRGBA32());
		Graphics::Surface *converted = source.convertTo(_format);
		const int left = _lastPosition.x + rect.left;
		const int top = _lastPosition.y + rect.top;
		Common::Rect clip(left, top, left + rect.width(), top + rect.height());
		clip.clip(Common::Rect(0, 0, _width, _height));

		if (!clip.isEmpty())
			g_system->copyRectToScreen(converted->getBasePtr(clip.left - left, clip.top - top), converted->pitch, clip.left, clip.top, clip.width(),
			                           clip.height());

		g_system->updateScreen();
		converted->free();
		delete converted;
	}

	// Draws the screen again but for the picture and the status line, which the test draws
	void repaint() {
		if (!_ready)
			return;

		g_system->fillScreen(_format.RGBToColor(0, 0, 0));
		_lastWidth = 0;
		_lastHeight = 0;
		drawButtons(*FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont));
		drawActions();
		drawNote();
	}

	// A message in the middle of the picture area
	void showMessage(const Common::String &text) {
		const Graphics::Font &font = *FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
		Common::Array<Common::String> lines;
		font.wordWrapText(text, _width - 80, lines);
		const int top = (_height - _bottom - (int)lines.size() * _lineHeight) / 2;

		for (uint i = 0; i < lines.size(); i++)
			Testsuite::writeOnScreen(lines[i], Common::Point(0, top + _lineHeight * (int)i), kWriteRGBColors);
	}

	// The button under a point of the screen, or -1
	int buttonAt(const Common::Point &point) const {
		if (!_ready)
			return -1;

		for (int i = 0; i < kButtons; i++) {
			if (buttonRect(i).contains(point))
				return i;
		}

		return -1;
	}

	bool buttonEnabled(int index) const { return _enabled[index]; }

	// The small buttons under the three big ones: the labels are set again when the player changes
	void setActions(const Common::StringArray &labels, const Common::Array<bool> &on) {
		if (labels == _actions && on.size() == _actionOn.size() && memcmp(on.begin(), _actionOn.begin(), on.size() * sizeof(bool)) == 0)
			return;

		_actions = labels;
		_actionOn = on;
		drawActions();
	}

	// The small button under a point of the screen, or -1
	int actionAt(const Common::Point &point) const {
		if (!_ready)
			return -1;

		for (uint i = 0; i < _actions.size(); i++) {
			if (actionRect(i).contains(point))
				return i;
		}

		return -1;
	}

private:
	// The frame in the format of the screen; a frame in another format goes through one surface
	// that stays between the frames
	const Graphics::Surface *convert(const Graphics::Surface *frame, const byte *palette) {
		if (frame->format == _format)
			return frame;

		if (_converted.w != frame->w || _converted.h != frame->h || _converted.format != _format) {
			_converted.free();
			_converted.create(frame->w, frame->h, _format);
		}

		if (frame->format.bytesPerPixel == 1) {
			uint32 map[256];
			Graphics::convertPaletteToMap(map, palette, 256, _format);
			Graphics::crossBlitMap((byte *)_converted.getPixels(), (const byte *)frame->getPixels(), _converted.pitch, frame->pitch, frame->w, frame->h,
			                       _format.bytesPerPixel, map);
		} else if (!QuickTime::convertDirectPixels((byte *)_converted.getPixels(), _converted.pitch, _format, (const byte *)frame->getPixels(), frame->pitch, frame->format,
				frame->w, frame->h)) {
			Graphics::crossBlit((byte *)_converted.getPixels(), (const byte *)frame->getPixels(), _converted.pitch, frame->pitch, frame->w, frame->h, _format,
			                    frame->format);
		}

		return &_converted;
	}

	Common::Rect actionRect(uint index) const {
		const int gap = 8;
		const int width = (_width - 2 * gap - (kActionColumns - 1) * gap) / kActionColumns;
		const int left = gap + (int)(index % kActionColumns) * (width + gap);
		const int top = _height - _bottom + _actionTop + (int)(index / kActionColumns) * (_actionHeight + 3);
		return Common::Rect(left, top, left + width, top + _actionHeight);
	}

	// Over the middle of the picture area, where the bar of the controller of a movie without a
	// picture is
	void drawNote() {
		if (!_ready || _note.empty())
			return;

		Testsuite::writeOnScreen(_note, Common::Point(0, (_height - _bottom) / 2 - 2 * _lineHeight), kWriteRGBColors);
	}

	void drawActions() {
		if (!_ready)
			return;

		const Graphics::Font &font = *FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
		const Common::Rect area(0, _height - _bottom + _actionTop, _width, _height - _bottom + _statusTop - 3);
		const uint32 face = _format.RGBToColor(40, 56, 40);
		const uint32 faceOn = _format.RGBToColor(84, 120, 84);
		const uint32 edge = _format.RGBToColor(160, 176, 160);
		const uint32 text = _format.RGBToColor(255, 255, 255);
		g_system->fillScreen(area, _format.RGBToColor(0, 0, 0));
		Graphics::Surface *screen = g_system->lockScreen();

		for (uint i = 0; i < _actions.size() && i < kActionColumns * kActionRows; i++) {
			const Common::Rect rect = actionRect(i);
			screen->fillRect(rect, i < _actionOn.size() && _actionOn[i] ? faceOn : face);
			screen->frameRect(rect, edge);
			font.drawString(screen, _actions[i], rect.left + 2, rect.top + 3, rect.width() - 4, text, Graphics::kTextAlignCenter, 0, true);
		}

		g_system->unlockScreen();
		g_system->updateScreen();
	}

	Common::Rect buttonRect(int index) const {
		const int gap = 8;
		const int width = (_width - 2 * gap - (kButtons - 1) * gap) / kButtons;
		const int left = gap + index * (width + gap);
		const int top = _height - _bottom + _buttonTop;
		return Common::Rect(left, top, left + width, top + _buttonHeight);
	}

	// Every button has its caption above the value that is chosen
	void drawButtons(const Graphics::Font &font) {
		const uint32 face = _format.RGBToColor(40, 40, 56);
		const uint32 edge = _format.RGBToColor(160, 160, 176);
		const uint32 captionColor = _format.RGBToColor(170, 170, 170);
		const uint32 valueColor = _format.RGBToColor(255, 255, 255);
		const uint32 dimmedColor = _format.RGBToColor(110, 110, 110);
		Graphics::Surface *screen = g_system->lockScreen();

		for (int i = 0; i < kButtons; i++) {
			const Common::Rect rect = buttonRect(i);
			const int textLeft = rect.left + 4;
			const int textWidth = rect.width() - 8;

			screen->fillRect(rect, face);
			screen->frameRect(rect, edge);
			font.drawString(screen, _caption[i], textLeft, rect.top + 3, textWidth, _enabled[i] ? captionColor : dimmedColor, Graphics::kTextAlignCenter);
			font.drawString(screen, _value[i], textLeft, rect.top + 4 + font.getFontHeight(), textWidth, _enabled[i] ? valueColor : dimmedColor,
			                Graphics::kTextAlignCenter, 0, true);
		}

		g_system->unlockScreen();
		g_system->updateScreen();
	}

	// The mouse is shown with an arrow while a test runs; a movie of QuickTime VR puts its own
	// cursors over it
	void showMouse() {
		static const char *const kArrow[] = {
			"X           ",
			"XX          ",
			"X.X         ",
			"X..X        ",
			"X...X       ",
			"X....X      ",
			"X.....X     ",
			"X......X    ",
			"X.......X   ",
			"X........X  ",
			"X.....XXXXX ",
			"X..X..X     ",
			"X.X X..X    ",
			"XX  X..X    ",
			"X    X..X   ",
			"     X..X   ",
			"      XX    "
		};
		static const byte kPalette[3 * 3] = {0, 0, 0, 0, 0, 0, 255, 255, 255};
		const int arrowWidth = 12;
		const int arrowHeight = ARRAYSIZE(kArrow);
		byte pixels[12 * ARRAYSIZE(kArrow)];

		for (int y = 0; y < arrowHeight; y++) {
			for (int x = 0; x < arrowWidth; x++) {
				const char c = x < (int)strlen(kArrow[y]) ? kArrow[y][x] : ' ';
				pixels[y * arrowWidth + x] = c == 'X' ? 1 : (c == '.' ? 2 : 0);
			}
		}

		_mouseWasVisible = CursorMan.isVisible();
		CursorMan.pushCursorPalette(kPalette, 0, 3);
		CursorMan.pushCursor(pixels, arrowWidth, arrowHeight, 0, 0, 0);
		CursorMan.showMouse(true);
	}

	bool _ready;
	int _width;
	int _height;
	int _bottom;      // the height of what lies under the picture
	int _lineHeight;
	int _buttonTop;   // where the buttons and the controls begin, from the top of what lies under the picture
	int _buttonHeight;
	int _actionTop;
	int _actionHeight;
	int _statusTop;
	int _lastWidth;   // the size of the picture that was shown last
	int _lastHeight;
	uint32 _noticeEnd;
	bool _mouseWasVisible;
	Common::String _caption[kButtons];
	Common::String _value[kButtons];
	bool _enabled[kButtons];
	Common::String _notice;
	Common::String _note;
	Common::StringArray _actions;
	Common::Array<bool> _actionOn;
	Common::Point _lastPosition;
	Graphics::PixelFormat _format;
	int _screenWidth;  // what the backend was last set up with
	int _screenHeight;
	Graphics::PixelFormat _screenFormat;
	bool _pending;     // something was drawn that the screen does not show yet
	Graphics::Surface _converted;
	byte _savedPalette[256 * 3];
};

/**
 * The sound of a movie that a host with its own loop plays: the movie fills the
 * stream while Runtime::task() runs, and the host gives the stream to the mixer.
 */
class MovieSound {
public:
	MovieSound() {}

	~MovieSound() {
		stop();
	}

	void start(QuickTime::Movie *movie) {
		stop();
		Audio::AudioStream *stream = movie->audioStream();

		if (stream)
			g_system->getMixer()->playStream(Audio::Mixer::kPlainSoundType, &_handle, stream, -1, Audio::Mixer::kMaxChannelVolume, 0,
			                                 DisposeAfterUse::NO);
	}

	// It has to happen before the movie is closed
	void stop() {
		g_system->getMixer()->stopHandle(_handle);
	}

private:
	Audio::SoundHandle _handle;
};

/** A runtime with a movie, played directly or through a decoder. */
struct Playing {
	Common::ScopedPtr<QuickTimeLegacy::FileDataRefResolver> resolver; // the runtime reads through it
	Common::ScopedPtr<QuickTime::Runtime> runtime;
	Common::ScopedPtr<QuickTime::Decoder> decoder; // after the runtime, so that it goes first
	QuickTime::Movie *movie; // the movie of a test that plays it directly; a decoder holds its own
	QuickTime::ComponentInstance *controller; // made by the SDK call for a movie that is not QuickTime VR
	QuickTimeVr::Player *vr; // the player of a movie of QuickTime VR, once it was asked for
	bool vrKnown;
	bool controllerTried;
	QuickTime::DisplayModel model;

	Playing() : movie(nullptr), controller(nullptr), vr(nullptr), vrKnown(false), controllerTried(false) {}

	~Playing() {
		if (movie) {
			if (controller)
				runtime->api().disposeMovieController(controller);

			runtime->closeMovie(movie);
		}
	}
};

/**
 * What an interactive test plays on: the runtime of the chosen release and display
 * with the movie open (played directly or through QuickTime::Decoder), the screen
 * of the test with its three buttons, and the sound. The buttons change the
 * release, the display and the movie while the test runs: the session is opened
 * again with the new choice, from the start of the movie, and generation() changes
 * so that the test sets the new movie up as it did the first. A choice that is
 * cancelled, or that the library cannot play, changes nothing.
 */
class Session {
public:
	enum Player {
		kPlayMovie,  // the test calls Runtime::task() and Movie::render()
		kPlayDecoder // the test goes through QuickTime::Decoder
	};

	enum OpenResult {
		kOpened,
		kUnavailable, // the library cannot play the movie
		kUnreadable   // the file of the movie cannot be read
	};

	// withBar: a bar of the controller or of QuickTime VR lies under the picture
	explicit Session(Player player, bool withBar = false) : _player(player), _withBar(withBar), _fixedPlayer(false),
			_keepScreen(false), _popupUp(false), _emptyFrame(false), _audioOnly(false),
			_scaleNumerator(1), _scaleDenominator(1), _held(false), _heldRate(0), _generation(0) {
		memset(_palette, 0, sizeof(_palette));
	}

	~Session() {
		close();
	}

	// The test plays with one API only: the button of the API does nothing
	void fixPlayer() { _fixedPlayer = true; }

	// The screen stays when no API opens the movie: it says so, and a button press tries again
	void keepScreen() { _keepScreen = true; }

	bool isOpen() const { return _playing; }

	// The movie has no picture: the screen shows its controller, if it has one, and the time
	bool audioOnly() const { return _audioOnly; }

	// The picture is shown at this fraction of the size of the movie
	void setScale(int numerator, int denominator) {
		_scaleNumerator = numerator;
		_scaleDenominator = denominator;
	}

	// Opens the movie with the chosen release and display, shows the screen and starts the sound of
	// a movie that is played directly. When it is open already, the new movie takes its place only
	// if it opens; otherwise nothing changes
	OpenResult open() {
		// The release and the movie are made while the event loop waits
		_presenter.status("Opening the movie...");
		_presenter.present();

		Common::ScopedPtr<Playing> next(new Playing());
		const OpenResult opened = openPlaying(*next);

		if (opened != kOpened) {
			if (_keepScreen && !_playing)
				showFailure();

			return opened;
		}

		Common::Rect box;
		if (next->decoder) {
			box = Common::Rect(0, 0, next->decoder->getWidth(), next->decoder->getHeight());
		} else {
			box = movieBox(*next->runtime, next->movie);

			if (_scaleNumerator != _scaleDenominator && !box.isEmpty()) {
				box = Common::Rect(0, 0, box.width() * _scaleNumerator / _scaleDenominator, box.height() * _scaleNumerator / _scaleDenominator);
				next->runtime->api().setMovieBox(next->movie, &box);
			}
		}

		setButtons();

		// A movie without a picture gets the screen at its least size, where the bar of the controller
		// lies in the middle
		const bool audioOnly = box.isEmpty();
		_presenter.setNote(audioOnly ? "Audio only movie" : "");

		// The bar of the controller lies under the picture, with a few more lines for it
		if (!_presenter.open(box.width(), box.height() + (hasBar() ? 20 : 0))) {
			_problem = "the screen has no true colour format";
			return kUnavailable;
		}

		// The sound of the old movie has to stop before the movie closes
		_sound.stop();
		_playing.reset(next.release());
		_audioOnly = audioOnly;
		memcpy(_palette, _playing->model.palette, sizeof(_palette));
		_held = false;
		_popupUp = false;
		_generation++;

		if (_playing->movie)
			_sound.start(_playing->movie);

		return kOpened;
	}

	// Stops the sound and closes the movie; the screen stays
	void close() {
		_sound.stop();
		_playing.reset();
	}

	// Changes every time that the session is opened
	uint generation() const { return _generation; }

	// Why the last open() failed
	const Common::String &problem() const { return _problem; }

	QuickTime::Runtime *runtime() { return _playing->runtime.get(); }
	QuickTime::Api &api() { return _playing->runtime->api(); }
	QuickTime::Movie *movie() { return _playing->movie; }
	QuickTime::Decoder *decoder() { return _playing->decoder.get(); }
	Presenter &presenter() { return _presenter; }

	// The player of QuickTime VR of the movie, or 0. It is asked for through the SDK calls; a movie
	// that they find no track for (the releases before 3.0, the first panorama format) gives it itself
	QuickTimeVr::Player *vr() {
		if (!_playing || !_playing->movie)
			return nullptr;

		if (!_playing->vrKnown) {
			QuickTime::Movie *playing = _playing->movie;
			QuickTimeVr::Player *player = nullptr;
			_playing->vrKnown = true;

			if (api().qtvrGetQTVRInstance(&player, api().qtvrGetQTVRTrack(playing, 1), playing) != QuickTime::kNoErr)
				player = playing->vr();

			_playing->vr = player;
		}

		return _playing->vr;
	}

	// The movie shows or hides the bar of its controller. The controller of the SDK is the one of the
	// movie, except for a movie of QuickTime VR, whose controller is its own: that one is reached
	// through the movie
	void setControllerShown(bool shown) {
		Playing &playing = *_playing;

		if (!playing.controller && !playing.controllerTried && !vr()) {
			playing.controllerTried = true;
			playing.controller = api().newMovieController(playing.movie, movieBox(*playing.runtime, playing.movie),
			                                              shown ? 0 : QuickTime::Api::kMcNotVisible);

			if (playing.controller)
				return;
		}

		if (playing.controller)
			api().mcSetVisible(playing.controller, shown);
		else
			playing.movie->setControllerVisible(shown);
	}

	bool controllerShown() {
		if (_playing->controller)
			return api().mcGetVisible(_playing->controller) == 1;

		return _playing->movie->controllerVisible();
	}

	// The controller of the SDK of a movie that has one, for the releases from 3.0: they hand the
	// events of the host to the movie as the calls of the controller do. The earlier releases have a
	// message of the window system in place of the event, and the movie gets the event itself
	bool handleEvent(const Common::Event &event) {
		if (_playing->controller && !QuickTime::isLegacy(_playing->runtime->version()))
			return api().mcIsPlayerEvent(_playing->controller, event) == 1;

		return _playing->movie->handleEvent(event);
	}

	// The loop of the movie is a logic of its controller, which the actions of the controller set in
	// the releases from 3.0 (the flags of the time base are not used for it)
	void setLoop(QuickTime::LoopMode mode) {
		if (_playing->controller && !QuickTime::isLegacy(_playing->runtime->version())) {
			api().mcDoAction(_playing->controller, QuickTime::Api::kMcActionSetLoopIsPalindrome, (void *)(intptr)(mode == QuickTime::kLoopPalindrome));
			api().mcDoAction(_playing->controller, QuickTime::Api::kMcActionSetLooping, (void *)(intptr)(mode != QuickTime::kLoopNone));
		} else {
			_playing->movie->setLoop(mode);
		}
	}

	// The settings that a movie carries for its controller, in the releases from 3.0 (see applyMovieSettings)
	void setPlaySettings(bool selectionOnly, bool everyFrame) {
		if (_playing->controller && !QuickTime::isLegacy(_playing->runtime->version())) {
			api().mcDoAction(_playing->controller, QuickTime::Api::kMcActionSetPlaySelection, (void *)(intptr)selectionOnly);
			api().mcDoAction(_playing->controller, QuickTime::Api::kMcActionSetPlayEveryFrame, (void *)(intptr)everyFrame);
		}
	}

	// The number of the small button that an event presses, or -1
	int actionClicked(const Common::Event &event) {
		return event.type == Common::EVENT_LBUTTONDOWN ? _presenter.actionAt(event.mouse) : -1;
	}

	void status(const Common::String &text) { _presenter.status(text); }

	// Shows what the last picture and status line drew
	void present() { _presenter.present(); }

	// Draws the picture that the movie has now; it is 0 when there is none
	const Graphics::Surface *renderMovie() {
		QuickTime::Movie *playing = _playing->movie;
		const Graphics::Surface *frame = playing->render();

		if (playing->paletteChanged() && playing->palette())
			memcpy(_palette, playing->palette(), sizeof(_palette));

		// A movie without a picture has nothing to draw when its controller is hidden
		_emptyFrame = frame && !hasPixels(frame) && !_audioOnly;

		if (!hasPixels(frame)) {
			if (_audioOnly)
				_presenter.clearPicture();

			return nullptr;
		}

		_presenter.show(frame, _palette);
		return frame;
	}

	// Draws the next picture of the decoder; it is 0 when there is none
	const Graphics::Surface *decodeFrame() {
		QuickTime::Decoder *playing = _playing->decoder.get();
		const Graphics::Surface *frame = playing->decodeNextFrame();

		if (playing->hasDirtyPalette())
			memcpy(_palette, playing->getPalette(), sizeof(_palette));

		if (!hasPixels(frame))
			return nullptr;

		_presenter.show(frame, _palette);
		return frame;
	}

	// The last picture of the movie had no pixels: the release only opens it as an empty movie
	bool emptyFrame() const { return _emptyFrame; }

	// Closes a movie that turned out to be empty and says that it does not open
	void failEmpty() {
		close();
		_problem = "the movie is empty";
		showFailure();
	}

	// Draws the slider of the volume that the movie gives to the host over the screen, and when it
	// goes away or moves draws the screen and the picture again
	void showPopup() {
		QuickTime::Movie *movie = _playing->movie;
		QuickTime::PopupImage image;
		const bool up = hasBar() && movie->popupImage(image);

		if (_popupUp && (!up || image.rect != _popupRect)) {
			_presenter.repaint();
			renderMovie();
		}

		if (up)
			_presenter.drawImage(image.rect, image.pixels);

		_popupUp = up;
		_popupRect = image.rect;
	}

	// A click on one of the buttons asks for the new release, display or movie and opens the
	// session again with it. True when the event was a click on a button (it is not for the movie
	// then); the movie or the decoder that the caller took before may be gone
	bool handleButtonClick(const Common::Event &event) {
		if (event.type != Common::EVENT_LBUTTONDOWN)
			return false;

		const int button = _presenter.buttonAt(event.mouse);
		if (button < 0)
			return false;

		if ((!_playing && !_keepScreen) || !_presenter.buttonEnabled(button))
			return true;

		// Without a movie the choice is kept whatever happens, and the press tries to open it again
		const bool alive = _playing;
		const Choices before = choices();
		const Player beforePlayer = _player;

		if (alive)
			holdPlayback();

		bool chosen = false;

		switch (button) {
		case Presenter::kButtonRelease:
			chosen = chooseRelease();
			break;
		case Presenter::kButtonDisplay:
			chosen = chooseDisplay();
			break;
		case Presenter::kButtonApi:
			_player = _player == kPlayMovie ? kPlayDecoder : kPlayMovie;
			chosen = true;
			break;
		default:
			chosen = chooseMovie();
			break;
		}

		if (Engine::shouldQuit())
			return true;

		if (!chosen && !alive) {
			open();
			return true;
		}

		if (!chosen) {
			choices() = before;
			_player = beforePlayer;
			resumePlayback();
			return true;
		}

		if (open() != kOpened && alive) {
			choices() = before;
			_player = beforePlayer;
			_presenter.notice(_problem + ": nothing was changed");
			resumePlayback();
		}

		return true;
	}

private:
	void setButtons() {
		_presenter.setButton(Presenter::kButtonRelease, "Release", release().name, true);
		_presenter.setButton(Presenter::kButtonDisplay, "Display", displayEntry().shortName, true);
		_presenter.setButton(Presenter::kButtonMovie, "Movie", choices().movie.getName(), true);
		_presenter.setButton(Presenter::kButtonApi, "API", _player == kPlayMovie ? "Runtime" : "Decoder", !_fixedPlayer);
	}

	// The picture area says that the movie does not open, and the buttons stay to try another
	// choice
	void showFailure() {
		setButtons();
		_presenter.setActions(Common::StringArray(), Common::Array<bool>());
		_presenter.setNote("");

		if (_presenter.open(0, 0))
			_presenter.showMessage("This QuickTime version does not open this movie, try changing the runtime version");
	}

	OpenResult openPlaying(Playing &next) {
		next.model = display();
		QuickTime::Options options = chosenOptions(next.model);
		next.resolver.reset(new QuickTimeLegacy::FileDataRefResolver(choices().movie.getParent()));
		options.dataRefs = next.resolver.get();
		options.midi = _midi.driver();
		options.midiName = _midi.name();
		next.runtime.reset(createRuntime(release().version, options));

		if (!next.runtime) {
			_problem = Common::String::format("%s is not available in this build", release().name);
			return kUnavailable;
		}

		Common::SeekableReadStream *stream = choices().movie.createReadStream();
		if (!stream) {
			_problem = "the movie cannot be read";
			return kUnreadable;
		}

		if (_player == kPlayDecoder) {
			next.decoder.reset(new QuickTime::Decoder(next.runtime.get()));

			// The decoder takes the stream, also when the movie does not open
			if (next.decoder->loadStream(stream)) {
				if (next.decoder->movie())
					next.decoder->movie()->enableWiredActions(true);

				return kOpened;
			}
		} else {
			next.movie = next.runtime->openMovie(stream, DisposeAfterUse::YES);
			if (next.movie)
				next.movie->enableWiredActions(true);

			// The slider of the volume of the controller is drawn over the screen by the host
			if (next.movie && hasBar())
				next.movie->setPopupInSurface(false);

			if (next.movie && (!movieBox(*next.runtime, next.movie).isEmpty() || playsSound(*next.runtime, next.movie)))
				return kOpened;
		}

		_problem = Common::String::format("%s does not open this movie", release().name);
		return kUnavailable;
	}

	// A chooser is about to open over the picture: the movie waits for it, so that a choice that is
	// cancelled changes nothing
	void holdPlayback() {
		_held = false;

		if (_playing->decoder) {
			_playing->decoder->pauseVideo(true);
			_held = true;
		} else if (api().getMovieRate(_playing->movie) != 0 && !api().isMovieDone(_playing->movie)) {
			_heldRate = api().getMovieRate(_playing->movie);
			api().stopMovie(_playing->movie);
			_held = true;
		}
	}

	void resumePlayback() {
		if (!_held)
			return;

		_held = false;

		if (_playing->decoder)
			_playing->decoder->pauseVideo(false);
		else
			api().setMovieRate(_playing->movie, _heldRate);
	}

	// The bar of the controller or of QuickTime VR is there when the test plays the movie itself
	bool hasBar() const { return _withBar && _player == kPlayMovie; }

	Player _player;
	bool _withBar;
	bool _fixedPlayer;
	bool _keepScreen;
	bool _popupUp;
	bool _emptyFrame;
	bool _audioOnly;
	Common::Rect _popupRect;
	int _scaleNumerator;
	int _scaleDenominator;
	bool _held;
	QuickTime::Fixed _heldRate;
	uint _generation;
	Common::String _problem;
	byte _palette[256 * 3];
	Presenter _presenter;
	MidiDevice _midi; // before the playing, so that it is closed after the runtime
	Common::ScopedPtr<Playing> _playing;
	MovieSound _sound; // after the playing, so that the sound stops before the movie closes
};

enum PlayResult {
	kPlayFinished,
	kPlayStopped, // the user ended it
	kPlayUnavailable,
	kPlayFailed
};

/**
 * Opens the session of a playback; false when it cannot, and then `failure` is
 * what the playback ended with.
 */
bool openForPlayback(Session &session, PlayResult &failure) {
	const Session::OpenResult opened = session.open();

	if (opened == Session::kOpened)
		return true;

	failure = opened == Session::kUnreadable ? kPlayFailed : kPlayUnavailable;

	if (opened == Session::kUnavailable)
		Testsuite::logPrintf("Info! %s\n", session.problem().c_str());

	return false;
}

/**
 * Looks at the events: true when the user wants the playback to end. A click on a
 * button changes the session, and the playback sets the new movie up when it sees
 * its generation change.
 */
bool wantsToStop(Session &session) {
	Common::Event event;

	while (g_system->getEventManager()->pollEvent(event)) {
		if (session.handleButtonClick(event))
			break;

		if (event.type == Common::EVENT_KEYDOWN && event.kbd.keycode == Common::KEYCODE_ESCAPE)
			return true;
	}

	return Engine::shouldQuit();
}

/**
 * Plays with the calls that a host with its own loop makes: Runtime::task() and
 * Movie::render(). A timed playback (maxMillis) ends by itself, when the time is
 * over or the movie is; the other one waits for the user at the end of the movie,
 * who can play it again with another choice.
 */
PlayResult playWithRuntime(Session &session, uint32 maxMillis) {
	PlayResult failure = kPlayFinished;
	if (!openForPlayback(session, failure))
		return failure;

	uint generation = 0;
	uint32 begin = 0;
	uint shown = 0;

	for (;;) {
		if (wantsToStop(session))
			return kPlayStopped;

		if (generation != session.generation()) {
			generation = session.generation();
			session.api().startMovie(session.movie());
			begin = g_system->getMillis();
			shown = 0;
		}

		QuickTime::Movie *movie = session.movie();
		const bool done = session.api().isMovieDone(movie);

		if (done && maxMillis)
			break;

		session.api().moviesTask(nullptr, 0);

		if (movie->needsRender() || session.audioOnly()) {
			if (session.renderMovie())
				shown++;

			session.status(Common::String::format("%sTime %d of %d", session.audioOnly() ? "Audio only movie, " : "", (int)session.api().getMovieTime(movie, nullptr),
			                                      (int)session.api().getMovieDuration(movie)));
		}

		if (done)
			session.status("The movie has ended. Esc goes on; a button plays it again with another choice");

		session.present();

		if (maxMillis && g_system->getMillis() - begin > maxMillis)
			break;

		g_system->delayMillis(5);
	}

	// A movie without a picture shows none, and it plays
	return shown == 0 && !session.audioOnly() ? kPlayUnavailable : kPlayFinished;
}

/**
 * What to say about the way a playback ended; true when the test goes on to ask
 * the user.
 */
bool reportPlayback(const char *testName, PlayResult result, TestExitStatus &status) {
	switch (result) {
	case kPlayUnavailable:
		Testsuite::logPrintf("Info! Skipping test : %s, the library cannot do it yet\n", testName);
		status = kTestSkipped;
		return false;
	case kPlayFailed:
		Testsuite::logDetailedPrintf("%s: the movie could not be played\n", testName);
		status = kTestFailed;
		return false;
	default:
		return true;
	}
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testScaling() {
	if (!askSession("Testing the size of the movie", "The movie is played at half its size, at its size and at twice its size."))
		return kTestSkipped;

	static const int scales[][2] = {{1, 2}, {1, 1}, {2, 1}};

	for (uint i = 0; i < ARRAYSIZE(scales); i++) {
		Common::String info = Common::String::format("Next size: %d/%d.", scales[i][0], scales[i][1]);
		if (!Testsuite::handleInteractiveInput(info, "OK", "Stop", kOptionLeft))
			break;

		PlayResult result = kPlayFinished;

		{
			Session session(Session::kPlayMovie);
			session.fixPlayer();
			session.setScale(scales[i][0], scales[i][1]);
			result = playWithRuntime(session, 4000);
		}

		TestExitStatus status = kTestPassed;
		if (!reportPlayback("testScaling", result, status))
			return status;
	}

	if (!Testsuite::handleInteractiveInput("Did the three sizes look right?", "Yes", "No", kOptionLeft)) {
		Testsuite::logDetailedPrintf("QuickTime scaling failed\n");
		return kTestFailed;
	}

	return kTestPassed;
}

namespace {

const QuickTime::Fixed kRateNormal = 0x10000;

const char *loopName(QuickTime::LoopMode mode) {
	switch (mode) {
	case QuickTime::kLoopNormal:
		return "loop";
	case QuickTime::kLoopPalindrome:
		return "palindrome";
	default:
		return "no loop";
	}
}

// The next time that the movie has a picture to show: from QuickTime 3 the SDK call looks for the
// tracks with pictures; the earlier releases have no such call, and their movie does the search
QuickTime::TimeValue nextPictureTime(Session &session, uint32 flags, QuickTime::TimeValue from, QuickTime::Fixed rate, QuickTime::TimeValue *length) {
	QuickTime::Movie *movie = session.movie();

	if (QuickTime::isLegacy(session.runtime()->version()))
		return movie->nextInterestingTime(flags, from, rate, length);

	const QuickTime::OSType pictures = MKTAG('e', 'y', 'e', 's');
	QuickTime::TimeValue time = -1;
	session.api().getMovieNextInterestingTime(movie, (int16)flags, 1, &pictures, from, rate, &time, length);
	return time;
}

void seekToKeyFrame(Session &session, bool forward) {
	QuickTime::Movie *movie = session.movie();
	QuickTime::Api &api = session.api();
	QuickTime::TimeValue length = 0;
	QuickTime::Fixed rate = forward ? kRateNormal : -kRateNormal;
	QuickTime::TimeValue time = nextPictureTime(session, QuickTime::kNextTimeSyncSample, api.getMovieTime(movie, nullptr), rate, &length);

	if (time < 0)
		Testsuite::logDetailedPrintf("No key frame %s the time %d\n", forward ? "after" : "before", (int)api.getMovieTime(movie, nullptr));
	else
		api.setMovieTimeValue(movie, time);
}

struct ClockCase {
	const char *name;
	QuickTime::Fixed rate;
	QuickTime::LoopMode loop;
	bool segment; // the active segment is the middle half of the movie
	bool nearEnd; // starts a tenth of a second before the end that it runs towards, otherwise at the other end
};

const ClockCase kClockCases[] = {
	{"rate 1", kRateNormal, QuickTime::kLoopNone, false, false},
	{"rate 2", 2 * kRateNormal, QuickTime::kLoopNone, false, false},
	{"rate 1/2", kRateNormal / 2, QuickTime::kLoopNone, false, false},
	{"reverse", -kRateNormal, QuickTime::kLoopNone, false, false},
	{"loop", kRateNormal, QuickTime::kLoopNormal, false, true},
	{"palindrome", kRateNormal, QuickTime::kLoopPalindrome, false, true},
	{"palindrome in reverse", -kRateNormal, QuickTime::kLoopPalindrome, false, true},
	{"active segment", kRateNormal, QuickTime::kLoopNone, true, true},
	{"loop in the active segment", kRateNormal, QuickTime::kLoopNormal, true, true}
};

const uint kClockSteps = 6;
const uint kClockStepMillis = 100;

/**
 * Where a movie that plays as the QuickTime time base says is `elapsed` units
 * of time after it started at `start`, with `stepUnits` between two tasks.
 */
QuickTime::TimeValue expectedTime(const ClockCase &test, int64 low, int64 high, int64 start, int64 elapsedUnits, int64 stepUnits) {
	// In reverse the legacy releases are a unit short of the start at the first step (time 1 at 100
	// ms), so they turn round one step later
	if (QuickTime::isLegacy(release().version) && test.loop == QuickTime::kLoopPalindrome && test.rate < 0) {
		int64 untilStart = (start - low) * kRateNormal / -test.rate;
		if (elapsedUnits > untilStart)
			elapsedUnits = MAX<int64>(untilStart, elapsedUnits - stepUnits);
	}

	int64 position = start + elapsedUnits * test.rate / kRateNormal;
	int64 length = high - low;

	switch (test.loop) {
	case QuickTime::kLoopNormal: {
		int64 offset = (position - low) % length;
		return low + (offset < 0 ? offset + length : offset);
	}
	case QuickTime::kLoopPalindrome: {
		int64 offset = (position - low) % (2 * length);
		if (offset < 0)
			offset += 2 * length;
		return low + (offset > length ? 2 * length - offset : offset);
	}
	default:
		return CLIP<int64>(position, low, high);
	}
}

/**
 * Runs one case on a fresh movie and counts the times that the movie does not
 * have where it should. Returns -1 when it cannot run.
 */
int runClockCase(const ClockCase &test, const Common::FSNode &file, const MidiDevice &midi, int &compared) {
	ManualClock clock;
	QuickTimeLegacy::FileDataRefResolver resolver(file.getParent());
	QuickTime::Options options = chosenOptions(display());
	options.timeSource = &clock;
	options.dataRefs = &resolver;
	options.midi = midi.driver();
	options.midiName = midi.name();

	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(release().version, options));
	if (!runtime)
		return -1;

	Common::SeekableReadStream *stream = file.createReadStream();
	QuickTime::Movie *movie = stream ? runtime->openMovie(stream, DisposeAfterUse::YES) : 0;
	if (!movie)
		return -1;

	QuickTime::Api &api = runtime->api();
	QuickTime::TimeScale scale = api.getMovieTimeScale(movie);
	QuickTime::TimeValue duration = api.getMovieDuration(movie);
	QuickTime::TimeValue tenth = scale / 10;

	if (duration < 20 * tenth) {
		Testsuite::logPrintf("Info! The movie lasts less than two seconds: %s is not tried\n", test.name);
		runtime->closeMovie(movie);
		return -1;
	}

	QuickTime::TimeValue low = test.segment ? duration / 4 : 0;
	QuickTime::TimeValue high = test.segment ? duration / 4 + duration / 2 : duration;
	QuickTime::TimeValue start = test.nearEnd == (test.rate > 0) ? high - tenth : low + tenth;
	if (!test.nearEnd)
		start = test.rate > 0 ? low : high;

	// The movie has no controller here and the loop is the movie's own, not the flags of its time base
	movie->setLoop(test.loop);
	if (test.segment)
		api.setMovieActiveSegment(movie, low, high - low);
	api.setMovieTimeValue(movie, start);
	api.setMovieActive(movie, true);
	api.setMovieRate(movie, test.rate);
	api.moviesTask(movie, 0); // the first call after the start has its own rules

	int wrong = 0;
	for (uint step = 1; step <= kClockSteps; step++) {
		clock.advance(kClockStepMillis);
		api.moviesTask(nullptr, 0);

		int64 elapsedUnits = (int64)step * kClockStepMillis * scale / 1000;
		QuickTime::TimeValue expected = expectedTime(test, low, high, start, elapsedUnits, (int64)kClockStepMillis * scale / 1000);
		QuickTime::TimeValue found = api.getMovieTime(movie, nullptr);
		bool same = ABS(found - expected) <= 2;

		Testsuite::logDetailedPrintf("%s, %d ms: time %d, expected %d%s\n", test.name, (int)(step * kClockStepMillis), (int)found, (int)expected,
		                             same ? "" : " (differs)");
		compared++;
		if (!same)
			wrong++;
	}

	runtime->closeMovie(movie);
	return wrong;
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testPlaybackClock() {
	if (!automaticMovie()) {
		Testsuite::logPrintf("Info! Skipping test : testPlaybackClock, there is no movie to play\n");
		return kTestSkipped;
	}

	int compared = 0;
	int wrong = 0;
	int ran = 0;

	MidiDevice midi;

	for (uint i = 0; i < ARRAYSIZE(kClockCases); i++) {
		int result = runClockCase(kClockCases[i], choices().movie, midi, compared);
		if (result < 0)
			continue;

		ran++;
		wrong += result;
	}

	if (ran == 0) {
		Testsuite::logPrintf("Info! Skipping test : testPlaybackClock, the library cannot do it yet\n");
		return kTestSkipped;
	}

	Testsuite::logPrintf("Info! %s: %d cases, %d times compared, %d differ\n", release().name, ran, compared, wrong);
	return wrong == 0 ? kTestPassed : kTestFailed;
}

namespace {

const int16 kTestSelector = 5;
const QuickTime::ComponentResult kTestAnswer = 4242;

/**
 * A decompressor of the test: it answers one selector and counts what the
 * manager asks of it.
 */
class TestComponent : public QuickTime::Component {
public:
	explicit TestComponent(QuickTime::ComponentResult registerAnswer = QuickTime::kNoErr) : opened(0), closed(0), registerMessages(0),
			_registerAnswer(registerAnswer) {}

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override {
		opened++;
		return QuickTime::kNoErr;
	}
	void close(QuickTime::ComponentInstance *instance) override { closed++; }
	QuickTime::ComponentResult onRegister(QuickTime::ComponentID id) override {
		registerMessages++;
		return _registerAnswer;
	}
	bool canDo(int16 selector) const override { return selector == kTestSelector; }
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override {
		return selector == kTestSelector ? kTestAnswer : QuickTime::kBadComponentSelector;
	}

	int opened;
	int closed;
	int registerMessages;

private:
	QuickTime::ComponentResult _registerAnswer;
};

/**
 * The results of a series of checks; what the library cannot do is counted
 * apart from what it does wrong.
 */
class CheckList {
public:
	CheckList() : _passed(0), _failed(0), _unavailable(0) {}

	void expect(const Common::String &what, bool condition) {
		if (condition) {
			_passed++;
		} else {
			_failed++;
			Testsuite::logPrintf("Failed: %s\n", what.c_str());
		}
	}

	void unavailable(const Common::String &what) {
		_unavailable++;
		Testsuite::logPrintf("Not available: %s\n", what.c_str());
	}

	int passed() const { return _passed; }
	int failed() const { return _failed; }
	int unavailableCount() const { return _unavailable; }

private:
	int _passed;
	int _failed;
	int _unavailable;
};

QuickTime::ComponentDescription describeTestComponent(QuickTime::OSType subType, QuickTime::OSType manufacturer, uint32 flags = 0) {
	return QuickTime::ComponentDescription(MKTAG('d', 'c', 'm', 'p'), subType, manufacturer, flags);
}

// Registers a component of the test under a description
QuickTime::ComponentID registerTestComponent(QuickTime::Api &api, const QuickTime::ComponentDescription &description, const QuickTime::ComponentInfo &info,
                                             TestComponent *component) {
	return api.registerComponent(&description, component, 0, info);
}

// A call of the component that the instance answers. From QuickTime 3 it is the call that hands a
// call to an instance; the Component Manager of the earlier releases answers nothing to that one
// and the call goes to the manager directly
QuickTime::ComponentResult callTestComponent(QuickTime::Runtime &runtime, QuickTime::ComponentInstance *instance, int16 selector) {
	if (QuickTime::isLegacy(runtime.version()))
		return runtime.components().call(instance, selector, nullptr);

	return runtime.api().delegateComponentCall(selector, nullptr, instance);
}

void checkComponents(const ReleaseEntry &entry, CheckList &checks) {
	QuickTime::Options options;
	options.display = QuickTime::DisplayModel::truecolor32();
	Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(entry.version, options));

	if (!runtime) {
		checks.unavailable(Common::String::format("%s: the runtime", entry.name));
		return;
	}

	Common::String name = entry.name;
	QuickTime::Api &api = runtime->api();
	const QuickTime::OSType kLow = MKTAG('t', 's', 't', '0');
	const QuickTime::OSType kHigh = MKTAG('t', 's', 't', '1');
	const QuickTime::ComponentDescription anyDecompressor = describeTestComponent(0, 0);
	QuickTime::ComponentInfo info;
	info.name = "Test decompressor";

	TestComponent a, b, c;
	const QuickTime::ComponentDescription descriptionA = describeTestComponent(kHigh, MKTAG('A', 'A', 'A', 'A'));
	const QuickTime::ComponentDescription descriptionB = describeTestComponent(kHigh, MKTAG('B', 'B', 'B', 'B'));
	const QuickTime::ComponentDescription descriptionC = describeTestComponent(kLow, MKTAG('C', 'C', 'C', 'C'));
	int32 before = api.countComponents(&anyDecompressor);
	QuickTime::ComponentID idA = registerTestComponent(api, descriptionA, info, &a);
	QuickTime::ComponentID idB = registerTestComponent(api, descriptionB, info, &b);
	QuickTime::ComponentID idC = registerTestComponent(api, descriptionC, info, &c);

	if (!idA || !idB || !idC) {
		checks.unavailable(name + ": registration of components");
		return;
	}

	const QuickTime::ComponentDescription highSubtype = describeTestComponent(kHigh, 0);
	const QuickTime::ComponentDescription manufacturerB = describeTestComponent(kHigh, MKTAG('B', 'B', 'B', 'B'));
	const QuickTime::ComponentDescription manufacturerZ = describeTestComponent(kHigh, MKTAG('Z', 'Z', 'Z', 'Z'));
	checks.expect(name + ": the ids of three registrations differ", idA != idB && idA != idC && idB != idC);
	checks.expect(name + ": count of the type", api.countComponents(&anyDecompressor) == before + 3);
	checks.expect(name + ": count of a subtype", api.countComponents(&highSubtype) == 2);
	checks.expect(name + ": count with a manufacturer", api.countComponents(&manufacturerB) == 1);
	checks.expect(name + ": a missing manufacturer", api.countComponents(&manufacturerZ) == 0);

	// FindNext walks the list in the order of type, subtype and manufacturer, not in the order of
	// registration
	Common::Array<QuickTime::ComponentID> order;
	uint guard = 0;
	for (QuickTime::ComponentID id = api.findNextComponent(0, &anyDecompressor); id != 0 && guard < 100000;
	     id = api.findNextComponent(id, &anyDecompressor), guard++) {
		if (id == idA || id == idB || id == idC)
			order.push_back(id);
	}
	checks.expect(name + ": order of the enumeration", order.size() == 3 && order[0] == idC && order[1] == idA && order[2] == idB);

	QuickTime::ComponentDescription found;
	Common::String foundName;
	checks.expect(name + ": description of a component", api.getComponentInfo(idA, &found, &foundName) == QuickTime::kNoErr && found.type == MKTAG('d', 'c', 'm', 'p') &&
	              found.subType == kHigh && found.manufacturer == MKTAG('A', 'A', 'A', 'A') && foundName == info.name);

	QuickTime::ComponentInstance *instance = api.openComponent(idA);
	if (!instance) {
		checks.unavailable(name + ": opening a component");
	} else {
		checks.expect(name + ": the open message", a.opened == 1 && api.countComponentInstances(idA) == 1);
		checks.expect(name + ": CanDo of a selector of the component", api.componentFunctionImplemented(instance, kTestSelector) != 0);
		checks.expect(name + ": CanDo of another selector", api.componentFunctionImplemented(instance, 77) == 0);
		checks.expect(name + ": a call reaches the component", callTestComponent(*runtime, instance, kTestSelector) == kTestAnswer);
		checks.expect(name + ": a selector the component does not have", callTestComponent(*runtime, instance, 77) == QuickTime::kBadComponentSelector);
		checks.expect(name + ": unregistering a component that is open", api.unregisterComponent(idA) == QuickTime::kValidInstancesExist);
		checks.expect(name + ": closing the instance", api.closeComponent(instance) == QuickTime::kNoErr && a.closed == 1);
	}

	checks.expect(name + ": a call on no instance", callTestComponent(*runtime, nullptr, kTestSelector) == QuickTime::kBadComponentInstance);
	checks.expect(name + ": unregistering", api.unregisterComponent(idA) == QuickTime::kNoErr && api.countComponents(&anyDecompressor) == before + 2);
	checks.expect(name + ": unregistering twice", api.unregisterComponent(idA) == QuickTime::kInvalidComponentID);
	checks.expect(name + ": description of a component that is gone", api.getComponentInfo(idA, &found, &foundName) != QuickTime::kNoErr);

	// The Register message: a component that asks for it can refuse to stay
	TestComponent watcher, refuser(QuickTime::kComponentDontRegister);
	const QuickTime::ComponentDescription descriptionWatcher = describeTestComponent(MKTAG('t', 's', 't', '2'), MKTAG('W', 'W', 'W', 'W'),
	                                                                                 QuickTime::kComponentWantsRegisterMessage);
	const QuickTime::ComponentDescription descriptionRefuser = describeTestComponent(MKTAG('t', 's', 't', '3'), MKTAG('R', 'R', 'R', 'R'),
	                                                                                 QuickTime::kComponentWantsRegisterMessage);
	QuickTime::ComponentID idWatcher = registerTestComponent(api, descriptionWatcher, info, &watcher);
	checks.expect(name + ": the register message", idWatcher != 0 && watcher.registerMessages == 1);
	checks.expect(name + ": a component that refuses to register", registerTestComponent(api, descriptionRefuser, info, &refuser) == 0 && refuser.registerMessages == 1);

	// None of them is open: unregistering is all that closing and unregistering would do
	api.unregisterComponent(idB);
	api.unregisterComponent(idC);
	if (idWatcher)
		api.unregisterComponent(idWatcher);
	checks.expect(name + ": the list is as it was", api.countComponents(&anyDecompressor) == before);
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testComponents() {
	CheckList checks;

	for (uint i = 0; i < ARRAYSIZE(kReleases); i++)
		checkComponents(kReleases[i], checks);

	Testsuite::logPrintf("Info! Components: %d checks passed, %d failed, %d not available\n", checks.passed(), checks.failed(), checks.unavailableCount());

	if (checks.failed() != 0)
		return kTestFailed;

	return checks.passed() == 0 ? kTestSkipped : kTestPassed;
}

namespace {

Common::String vrStatus(Session &session) {
	QuickTime::Api &api = session.api();
	QuickTimeVr::Player *player = session.vr();
	QuickTimeVr::CursorRef cursor = player->cursor();
	const char *kind = api.qtvrGetNodeType(player, QuickTimeVr::kNodeIdCurrent) == QuickTimeVr::kNodeObject ? "object" : "panorama";
	const Common::String pointer = cursor.arrow ? Common::String("the arrow") : Common::String::format("cursor %d", (int)cursor.resourceId);

	return Common::String::format("node %u (%s of %u), pan %.1f, tilt %.1f, field of view %.1f, %s", (unsigned)api.qtvrGetCurrentNodeID(player), kind,
	                              (unsigned)player->nodeCount(), api.qtvrGetPanAngle(player), api.qtvrGetTiltAngle(player),
	                              api.qtvrGetFieldOfView(player), pointer.c_str());
}

// Go to a node by its place in the table of the nodes; the view of the node is shown when it is
// entered
void vrGoToNode(Session &session, int step) {
	QuickTime::Api &api = session.api();
	QuickTimeVr::Player *player = session.vr();

	if (player->nodeCount() == 0)
		return;

	uint current = 0;
	for (uint i = 0; i < player->nodeCount(); i++) {
		if (player->nodeIdAt(i) == api.qtvrGetCurrentNodeID(player))
			current = i;
	}

	const uint next = (current + player->nodeCount() + step) % player->nodeCount();
	api.qtvrGoToNodeID(player, player->nodeIdAt(next));
	api.qtvrUpdate(player, QuickTimeVr::kImagingStatic);
}

} // End of anonymous namespace

namespace {

// The controls of the player that are not in the movie itself
struct PlayerState {
	QuickTime::LoopMode loop;
	bool segment;
	QuickTime::Fixed rate; // the rate that Space or a new movie starts with
	bool muted;
	int16 movieVolume; // the volume that the movie had before it was muted
	bool controllerShown;
	int volume;        // of the decoder
	int balance;

	PlayerState() : loop(QuickTime::kLoopNone), segment(false), rate(kRateNormal), muted(false), movieVolume(0x100), controllerShown(true),
			volume(Audio::Mixer::kMaxChannelVolume), balance(0) {}
};

enum PlayerAction {
	kActionNone,
	kActionReverse,
	kActionRate,
	kActionRate1,
	kActionRate2,
	kActionRateHalf,
	kActionLoop,
	kActionSegment,
	kActionPrevKey,
	kActionNextKey,
	kActionNextTime,
	kActionPreroll,
	kActionMute,
	kActionController,
	kActionPrevNode,
	kActionNextNode,
	kActionBack,
	kActionDefault,
	kActionVolumeUp,
	kActionVolumeDown,
	kActionBalanceLeft,
	kActionBalanceRight,
	kActionPause,
	kActionReplay
};

const char *actionName(PlayerAction action) {
	switch (action) {
	case kActionReverse:
		return "Reverse";
	case kActionRate:
		return "Rate";
	case kActionRate1:
		return "Rate 1";
	case kActionRate2:
		return "Rate 2";
	case kActionRateHalf:
		return "Rate 1/2";
	case kActionLoop:
		return "Loop";
	case kActionSegment:
		return "Segment";
	case kActionPrevKey:
		return "Previous key frame";
	case kActionNextKey:
		return "Next key frame";
	case kActionNextTime:
		return "Next time";
	case kActionPreroll:
		return "Preroll";
	case kActionMute:
		return "Mute";
	case kActionController:
		return "Controller";
	case kActionPrevNode:
		return "Previous node";
	case kActionNextNode:
		return "Next node";
	case kActionBack:
		return "Back";
	case kActionDefault:
		return "Default view";
	case kActionVolumeUp:
		return "Volume up";
	case kActionVolumeDown:
		return "Volume down";
	case kActionBalanceLeft:
		return "Balance left";
	case kActionBalanceRight:
		return "Balance right";
	case kActionPause:
		return "Pause";
	case kActionReplay:
		return "Replay";
	default:
		return "";
	}
}

// What a small button says, with the state that it changes; on says that a toggle is on
Common::String actionLabel(Session &session, const PlayerState &state, PlayerAction action, bool &on) {
	QuickTime::Movie *movie = session.movie();
	const QuickTime::Fixed movieRate = movie ? session.api().getMovieRate(movie) : 0;
	const QuickTime::Fixed rate = movieRate != 0 ? movieRate : state.rate;
	const QuickTime::Fixed speed = ABS(state.rate);
	const char *speedName = speed == kRateNormal ? "1x" : (speed == 2 * kRateNormal ? "2x" : "1/2x");
	on = false;

	switch (action) {
	case kActionReverse:
		on = rate < 0;
		return "Reverse [R]";
	case kActionRate:
		return Common::String("Rate: ") + speedName + " [1-3]";
	case kActionLoop:
		on = state.loop != QuickTime::kLoopNone;
		return state.loop == QuickTime::kLoopNormal ? "Loop: normal [L]" : (state.loop == QuickTime::kLoopPalindrome ? "Loop: palindrome" : "Loop: none [L]");
	case kActionSegment:
		on = state.segment;
		return state.segment ? "Segment: half [S]" : "Segment: all [S]";
	case kActionPrevKey:
		return "Prev key [J]";
	case kActionNextKey:
		return "Next key [K]";
	case kActionNextTime:
		return "Next time [N]";
	case kActionPreroll:
		return "Preroll [P]";
	case kActionMute:
		on = state.muted;
		return "Mute [M]";
	case kActionController:
		on = state.controllerShown;
		return state.controllerShown ? "Hide controls [H]" : "Show controls [H]";
	case kActionPrevNode:
		return "Prev node [P]";
	case kActionNextNode:
		return "Next node [N]";
	case kActionBack:
		return "Back [B]";
	case kActionDefault:
		return "Default view [D]";
	case kActionVolumeUp:
		return Common::String::format("Volume + (%d)", state.volume);
	case kActionVolumeDown:
		return Common::String::format("Volume - (%d)", state.volume);
	case kActionBalanceLeft:
		return Common::String::format("Balance < (%d)", state.balance);
	case kActionBalanceRight:
		return Common::String::format("Balance > (%d)", state.balance);
	case kActionPause:
		on = session.decoder() && session.decoder()->isPaused();
		return "Pause [P]";
	case kActionReplay:
		return "Replay [R]";
	default:
		return actionName(action);
	}
}

// The keys that stand for the buttons
PlayerAction keyAction(Common::KeyCode key, bool decoder, bool vr) {
	switch (key) {
	case Common::KEYCODE_1:
		return kActionRate1;
	case Common::KEYCODE_2:
		return kActionRate2;
	case Common::KEYCODE_3:
		return kActionRateHalf;
	case Common::KEYCODE_m:
		return kActionMute;
	default:
		break;
	}

	if (decoder) {
		switch (key) {
		case Common::KEYCODE_UP:
			return kActionVolumeUp;
		case Common::KEYCODE_DOWN:
			return kActionVolumeDown;
		case Common::KEYCODE_LEFT:
			return kActionBalanceLeft;
		case Common::KEYCODE_RIGHT:
			return kActionBalanceRight;
		case Common::KEYCODE_p:
			return kActionPause;
		case Common::KEYCODE_r:
			return kActionReplay;
		default:
			return kActionNone;
		}
	}

	switch (key) {
	case Common::KEYCODE_r:
		return kActionReverse;
	case Common::KEYCODE_l:
		return kActionLoop;
	case Common::KEYCODE_s:
		return kActionSegment;
	case Common::KEYCODE_k:
		return kActionNextKey;
	case Common::KEYCODE_j:
		return kActionPrevKey;
	case Common::KEYCODE_h:
		return kActionController;
	case Common::KEYCODE_n:
		return vr ? kActionNextNode : kActionNextTime;
	case Common::KEYCODE_p:
		return vr ? kActionPrevNode : kActionPreroll;
	case Common::KEYCODE_b:
		return vr ? kActionBack : kActionNone;
	case Common::KEYCODE_d:
		return vr ? kActionDefault : kActionNone;
	default:
		return kActionNone;
	}
}

// The rate after 1 is 2, then 1/2, then 1 again, in the direction that it has
QuickTime::Fixed nextRate(QuickTime::Fixed rate) {
	const QuickTime::Fixed speed = ABS(rate);
	const QuickTime::Fixed next = speed == kRateNormal ? 2 * kRateNormal : (speed == 2 * kRateNormal ? kRateNormal / 2 : kRateNormal);
	return rate < 0 ? -next : next;
}

// The rate of a movie that is stopped is the one that it will start with
void setRateKeepingState(Session &session, PlayerState &state, QuickTime::Fixed rate) {
	state.rate = rate;

	if (session.api().getMovieRate(session.movie()) != 0)
		session.api().setMovieRate(session.movie(), rate);
}

void movieAction(Session &session, PlayerState &state, PlayerAction action) {
	QuickTime::Movie *movie = session.movie();
	QuickTime::Api &api = session.api();
	const QuickTime::TimeValue duration = api.getMovieDuration(movie);
	QuickTime::TimeValue length = 0;
	QuickTimeVr::Player *player = session.vr();

	switch (action) {
	case kActionReverse: {
		// The direction changes at the same speed; a stopped movie will start the other way
		const QuickTime::Fixed movieRate = api.getMovieRate(movie);
		setRateKeepingState(session, state, -(movieRate != 0 ? movieRate : state.rate));
		break;
	}
	case kActionRate:
		setRateKeepingState(session, state, nextRate(state.rate));
		break;
	case kActionRate1:
		setRateKeepingState(session, state, kRateNormal);
		break;
	case kActionRate2:
		setRateKeepingState(session, state, 2 * kRateNormal);
		break;
	case kActionRateHalf:
		setRateKeepingState(session, state, kRateNormal / 2);
		break;
	case kActionLoop:
		state.loop = (QuickTime::LoopMode)((state.loop + 1) % 3);
		session.setLoop(state.loop);
		break;
	case kActionSegment:
		state.segment = !state.segment;
		if (state.segment)
			api.setMovieActiveSegment(movie, duration / 3, duration / 3);
		else
			api.setMovieActiveSegment(movie, 0, duration);
		break;
	case kActionPrevKey:
		seekToKeyFrame(session, false);
		break;
	case kActionNextKey:
		seekToKeyFrame(session, true);
		break;
	case kActionNextTime:
		Testsuite::logPrintf("Next interesting time after %d: %d\n", (int)api.getMovieTime(movie, nullptr),
		                     (int)nextPictureTime(session, QuickTime::kNextTimeMediaSample, api.getMovieTime(movie, nullptr), kRateNormal, &length));
		break;
	case kActionPreroll:
		api.prerollMovie(movie, api.getMovieTime(movie, nullptr), state.rate);
		break;
	case kActionMute:
		state.muted = !state.muted;

		if (state.muted) {
			state.movieVolume = api.getMovieVolume(movie);
			api.setMovieVolume(movie, 0);
		} else {
			api.setMovieVolume(movie, state.movieVolume);
		}
		break;
	case kActionController:
		state.controllerShown = !session.controllerShown();
		session.setControllerShown(state.controllerShown);
		break;
	case kActionPrevNode:
		if (player)
			vrGoToNode(session, -1);
		break;
	case kActionNextNode:
		if (player)
			vrGoToNode(session, 1);
		break;
	case kActionBack:
		if (player) {
			api.qtvrGoToNodeID(player, QuickTimeVr::kNodeIdBack);
			api.qtvrUpdate(player, QuickTimeVr::kImagingStatic);
		}
		break;
	case kActionDefault:
		if (player) {
			api.qtvrShowDefaultView(player);
			api.qtvrUpdate(player, QuickTimeVr::kImagingStatic);
		}
		break;
	default:
		break;
	}
}

void decoderAction(QuickTime::Decoder *decoder, PlayerState &state, PlayerAction action) {
	switch (action) {
	case kActionVolumeUp:
		state.volume = MIN<int>(state.volume + 15, Audio::Mixer::kMaxChannelVolume);
		break;
	case kActionVolumeDown:
		state.volume = MAX<int>(state.volume - 15, 0);
		break;
	case kActionBalanceLeft:
		state.balance = MAX(state.balance - 16, -127);
		break;
	case kActionBalanceRight:
		state.balance = MIN(state.balance + 16, 127);
		break;
	case kActionMute:
		state.muted = !state.muted;
		break;
	case kActionPause:
		decoder->pauseVideo(!decoder->isPaused());
		break;
	case kActionReplay:
		decoder->rewind();
		break;
	case kActionRate:
		state.rate = nextRate(state.rate);
		decoder->setRate(Common::Rational(state.rate, kRateNormal));
		break;
	case kActionRate1:
		state.rate = kRateNormal;
		decoder->setRate(Common::Rational(state.rate, kRateNormal));
		break;
	case kActionRate2:
		state.rate = 2 * kRateNormal;
		decoder->setRate(Common::Rational(state.rate, kRateNormal));
		break;
	case kActionRateHalf:
		state.rate = kRateNormal / 2;
		decoder->setRate(Common::Rational(state.rate, kRateNormal));
		break;
	default:
		break;
	}

	decoder->setVolume(state.muted ? 0 : state.volume);
	decoder->setBalance(state.balance);
}

// How long the parts of a pass of the loop of the player took, in milliseconds
struct PassTimes {
	uint32 task;
	uint32 render;
	uint32 show;
	uint32 status;
	uint32 delay;
	uint32 total;

	PassTimes() : task(0), render(0), show(0), status(0), delay(0), total(0) {}
};

const uint kPassRing = 20;
const uint32 kSlowPass = 40;

// The time since the mark, which is moved to now
uint32 lap(uint32 &mark) {
	const uint32 now = g_system->getMillis();
	const uint32 elapsed = now - mark;
	mark = now;
	return elapsed;
}

// Keeps the last passes and writes a line for a pass that is slow and for the one where the movie
// wraps round, with the longest of the passes before it
void notePass(PassTimes *ring, uint &count, const PassTimes &pass, bool wrapped, int timeBefore, int timeAfter, QuickTime::Fixed rate) {
	ring[count % kPassRing] = pass;
	count++;

	if (wrapped) {
		const PassTimes *longest = &ring[(count - 1) % kPassRing];

		for (uint i = 1; i <= 10 && i <= count; i++) {
			const PassTimes &other = ring[(count - i) % kPassRing];

			if (other.total > longest->total)
				longest = &other;
		}

		Testsuite::logDetailedPrintf("Info! wrap: time %d -> %d, rate %.2f, the longest of the last 10 passes %u ms (task %u, render %u, show %u, status %u), "
		                             "the pass of the wrap itself %u ms\n", timeBefore, timeAfter, rate / 65536.0, (unsigned)longest->total,
		                             (unsigned)longest->task, (unsigned)longest->render, (unsigned)longest->show, (unsigned)longest->status,
		                             (unsigned)pass.total);
	}

	if (pass.total > kSlowPass)
		Testsuite::logDetailedPrintf("Info! slow pass: %u ms (task %u, render %u, show %u, status %u)\n", (unsigned)pass.total, (unsigned)pass.task,
		                             (unsigned)pass.render, (unsigned)pass.show, (unsigned)pass.status);
}

QuickTime::Fixed playerRate(Session &session) {
	if (session.decoder())
		return (session.decoder()->getRate() * kRateNormal).toInt();

	return session.api().getMovieRate(session.movie());
}

int playerTime(Session &session) {
	return session.decoder() ? (int)session.decoder()->getTime() : (int)session.api().getMovieTime(session.movie(), nullptr);
}

// A button or a key acts on the movie or on the decoder; it is written to the log with the rate and
// the time before and after it
void doAction(Session &session, PlayerState &state, PlayerAction action, const char *how) {
	const QuickTime::Fixed rateBefore = playerRate(session);
	const int timeBefore = playerTime(session);

	if (session.decoder())
		decoderAction(session.decoder(), state, action);
	else
		movieAction(session, state, action);

	Testsuite::logDetailedPrintf("Info! %s %s: rate %.2f -> %.2f, time %d -> %d, loop %s\n", how, actionName(action), rateBefore / 65536.0,
	                             playerRate(session) / 65536.0, timeBefore, playerTime(session), loopName(state.loop));
}

// A movie carries settings in its user data that the player of the original applies when it opens
// the movie: 'LOOP' turns the loop on (a byte that is not zero makes it a palindrome loop; from 3.0 the
// item is read as a long, and a movie without it does not loop), and from 3.0 'SelO' plays the
// selection only and 'AllF' plays every frame. A movie of 2.12 keeps only its first sound track on
QuickTime::LoopMode movieSettingsLoop(Session &session, QuickTime::LoopMode current, bool &selectionOnly, bool &everyFrame) {
	QuickTime::Api &api = session.api();
	const QuickTime::UserDataView userData = api.getMovieUserData(session.movie());
	const QuickTime::Version version = session.runtime()->version();
	Common::Array<byte> item;
	QuickTime::LoopMode mode = current;

	if (QuickTime::isLegacy(version)) {
		if (api.countUserDataType(userData, MKTAG('L', 'O', 'O', 'P')) > 0) {
			mode = QuickTime::kLoopNormal;

			if (api.getUserData(userData, &item, MKTAG('L', 'O', 'O', 'P'), 1) == QuickTime::kNoErr) {
				for (uint i = 0; i < item.size(); i++) {
					if (item[i] != 0)
						mode = QuickTime::kLoopPalindrome;
				}
			}
		}

		return mode;
	}

	mode = QuickTime::kLoopNone;

	if (api.getUserData(userData, &item, MKTAG('L', 'O', 'O', 'P'), 1) == QuickTime::kNoErr)
		mode = item.size() >= 4 && READ_UINT32(item.data()) != 0 ? QuickTime::kLoopPalindrome : QuickTime::kLoopNormal;

	item.clear();
	selectionOnly = api.getUserData(userData, &item, MKTAG('S', 'e', 'l', 'O'), 1) == QuickTime::kNoErr && !item.empty() && item[0] != 0;
	item.clear();
	everyFrame = api.getUserData(userData, &item, MKTAG('A', 'l', 'l', 'F'), 1) == QuickTime::kNoErr && !item.empty() && item[0] != 0;
	return mode;
}

void enableFirstSoundTrackOnly(Session &session) {
	QuickTime::Api &api = session.api();
	QuickTime::Movie *movie = session.movie();
	const QuickTime::OSType sound = MKTAG('s', 'o', 'u', 'n');

	for (int32 index = 1; index <= api.getMovieTrackCount(movie); index++) {
		QuickTime::Track *track = api.getMovieIndTrackType(movie, index, sound, 1);

		if (!track)
			break;

		api.setTrackEnabled(track, false);
	}

	QuickTime::Track *first = api.getMovieIndTrackType(movie, 1, sound, 1);

	if (first)
		api.setTrackEnabled(first, true);
}

// A new movie or decoder starts with the controls as the last one had them, and the small buttons
// are the ones of the API
void beginPlayer(Session &session, PlayerState &state, Common::Array<PlayerAction> &actions) {
	actions.clear();
	QuickTime::Decoder *decoder = session.decoder();

	if (decoder) {
		state.rate = ABS(state.rate);
		decoder->start();
		decoder->setRate(Common::Rational(state.rate, kRateNormal));
		decoder->setVolume(state.muted ? 0 : state.volume);
		decoder->setBalance(state.balance);

		static const PlayerAction list[] = {kActionVolumeUp, kActionVolumeDown, kActionBalanceLeft, kActionBalanceRight, kActionMute,
		                                    kActionPause, kActionRate, kActionReplay};
		for (uint i = 0; i < ARRAYSIZE(list); i++)
			actions.push_back(list[i]);
	} else {
		QuickTime::Movie *movie = session.movie();
		QuickTime::Api &api = session.api();
		bool selectionOnly = false;
		bool everyFrame = false;

		state.loop = movieSettingsLoop(session, state.loop, selectionOnly, everyFrame);

		if (session.runtime()->version() == QuickTime::kVersion2_12)
			enableFirstSoundTrackOnly(session);

		// The movie has no controller yet: its loop is set on it
		if (state.loop != QuickTime::kLoopNone)
			movie->setLoop(state.loop);

		if (state.segment)
			api.setMovieActiveSegment(movie, api.getMovieDuration(movie) / 3, api.getMovieDuration(movie) / 3);

		if (state.muted) {
			state.movieVolume = api.getMovieVolume(movie);
			api.setMovieVolume(movie, 0);
		}

		// Showing the controller switches the keys of QuickTime VR on
		session.setControllerShown(state.controllerShown);
		session.setPlaySettings(selectionOnly, everyFrame);

		if (state.loop != QuickTime::kLoopNone)
			session.setLoop(state.loop);

		api.setMovieActive(movie, true);

		static const PlayerAction list[] = {kActionReverse, kActionRate, kActionLoop, kActionSegment, kActionPrevKey, kActionNextKey,
		                                    kActionNextTime, kActionPreroll, kActionMute, kActionController};
		static const PlayerAction vrList[] = {kActionPrevNode, kActionNextNode, kActionBack, kActionDefault};
		for (uint i = 0; i < ARRAYSIZE(list); i++)
			actions.push_back(list[i]);

		if (session.vr()) {
			for (uint i = 0; i < ARRAYSIZE(vrList); i++)
				actions.push_back(vrList[i]);
		}
	}

}

// The small buttons say the state of what they change, and a toggle that is on is lighter
void showActions(Session &session, const PlayerState &state, const Common::Array<PlayerAction> &actions) {
	Common::StringArray labels;
	Common::Array<bool> on;

	for (uint i = 0; i < actions.size(); i++) {
		bool isOn = false;
		labels.push_back(actionLabel(session, state, actions[i], isOn));
		on.push_back(isOn);
	}

	session.presenter().setActions(labels, on);
}

Common::String playerStatusText(Session &session, const PlayerState &state) {
	const char *segment = state.segment ? "on" : "off";

	if (QuickTime::Decoder *decoder = session.decoder()) {
		const Common::Rational rate = decoder->getRate();
		return Common::String::format("Decoder, rate %.2f, time %d of %d ms, no loop, segment off, volume %d%s%s",
		                              (double)rate.getNumerator() / rate.getDenominator(), (int)decoder->getTime(), (int)decoder->getDuration().msecs(),
		                              state.muted ? 0 : state.volume, state.muted ? " (muted)" : "", decoder->isPaused() ? ", paused" : "");
	}

	QuickTime::Movie *movie = session.movie();
	QuickTime::Api &api = session.api();
	const int volume = state.muted ? 0 : api.getMovieVolume(movie) * 100 / 256;

	if (session.vr())
		return Common::String::format("Runtime, volume %d%%, %s", volume, vrStatus(session).c_str());

	const QuickTime::Fixed movieRate = api.getMovieRate(movie);
	Common::String rate = Common::String::format("rate %.2f", movieRate / 65536.0);
	if (movieRate == 0)
		rate += Common::String::format(" (starts at %.2f)", state.rate / 65536.0);

	return Common::String::format("Runtime, %s, time %d of %d, %s, segment %s, volume %d%%%s", rate.c_str(), (int)api.getMovieTime(movie, nullptr),
	                              (int)api.getMovieDuration(movie), loopName(state.loop), segment, volume, session.controllerShown() ? "" : ", controller hidden");
}

Common::String playerStatus(Session &session, const PlayerState &state) {
	return (session.audioOnly() ? Common::String("Audio only movie, ") : Common::String()) + playerStatusText(session, state);
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testMovieController() {
	if (!askSession("Testing the movie player", "The movie is played with its controller; the buttons under the picture drive it."))
		return kTestSkipped;

	// The bar of the controller lies under the picture when the movie is played by the runtime
	Session session(Session::kPlayMovie, true);
	session.keepScreen();
	session.open();

	PlayerState state;
	Common::Array<PlayerAction> actions;
	PassTimes passes[kPassRing];
	uint passCount = 0;
	QuickTime::TimeValue lastTime = -1;
	bool checkRate = false;
	uint generation = 0;
	bool done = false;

	while (!done && !Engine::shouldQuit()) {
		Common::Event event;
		while (g_system->getEventManager()->pollEvent(event)) {
			if (session.handleButtonClick(event))
				break;

			// Without a movie there is nothing but the buttons and Esc
			if (!session.isOpen()) {
				done = done || (event.type == Common::EVENT_KEYDOWN && event.kbd.keycode == Common::KEYCODE_ESCAPE);
				continue;
			}

			const int clicked = session.actionClicked(event);
			if (clicked >= 0) {
				if ((uint)clicked < actions.size())
					doAction(session, state, actions[clicked], "button");

				continue;
			}

			QuickTime::Movie *movie = session.movie();

			switch (event.type) {
			case Common::EVENT_MOUSEMOVE:
			case Common::EVENT_LBUTTONDOWN:
			case Common::EVENT_LBUTTONUP:
				// The mouse of the screen is in the coordinates of the screen, the one of the movie
				// in the ones of its picture
				if (movie) {
					event.mouse = Common::Point(event.mouse.x - session.presenter().lastPosition().x, event.mouse.y - session.presenter().lastPosition().y);
					session.handleEvent(event);
				}
				break;
			case Common::EVENT_KEYDOWN:
				if (event.kbd.keycode == Common::KEYCODE_ESCAPE) {
					done = true;
				} else {
					const PlayerAction action = keyAction(event.kbd.keycode, movie == nullptr, movie && session.vr());

					if (action != kActionNone)
						doAction(session, state, action, "key");
					else if (movie)
						session.handleEvent(event);
				}
				break;
			case Common::EVENT_KEYUP:
				if (movie)
					session.handleEvent(event);
				break;
			default:
				break;
			}
		}

		if (!session.isOpen()) {
			g_system->updateScreen();
			g_system->delayMillis(20);
			continue;
		}

		if (generation != session.generation()) {
			generation = session.generation();
			beginPlayer(session, state, actions);
			lastTime = -1;
		}

		QuickTime::Decoder *decoder = session.decoder();
		bool ended = false;
		PassTimes pass;
		bool wrapped = false;
		int timeBefore = 0;
		int timeAfter = 0;
		QuickTime::Fixed passRate = 0;
		uint32 mark = g_system->getMillis();
		const uint32 passStart = mark;

		if (decoder) {
			ended = decoder->endOfVideo();

			if (!ended && decoder->needsUpdate())
				session.decodeFrame();
		} else {
			QuickTime::Movie *movie = session.movie();
			QuickTime::Api &api = session.api();
			const QuickTime::Fixed rateBeforeTask = api.getMovieRate(movie);
			api.moviesTask(nullptr, 0);
			pass.task = lap(mark);

			if (rateBeforeTask != 0 && api.getMovieRate(movie) == 0)
				Testsuite::logDetailedPrintf("Info! the movie stopped at time %d\n", (int)api.getMovieTime(movie, nullptr));

			if (checkRate) {
				Testsuite::logDetailedPrintf("Info! rate after the wrap: %.2f\n", api.getMovieRate(movie) / 65536.0);
				checkRate = false;
			}

			// The time goes back in the direction of the play when the movie wraps round
			timeBefore = (int)lastTime;
			timeAfter = (int)api.getMovieTime(movie, nullptr);
			passRate = rateBeforeTask;
			wrapped = lastTime >= 0 && ((rateBeforeTask > 0 && timeAfter < timeBefore) || (rateBeforeTask < 0 && timeAfter > timeBefore));
			lastTime = timeAfter;

			if (movie->needsRender()) {
				session.renderMovie();

				if (session.emptyFrame()) {
					session.failEmpty();
					continue;
				}
			}

			state.controllerShown = session.controllerShown();
			pass.render = lap(mark);
		}

		showActions(session, state, actions);
		session.status(playerStatus(session, state));
		pass.status = lap(mark);

		if (!decoder) {
			session.showPopup();
			pass.show = lap(mark);
		}

		session.present();

		// A decoder that has ended has no next frame to wait for
		if (decoder && !ended)
			decoder->delayMillis(10);
		else
			g_system->delayMillis(5);

		if (!decoder) {
			pass.delay = lap(mark);
			pass.total = g_system->getMillis() - passStart;
			notePass(passes, passCount, pass, wrapped, timeBefore, timeAfter, passRate);
			checkRate = checkRate || wrapped;
		}
	}

	session.close();

	if (!Testsuite::handleInteractiveInput("Did the player, the picture and the sound do what they should?", "Yes", "No", kOptionLeft)) {
		Testsuite::logDetailedPrintf("The movie player failed with %s\n", release().name);
		return kTestFailed;
	}

	return kTestPassed;
}

QuickTimeTestSuite::QuickTimeTestSuite() {
	_isTsEnabled = false;
	addTest("testMovieController", &QuickTimetests::testMovieController, true);
	addTest("testScaling", &QuickTimetests::testScaling, true);
	addTest("testPlaybackClock", &QuickTimetests::testPlaybackClock, false);
	addTest("testComponents", &QuickTimetests::testComponents, false);
}

} // End of namespace Testbed
