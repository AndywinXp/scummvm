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

#include "common/events.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/tokenizer.h"
#include "engines/engine.h"
#include "engines/util.h"
#include "graphics/cursorman.h"
#include "graphics/paletteman.h"
#include "gui/browser.h"
#include "gui/dialog.h"
#include "gui/widget.h"
#include "gui/widgets/list.h"
#include "video/qt_decoder.h"

#include "video/quicktime/decoder.h"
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
	uint depth;
	QuickTime::DisplayModel::PaletteMode paletteMode;
	QuickTime::DisplayModel::Dither dither;
};

const DisplayEntry kDisplays[] = {
	{"1 bit", 1, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"2 bits", 2, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"4 bits", 4, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"8 bits, system palette, dither as the release does", 8, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"8 bits, system palette, dither on", 8, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherOn},
	{"8 bits, system palette, dither off", 8, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherOff},
	{"8 bits, palette of the movie", 8, QuickTime::DisplayModel::kPaletteMovie, QuickTime::DisplayModel::kDitherAuto},
	{"15 bits", 15, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"16 bits", 16, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"24 bits", 24, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto},
	{"32 bits", 32, QuickTime::DisplayModel::kPaletteSystem, QuickTime::DisplayModel::kDitherAuto}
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

/**
 * The movie of the session; asks the user when there is none or when the user
 * wants another one.
 */
bool chooseMovie(bool askAgain) {
	Choices &choice = choices();

	if (!askAgain && choice.movie.exists()) {
		Common::String info = "Movie: " + choice.movie.getName();
		if (Testsuite::handleInteractiveInput(info, "Play it", "Choose another", kOptionLeft))
			return true;
	}

	GUI::BrowserDialog browser(Common::U32String("Select a movie file"), false);
	if (browser.runModal() <= 0)
		return false;

	choice.movie = browser.getResult();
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

	int selected = chooseFromList("Display to simulate", names, choices().display);
	if (selected < 0)
		return false;

	choices().display = selected;
	return true;
}

/**
 * The movie, the release and the display of an interactive test; false when the
 * user gives up.
 */
bool askSession(const char *testName, const Common::String &info) {
	Testsuite::clearScreen();
	Common::Point pt(0, 100);
	Testsuite::writeOnScreen(testName, pt);

	if (Testsuite::handleInteractiveInput(info, "OK", "Skip", kOptionRight)) {
		Testsuite::logPrintf("Info! Skipping test : %s\n", testName);
		return false;
	}

	if (!chooseMovie(false) || !chooseRelease() || !chooseDisplay()) {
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

	return chooseMovie(true);
}

const ReleaseEntry &release() {
	return kReleases[choices().release];
}

QuickTime::DisplayModel display() {
	return displayModel(kDisplays[choices().display]);
}

QuickTime::Runtime *createRuntime(QuickTime::Version version, const QuickTime::Options &options) {
	QuickTime::Runtime *runtime = QuickTime::Runtime::create(version, options);

	if (!runtime)
		Testsuite::logPrintf("Info! QuickTime release %d is not available in this build\n", (int)version);

	return runtime;
}

QuickTime::Options chosenOptions(const QuickTime::DisplayModel &model) {
	QuickTime::Options options;
	options.display = model;
	options.ini.soundDisableAutoRateAdjust = choices().noAutoRateAdjust;
	return options;
}

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(0) {}
	uint32 millis() override { return _now; }
	void advance(uint32 millis) { _now += millis; }

private:
	uint32 _now;
};

/**
 * The screen of the test: true colour, whatever the display model is; the
 * frames of the model are converted to it.
 */
class Presenter {
public:
	Presenter() : _ready(false), _width(0), _height(0) {
		g_system->getPaletteManager()->grabPalette(_savedPalette, 0, 256);
	}

	~Presenter() {
		if (!_ready)
			return;

		initGraphics(320, 200);
		g_system->getPaletteManager()->setPalette(_savedPalette, 0, 256);
	}

	bool open(int width, int height) {
		const Common::List<Graphics::PixelFormat> formats = g_system->getSupportedFormats();
		bool found = false;

		for (Common::List<Graphics::PixelFormat>::const_iterator it = formats.begin(); it != formats.end() && !found; ++it) {
			if (it->bytesPerPixel > 1) {
				_format = *it;
				found = true;
			}
		}

		if (!found)
			return false;

		_width = MAX(width, 320);
		_height = MAX(height + 40, 240); // the line at the bottom is for the status of the test
		initGraphics(_width, _height, &_format);
		_ready = true;
		g_system->fillScreen(_format.RGBToColor(0, 0, 0));
		return true;
	}

	void show(const Graphics::Surface *frame, const byte *palette) {
		if (!frame)
			return;

		const Graphics::Surface *surface = frame;
		Graphics::Surface *converted = 0;

		if (frame->format != _format) {
			converted = frame->convertTo(_format, palette, 256);
			surface = converted;
		}

		const Common::Point corner = position(surface);
		int x = corner.x;
		int y = corner.y;
		g_system->copyRectToScreen(surface->getPixels(), surface->pitch, x, y, MIN<int>(surface->w, _width - x), MIN<int>(surface->h, _height - 40 - y));
		g_system->updateScreen();

		_lastPosition = corner;

		if (converted) {
			converted->free();
			delete converted;
		}
	}

	// Where the top left corner of a picture is on the screen when it is shown
	Common::Point position(const Graphics::Surface *frame) const {
		return Common::Point(MAX<int>((_width - frame->w) / 2, 0), MAX<int>((_height - 40 - frame->h) / 2, 0));
	}

	Common::Point lastPosition() const { return _lastPosition; }

	void status(const Common::String &text) {
		Testsuite::writeOnScreen(text, Common::Point(0, _height - 20), kWriteRGBColors);
	}

private:
	bool _ready;
	int _width;
	int _height;
	Common::Point _lastPosition;
	Graphics::PixelFormat _format;
	byte _savedPalette[256 * 3];
};

enum PlayResult {
	kPlayFinished,
	kPlayStopped, // the user ended it
	kPlayUnavailable,
	kPlayFailed
};

/** Looks at the events: true when the user wants the playback to end. */
bool wantsToStop() {
	Common::Event event;

	while (g_system->getEventManager()->pollEvent(event)) {
		if (event.type == Common::EVENT_KEYDOWN && event.kbd.keycode == Common::KEYCODE_ESCAPE)
			return true;
	}

	return Engine::shouldQuit();
}

/** Plays through QuickTime::Decoder, the way an engine would. */
PlayResult playWithDecoder(const Common::FSNode &file, QuickTime::Version version, const QuickTime::DisplayModel &model, uint32 maxMillis) {
	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(version, chosenOptions(model)));
	if (!runtime)
		return kPlayUnavailable;

	Common::SeekableReadStream *stream = file.createReadStream();
	if (!stream)
		return kPlayFailed;

	QuickTime::Decoder decoder(runtime.get());
	if (!decoder.loadStream(stream)) {
		Testsuite::logPrintf("Info! The library does not open this movie yet\n");
		return kPlayUnavailable;
	}

	Presenter presenter;
	if (!presenter.open(decoder.getWidth(), decoder.getHeight()))
		return kPlayUnavailable;

	byte palette[256 * 3];
	memcpy(palette, model.palette, sizeof(palette));

	decoder.start();
	uint32 begin = g_system->getMillis();
	uint shown = 0;

	while (!decoder.endOfVideo()) {
		if (decoder.needsUpdate()) {
			const Graphics::Surface *frame = decoder.decodeNextFrame();

			if (decoder.hasDirtyPalette())
				memcpy(palette, decoder.getPalette(), sizeof(palette));

			if (frame)
				shown++;

			presenter.show(frame, palette);
			presenter.status(Common::String::format("Frame %d at %d ms", decoder.getCurFrame(), (int)decoder.getTime()));
		}

		if (wantsToStop())
			return kPlayStopped;

		if (maxMillis && g_system->getMillis() - begin > maxMillis)
			break;

		decoder.delayMillis(10);
	}

	return shown == 0 && decoder.getFrameCount() != 0 ? kPlayUnavailable : kPlayFinished;
}

/**
 * Plays with the calls that a host with its own loop makes: Runtime::task() and
 * Movie::render().
 */
PlayResult playWithRuntime(const Common::FSNode &file, QuickTime::Version version, const QuickTime::DisplayModel &model, uint32 maxMillis, int scaleNumerator = 1, int scaleDenominator = 1) {
	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(version, chosenOptions(model)));
	if (!runtime)
		return kPlayUnavailable;

	Common::SeekableReadStream *stream = file.createReadStream();
	if (!stream)
		return kPlayFailed;

	QuickTime::Movie *movie = runtime->openMovie(stream, DisposeAfterUse::YES);
	if (!movie) {
		Testsuite::logPrintf("Info! The library does not open this movie yet\n");
		return kPlayUnavailable;
	}

	Common::Rect box = movie->box();
	if (scaleNumerator != scaleDenominator) {
		box = Common::Rect(0, 0, box.width() * scaleNumerator / scaleDenominator, box.height() * scaleNumerator / scaleDenominator);
		movie->setBox(box);
	}

	Presenter presenter;
	PlayResult result = kPlayFinished;

	if (!presenter.open(box.width(), box.height())) {
		result = kPlayUnavailable;
	} else {
		byte palette[256 * 3];
		memcpy(palette, model.palette, sizeof(palette));

		movie->start();
		uint32 begin = g_system->getMillis();
		uint shown = 0;

		while (!movie->isDone()) {
			runtime->task();

			if (movie->needsRender()) {
				const Graphics::Surface *frame = movie->render();

				if (movie->paletteChanged() && movie->palette())
					memcpy(palette, movie->palette(), sizeof(palette));

				if (frame)
					shown++;

				presenter.show(frame, palette);
				presenter.status(Common::String::format("Time %d of %d", (int)movie->getCurrentTime(), (int)movie->duration()));
			}

			if (wantsToStop()) {
				result = kPlayStopped;
				break;
			}

			if (maxMillis && g_system->getMillis() - begin > maxMillis)
				break;

			g_system->delayMillis(5);
		}

		if (result == kPlayFinished && shown == 0)
			result = kPlayUnavailable;
	}

	runtime->closeMovie(movie);
	return result;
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

TestExitStatus QuickTimetests::testReleases() {
	static const QuickTime::Version versions[] = {
		QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12,
		QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02
	};

	for (uint i = 0; i < ARRAYSIZE(versions); i++) {
		QuickTime::Version version = versions[i];
		Testsuite::logDetailedPrintf("Release %d: cinepak band multiple %d, task budget %d ms\n", (int)versions[i],
		                             (int)(version >= QuickTime::kVersion2_12 ? 8 : 4),
				(int)(version == QuickTime::kVersion1_1 ? 50 : (version < QuickTime::kVersion3_0 ? 35 : 0)));
	}

	return kTestPassed;
}

TestExitStatus QuickTimetests::testPlayMovie() {
	if (!askSession("Testing QuickTime playback", "QuickTime playback test. Choose a movie, a release of QuickTime and a display to simulate; "
	                "the movie is played on the screen."))
		return kTestSkipped;

	bool useDecoder = Testsuite::handleInteractiveInput("Play it through QuickTime::Decoder, as an engine does,\n"
	                                                    "or with Runtime::task() and Movie::render()?", "Decoder", "Runtime", kOptionLeft);
	Common::FSNode file = choices().movie;
	PlayResult result = useDecoder ? playWithDecoder(file, release().version, display(), 0)
	                               : playWithRuntime(file, release().version, display(), 0);

	TestExitStatus status = kTestPassed;
	if (!reportPlayback("testPlayMovie", result, status))
		return status;

	if (!Testsuite::handleInteractiveInput("Did the movie play correctly?", "Yes", "No", kOptionLeft)) {
		Testsuite::logDetailedPrintf("QuickTime playback failed: %s, %s\n", release().name, kDisplays[choices().display].name);
		return kTestFailed;
	}

	return kTestPassed;
}

TestExitStatus QuickTimetests::testDisplayModels() {
	if (!askSession("Testing the display models", "The movie is played for a few seconds on every display model: "
	                "1, 2, 4 and 8 bits (with and without dither, with the system palette and the one of the movie), 15, 16, 24 and 32 bits."))
		return kTestSkipped;

	Common::FSNode file = choices().movie;
	uint played = 0;

	for (uint i = 0; i < ARRAYSIZE(kDisplays); i++) {
		Common::String info = Common::String::format("Next display: %s.", kDisplays[i].name);
		if (!Testsuite::handleInteractiveInput(info, "OK", "Stop", kOptionLeft))
			break;

		PlayResult result = playWithDecoder(file, release().version, displayModel(kDisplays[i]), 4000);
		TestExitStatus status = kTestPassed;
		if (!reportPlayback("testDisplayModels", result, status))
			return status;

		played++;
	}

	if (played == 0)
		return kTestSkipped;

	if (!Testsuite::handleInteractiveInput("Did every display model look as it should?", "Yes", "No", kOptionLeft)) {
		Testsuite::logDetailedPrintf("QuickTime display models failed after %d of them\n", (int)played);
		return kTestFailed;
	}

	return kTestPassed;
}

TestExitStatus QuickTimetests::testScaling() {
	if (!askSession("Testing the size of the movie", "The movie is played at half its size, at its size and at twice its size, "
	                "by setting the box of the movie."))
		return kTestSkipped;

	static const int scales[][2] = {{1, 2}, {1, 1}, {2, 1}};
	Common::FSNode file = choices().movie;

	for (uint i = 0; i < ARRAYSIZE(scales); i++) {
		Common::String info = Common::String::format("Next size: %d/%d.", scales[i][0], scales[i][1]);
		if (!Testsuite::handleInteractiveInput(info, "OK", "Stop", kOptionLeft))
			break;

		PlayResult result = playWithRuntime(file, release().version, display(), 4000, scales[i][0], scales[i][1]);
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

/** The controls of the interactive test that are not in the movie itself. */
struct ControlState {
	QuickTime::LoopMode loop;
	bool segment;
	QuickTime::Fixed rate;

	ControlState() : loop(QuickTime::kLoopNone), segment(false), rate(kRateNormal) {}
};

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

void setRateKeepingState(QuickTime::Movie *movie, ControlState &state, QuickTime::Fixed rate) {
	state.rate = rate;

	if (movie->rate() != 0)
		movie->setRate(rate);
}

void seekToKeyFrame(QuickTime::Movie *movie, bool forward) {
	QuickTime::TimeValue length = 0;
	QuickTime::Fixed rate = forward ? kRateNormal : -kRateNormal;
	QuickTime::TimeValue time = movie->nextInterestingTime(QuickTime::kNextTimeSyncSample, movie->getCurrentTime(), rate, &length);

	if (time < 0)
		Testsuite::logDetailedPrintf("No key frame %s the time %d\n", forward ? "after" : "before", (int)movie->getCurrentTime());
	else
		movie->setCurrentTime(time);
}

void handleControlKey(QuickTime::Movie *movie, Common::KeyCode key, ControlState &state) {
	QuickTime::TimeValue duration = movie->duration();
	QuickTime::TimeValue second = movie->timeScale();
	QuickTime::TimeValue length = 0;

	switch (key) {
	case Common::KEYCODE_SPACE:
		if (movie->rate() == 0) {
			// Only an active movie is run by Runtime::task()
			movie->setActive(true);
			movie->setRate(state.rate);
		} else {
			movie->stop();
		}
		break;
	case Common::KEYCODE_1:
		setRateKeepingState(movie, state, kRateNormal);
		break;
	case Common::KEYCODE_2:
		setRateKeepingState(movie, state, 2 * kRateNormal);
		break;
	case Common::KEYCODE_3:
		setRateKeepingState(movie, state, kRateNormal / 2);
		break;
	case Common::KEYCODE_r:
		setRateKeepingState(movie, state, -kRateNormal);
		break;
	case Common::KEYCODE_l:
		state.loop = (QuickTime::LoopMode)((state.loop + 1) % 3);
		movie->setLoop(state.loop);
		break;
	case Common::KEYCODE_s:
		state.segment = !state.segment;
		if (state.segment)
			movie->setActiveSegment(duration / 3, duration / 3);
		else
			movie->setActiveSegment(0, duration);
		break;
	case Common::KEYCODE_PERIOD:
		movie->step(1);
		break;
	case Common::KEYCODE_COMMA:
		movie->step(-1);
		break;
	case Common::KEYCODE_RIGHT:
		movie->setCurrentTime(MIN<QuickTime::TimeValue>(movie->getCurrentTime() + second, duration));
		break;
	case Common::KEYCODE_LEFT:
		movie->setCurrentTime(MAX<QuickTime::TimeValue>(movie->getCurrentTime() - second, 0));
		break;
	case Common::KEYCODE_HOME:
		movie->setCurrentTime(0);
		break;
	case Common::KEYCODE_END:
		movie->setCurrentTime(duration);
		break;
	case Common::KEYCODE_k:
		seekToKeyFrame(movie, true);
		break;
	case Common::KEYCODE_j:
		seekToKeyFrame(movie, false);
		break;
	case Common::KEYCODE_p:
		movie->preroll(movie->getCurrentTime(), state.rate);
		break;
	case Common::KEYCODE_n:
		Testsuite::logPrintf("Next interesting time after %d: %d\n", (int)movie->getCurrentTime(),
		                     (int)movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, movie->getCurrentTime(), kRateNormal, &length));
		break;
	default:
		break;
	}
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testPlaybackControls() {
	if (!askSession("Testing the playback controls", "The movie is played by Runtime::task(); the keys drive it:\n"
	                "Space start and stop, 1 2 3 rate 1 2 1/2, R reverse, L loop mode, S active segment,\n"
	                ". and , step, Left and Right one second, Home and End, K and J key frame,\n"
	                "P preroll, N next interesting time, Esc ends the test."))
		return kTestSkipped;

	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(release().version, chosenOptions(display())));
	if (!runtime)
		return kTestSkipped;

	Common::SeekableReadStream *stream = choices().movie.createReadStream();
	QuickTime::Movie *movie = stream ? runtime->openMovie(stream, DisposeAfterUse::YES) : 0;
	if (!movie) {
		Testsuite::logPrintf("Info! Skipping test : testPlaybackControls, the library does not open this movie yet\n");
		return kTestSkipped;
	}

	Presenter presenter;
	if (!presenter.open(movie->box().width(), movie->box().height())) {
		runtime->closeMovie(movie);
		return kTestSkipped;
	}

	byte palette[256 * 3];
	memcpy(palette, display().palette, sizeof(palette));
	ControlState state;
	bool done = false;

	while (!done && !Engine::shouldQuit()) {
		runtime->task();

		if (movie->needsRender()) {
			const Graphics::Surface *frame = movie->render();

			if (movie->paletteChanged() && movie->palette())
				memcpy(palette, movie->palette(), sizeof(palette));

			presenter.show(frame, palette);
		}

		presenter.status(Common::String::format("time %d of %d, rate %.2f, %s%s", (int)movie->getCurrentTime(), (int)movie->duration(),
		                                        movie->rate() / 65536.0, loopName(state.loop), state.segment ? ", segment" : ""));

		Common::Event event;
		while (g_system->getEventManager()->pollEvent(event)) {
			if (event.type != Common::EVENT_KEYDOWN)
				continue;

			if (event.kbd.keycode == Common::KEYCODE_ESCAPE)
				done = true;
			else
				handleControlKey(movie, event.kbd.keycode, state);
		}

		g_system->delayMillis(5);
	}

	runtime->closeMovie(movie);

	if (!Testsuite::handleInteractiveInput("Did every control do what it says?", "Yes", "No", kOptionLeft)) {
		Testsuite::logDetailedPrintf("QuickTime playback controls failed with %s\n", release().name);
		return kTestFailed;
	}

	return kTestPassed;
}

namespace {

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
 * of time after it started at `start`.
 */
QuickTime::TimeValue expectedTime(const ClockCase &test, QuickTime::TimeValue low, QuickTime::TimeValue high, QuickTime::TimeValue start, int64 elapsedUnits) {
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
int runClockCase(const ClockCase &test, const Common::FSNode &file, int &compared) {
	ManualClock clock;
	QuickTime::Options options = chosenOptions(display());
	options.timeSource = &clock;

	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(release().version, options));
	if (!runtime)
		return -1;

	Common::SeekableReadStream *stream = file.createReadStream();
	QuickTime::Movie *movie = stream ? runtime->openMovie(stream, DisposeAfterUse::YES) : 0;
	if (!movie)
		return -1;

	QuickTime::TimeScale scale = movie->timeScale();
	QuickTime::TimeValue duration = movie->duration();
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

	movie->setLoop(test.loop);
	if (test.segment)
		movie->setActiveSegment(low, high - low);
	movie->setCurrentTime(start);
	movie->setActive(true);
	movie->setRate(test.rate);
	runtime->task(); // the first call after the start has its own rules

	int wrong = 0;
	for (uint step = 1; step <= kClockSteps; step++) {
		clock.advance(kClockStepMillis);
		runtime->task();

		int64 elapsedUnits = (int64)step * kClockStepMillis * scale / 1000;
		QuickTime::TimeValue expected = expectedTime(test, low, high, start, elapsedUnits);
		QuickTime::TimeValue found = movie->getCurrentTime();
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

	for (uint i = 0; i < ARRAYSIZE(kClockCases); i++) {
		int result = runClockCase(kClockCases[i], choices().movie, compared);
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

TestExitStatus QuickTimetests::testSound() {
	Common::String info = "The movie is played with its sound. Up and Down change the volume, Left and Right the balance, M mutes,\n"
	                      "P pauses, R plays it again, 1 2 3 set the rate to 1, 2 and 1/2, Esc ends the test.";
	if (!askSession("Testing the sound", info))
		return kTestSkipped;

	QuickTime::Version sound = release().version;
	choices().noAutoRateAdjust = !Testsuite::handleInteractiveInput(Common::String::format(
		"Automatic adjustment of the sound rate to the clock of the device (the release has it: %s)?", sound >= QuickTime::kVersion2_12 ? "yes" :
				"no"),
		"On", "Off", kOptionLeft);

	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(release().version, chosenOptions(display())));
	if (!runtime)
		return kTestSkipped;

	Common::SeekableReadStream *stream = choices().movie.createReadStream();
	QuickTime::Decoder decoder(runtime.get());
	if (!stream || !decoder.loadStream(stream)) {
		Testsuite::logPrintf("Info! Skipping test : testSound, the library does not open this movie yet\n");
		return kTestSkipped;
	}

	Presenter presenter;
	if (!presenter.open(decoder.getWidth(), decoder.getHeight()))
		return kTestSkipped;

	byte palette[256 * 3];
	memcpy(palette, display().palette, sizeof(palette));
	int volume = Audio::Mixer::kMaxChannelVolume;
	int balance = 0;
	bool muted = false;
	Common::Rational rate(1);

	decoder.start();
	bool done = false;

	while (!done && !decoder.endOfVideo() && !Engine::shouldQuit()) {
		if (decoder.needsUpdate()) {
			const Graphics::Surface *frame = decoder.decodeNextFrame();

			if (decoder.hasDirtyPalette())
				memcpy(palette, decoder.getPalette(), sizeof(palette));

			presenter.show(frame, palette);
		}

		presenter.status(Common::String::format("volume %d, balance %d%s, rate %d/%d%s", volume, balance, muted ? " (muted)" : "",
		                                        rate.getNumerator(), rate.getDenominator(), decoder.isPaused() ? ", paused" : ""));

		Common::Event event;
		while (g_system->getEventManager()->pollEvent(event)) {
			if (event.type != Common::EVENT_KEYDOWN)
				continue;

			switch (event.kbd.keycode) {
			case Common::KEYCODE_ESCAPE:
				done = true;
				break;
			case Common::KEYCODE_UP:
				volume = MIN<int>(volume + 15, Audio::Mixer::kMaxChannelVolume);
				break;
			case Common::KEYCODE_DOWN:
				volume = MAX<int>(volume - 15, 0);
				break;
			case Common::KEYCODE_RIGHT:
				balance = MIN(balance + 16, 127);
				break;
			case Common::KEYCODE_LEFT:
				balance = MAX(balance - 16, -127);
				break;
			case Common::KEYCODE_m:
				muted = !muted;
				break;
			case Common::KEYCODE_p:
				decoder.pauseVideo(!decoder.isPaused());
				break;
			case Common::KEYCODE_r:
				decoder.rewind();
				break;
			case Common::KEYCODE_1:
				rate = Common::Rational(1);
				decoder.setRate(rate);
				break;
			case Common::KEYCODE_2:
				rate = Common::Rational(2);
				decoder.setRate(rate);
				break;
			case Common::KEYCODE_3:
				rate = Common::Rational(1, 2);
				decoder.setRate(rate);
				break;
			default:
				break;
			}

			decoder.setVolume(muted ? 0 : volume);
			decoder.setBalance(balance);
		}

		decoder.delayMillis(10);
	}

	if (!Testsuite::handleInteractiveInput("Did the sound behave as it should?", "Yes", "No", kOptionLeft)) {
		Testsuite::logDetailedPrintf("QuickTime sound failed with %s\n", release().name);
		return kTestFailed;
	}

	return kTestPassed;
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

void checkComponents(const ReleaseEntry &entry, CheckList &checks) {
	QuickTime::Options options;
	options.display = QuickTime::DisplayModel::truecolor32();
	Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(entry.version, options));

	if (!runtime) {
		checks.unavailable(Common::String::format("%s: the runtime", entry.name));
		return;
	}

	Common::String name = entry.name;
	QuickTime::ComponentManager &manager = runtime->components();
	const QuickTime::OSType kLow = MKTAG('t', 's', 't', '0');
	const QuickTime::OSType kHigh = MKTAG('t', 's', 't', '1');
	const QuickTime::ComponentDescription anyDecompressor = describeTestComponent(0, 0);
	QuickTime::ComponentInfo info;
	info.name = "Test decompressor";

	TestComponent a, b, c;
	uint32 before = manager.count(anyDecompressor);
	QuickTime::ComponentID idA = manager.registerComponent(describeTestComponent(kHigh, MKTAG('A', 'A', 'A', 'A')), info, &a);
	QuickTime::ComponentID idB = manager.registerComponent(describeTestComponent(kHigh, MKTAG('B', 'B', 'B', 'B')), info, &b);
	QuickTime::ComponentID idC = manager.registerComponent(describeTestComponent(kLow, MKTAG('C', 'C', 'C', 'C')), info, &c);

	if (!idA || !idB || !idC) {
		checks.unavailable(name + ": registration of components");
		return;
	}

	checks.expect(name + ": the ids of three registrations differ", idA != idB && idA != idC && idB != idC);
	checks.expect(name + ": count of the type", manager.count(anyDecompressor) == before + 3);
	checks.expect(name + ": count of a subtype", manager.count(describeTestComponent(kHigh, 0)) == 2);
	checks.expect(name + ": count with a manufacturer", manager.count(describeTestComponent(kHigh, MKTAG('B', 'B', 'B', 'B'))) == 1);
	checks.expect(name + ": a missing manufacturer", manager.count(describeTestComponent(kHigh, MKTAG('Z', 'Z', 'Z', 'Z'))) == 0);

	// FindNext walks the list in the order of type, subtype and manufacturer, not in the order of registration
	Common::Array<QuickTime::ComponentID> order;
	uint guard = 0;
	for (QuickTime::ComponentID id = manager.findNext(0, anyDecompressor); id != 0 && guard < 100000; id = manager.findNext(id, anyDecompressor), guard++) {
		if (id == idA || id == idB || id == idC)
			order.push_back(id);
	}
	checks.expect(name + ": order of the enumeration", order.size() == 3 && order[0] == idC && order[1] == idA && order[2] == idB);

	QuickTime::ComponentDescription found;
	QuickTime::ComponentInfo foundInfo;
	checks.expect(name + ": description of a component", manager.describe(idA, found, foundInfo) && found.type == MKTAG('d', 'c', 'm', 'p') &&
	              found.subType == kHigh && found.manufacturer == MKTAG('A', 'A', 'A', 'A') && foundInfo.name == info.name);

	QuickTime::ComponentInstance *instance = manager.open(idA);
	if (!instance) {
		checks.unavailable(name + ": opening a component");
	} else {
		checks.expect(name + ": the open message", a.opened == 1 && manager.countInstances(idA) == 1);
		checks.expect(name + ": CanDo of a selector of the component", manager.canDo(instance, kTestSelector) != 0);
		checks.expect(name + ": CanDo of another selector", manager.canDo(instance, 77) == 0);
		checks.expect(name + ": a call reaches the component", manager.call(instance, kTestSelector, 0) == kTestAnswer);
		checks.expect(name + ": a selector the component does not have", manager.call(instance, 77, 0) == QuickTime::kBadComponentSelector);
		checks.expect(name + ": unregistering a component that is open", manager.unregisterComponent(idA) == QuickTime::kValidInstancesExist);
		checks.expect(name + ": closing the instance", manager.close(instance) == QuickTime::kNoErr && a.closed == 1);
	}

	checks.expect(name + ": a call on no instance", manager.call(0, kTestSelector, 0) == QuickTime::kBadComponentInstance);
	checks.expect(name + ": unregistering", manager.unregisterComponent(idA) == QuickTime::kNoErr && manager.count(anyDecompressor) == before + 2);
	checks.expect(name + ": unregistering twice", manager.unregisterComponent(idA) == QuickTime::kInvalidComponentID);
	checks.expect(name + ": description of a component that is gone", !manager.describe(idA, found, foundInfo));

	// The Register message: a component that asks for it can refuse to stay
	TestComponent watcher, refuser(QuickTime::kComponentDontRegister);
	QuickTime::ComponentID idWatcher = manager.registerComponent(describeTestComponent(MKTAG('t', 's', 't', '2'), MKTAG('W', 'W', 'W', 'W'),
	                                                                QuickTime::kComponentWantsRegisterMessage), info, &watcher);
	checks.expect(name + ": the register message", idWatcher != 0 && watcher.registerMessages == 1);
	checks.expect(name + ": a component that refuses to register", manager.registerComponent(describeTestComponent(MKTAG('t', 's', 't', '3'),
	              MKTAG('R', 'R', 'R', 'R'), QuickTime::kComponentWantsRegisterMessage), info, &refuser) == 0 && refuser.registerMessages == 1);

	manager.closeAndUnregister(idB);
	manager.closeAndUnregister(idC);
	if (idWatcher)
		manager.closeAndUnregister(idWatcher);
	checks.expect(name + ": the list is as it was", manager.count(anyDecompressor) == before);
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

/** The colour of a pixel of a frame, whatever its format. */
void pixelColor(const Graphics::Surface &surface, int x, int y, const byte *palette, byte &red, byte &green, byte &blue) {
	if (surface.format.bytesPerPixel == 1) {
		byte index = *(const byte *)surface.getBasePtr(x, y);
		red = palette[index * 3];
		green = palette[index * 3 + 1];
		blue = palette[index * 3 + 2];
	} else {
		surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
	}
}

/** What differs between the frames of two decoders for the same movie. */
struct Comparison {
	uint frames;          // frames compared
	uint framesDiffering;
	uint pixels;          // pixels compared
	uint pixelsDiffering;
	uint framesMissing;   // one of the decoders gave no frame
	bool sizeDiffers;
	bool frameCountDiffers;
	uint reported;

	Comparison() : frames(0), framesDiffering(0), pixels(0), pixelsDiffering(0), framesMissing(0), sizeDiffers(false),
			frameCountDiffers(false), reported(0) {}
};

const uint kMaxReportedFrames = 10;

uint countDifferingPixels(const Graphics::Surface &first, const byte *firstPalette, const Graphics::Surface &second, const byte *secondPalette) {
	if (first.w != second.w || first.h != second.h)
		return MAX(first.w * first.h, second.w * second.h);

	uint differing = 0;
	for (int y = 0; y < first.h; y++) {
		for (int x = 0; x < first.w; x++) {
			byte red1, green1, blue1, red2, green2, blue2;
			pixelColor(first, x, y, firstPalette, red1, green1, blue1);
			pixelColor(second, x, y, secondPalette, red2, green2, blue2);

			if (red1 != red2 || green1 != green2 || blue1 != blue2)
				differing++;
		}
	}

	return differing;
}

/**
 * The same movie through Video::QuickTimeDecoder and QuickTime::Decoder, frame
 * by frame, as RGB.
 */
PlayResult compareDecoders(const Common::FSNode &file, QuickTime::Version version, uint maxFrames, Comparison &comparison) {
	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(version, chosenOptions(QuickTime::DisplayModel::truecolor32())));
	if (!runtime)
		return kPlayUnavailable;

	Common::SeekableReadStream *referenceStream = file.createReadStream();
	Common::SeekableReadStream *stream = file.createReadStream();
	if (!referenceStream || !stream) {
		delete referenceStream;
		delete stream;
		return kPlayFailed;
	}

	Video::QuickTimeDecoder reference;
	if (!reference.loadStream(referenceStream)) {
		delete stream;
		return kPlayFailed;
	}
	reference.setOutputPixelFormat(Graphics::PixelFormat::createFormatRGBA32());

	QuickTime::Decoder decoder(runtime.get());
	if (!decoder.loadStream(stream))
		return kPlayFailed;

	comparison.frameCountDiffers = reference.getFrameCount() != decoder.getFrameCount();
	comparison.sizeDiffers = reference.getWidth() != decoder.getWidth() || reference.getHeight() != decoder.getHeight();

	byte referencePalette[256 * 3];
	memset(referencePalette, 0, sizeof(referencePalette));

	for (uint i = 0; i < maxFrames && !reference.endOfVideo() && !decoder.endOfVideo(); i++) {
		const Graphics::Surface *old = reference.decodeNextFrame();
		if (reference.hasDirtyPalette())
			memcpy(referencePalette, reference.getPalette(), sizeof(referencePalette));

		const Graphics::Surface *frame = decoder.decodeNextFrame();
		if (!old || !frame) {
			comparison.framesMissing++;
			continue;
		}

		uint differing = countDifferingPixels(*old, referencePalette, *frame, 0);
		comparison.frames++;
		comparison.pixels += old->w * old->h;
		comparison.pixelsDiffering += differing;

		if (differing != 0) {
			comparison.framesDiffering++;
			if (comparison.reported++ < kMaxReportedFrames)
				Testsuite::logPrintf("Info! Frame %d: %d of %d pixels differ\n", (int)i, (int)differing, old->w * old->h);
		}
	}

	return kPlayFinished;
}

void reportComparison(const char *testName, const Comparison &comparison) {
	Testsuite::logPrintf("Info! %s: %d frames compared, %d differ, %d of %d pixels differ, %d frames missing%s%s\n", testName,
	                     (int)comparison.frames, (int)comparison.framesDiffering, (int)comparison.pixelsDiffering, (int)comparison.pixels,
	                     (int)comparison.framesMissing, comparison.sizeDiffers ? ", the sizes differ" : "",
	                     comparison.frameCountDiffers ? ", the frame counts differ" : "");
}

TestExitStatus runComparison(const char *testName, uint maxFrames, bool strict) {
	if (!automaticMovie()) {
		Testsuite::logPrintf("Info! Skipping test : %s, there is no movie to play\n", testName);
		return kTestSkipped;
	}

	Comparison comparison;
	PlayResult result = compareDecoders(choices().movie, release().version, maxFrames, comparison);

	TestExitStatus status = kTestPassed;
	if (!reportPlayback(testName, result, status))
		return status;

	reportComparison(testName, comparison);

	if (comparison.frames == 0)
		return kTestFailed;

	if (comparison.pixelsDiffering != 0 || comparison.framesMissing != 0)
		return kTestFailed;

	// Only the whole movie has to agree on how many frames it has and how large they are
	if (strict && (comparison.sizeDiffers || comparison.frameCountDiffers))
		return kTestFailed;

	return kTestPassed;
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testAgainstScummVMDecoder() {
	return runComparison("testAgainstScummVMDecoder", 20, false);
}

TestExitStatus QuickTimetests::testOldAgainstNew() {
	return runComparison("testOldAgainstNew", 0xFFFFFFFF, true);
}

namespace {

/** One line of a frame file of a reference pack (frames_<release>.tsv). */
struct FrameRecord {
	Common::String movie;
	int depth;
	int movieTime;
	Common::String status;
	int width;
	int height;
	Common::String md5;

	FrameRecord() : depth(0), movieTime(0), width(0), height(0) {}
};

bool parseFrameLine(const Common::String &line, FrameRecord &record) {
	if (line.empty() || line[0] == '#')
		return false;

	Common::StringArray fields;
	Common::StringTokenizer tokenizer(line, "\t");
	while (!tokenizer.empty())
		fields.push_back(tokenizer.nextToken());

	// movie, release, depth, time, status, width, height, md5, ...
	if (fields.size() < 8)
		return false;

	record.movie = fields[0];
	record.depth = (int)fields[2].asUint64();
	record.movieTime = (int)fields[3].asUint64();
	record.status = fields[4];
	record.width = (int)fields[5].asUint64();
	record.height = (int)fields[6].asUint64();
	record.md5 = fields[7];
	return true;
}

/**
 * The binary PPM of the original: P6, the size, 255 and the red, green and
 * blue bytes of the rows.
 */
void makePpm(const Graphics::Surface &frame, const byte *palette, Common::Array<byte> &ppm) {
	Common::String header = Common::String::format("P6\n%d %d\n255\n", frame.w, frame.h);
	ppm.clear();
	ppm.reserve(header.size() + frame.w * frame.h * 3);

	for (uint i = 0; i < header.size(); i++)
		ppm.push_back((byte)header[i]);

	for (int y = 0; y < frame.h; y++) {
		for (int x = 0; x < frame.w; x++) {
			byte red, green, blue;
			pixelColor(frame, x, y, palette, red, green, blue);
			ppm.push_back(red);
			ppm.push_back(green);
			ppm.push_back(blue);
		}
	}
}

struct FrameTally {
	uint passed;
	uint failed;
	uint skipped;     // records of movies that the original could not play
	uint unavailable; // the library cannot do it
	uint reported;

	FrameTally() : passed(0), failed(0), skipped(0), unavailable(0), reported(0) {}
};

const uint kMaxReportedRecords = 10;

/**
 * The movie and the display that stay open while the records ask for the same.
 */
struct FrameSession {
	QuickTime::Version version;
	Common::Path moviesDirectory;
	Common::ScopedPtr<QuickTime::Runtime> runtime;
	QuickTime::Movie *movie;
	Common::String movieName;
	int depth;
	QuickTime::DisplayModel model;
	bool unavailable; // the library cannot run the release: the rest of the records is not tried

	FrameSession(QuickTime::Version v, const Common::Path &directory) : version(v), moviesDirectory(directory), movie(0), depth(0), unavailable(false) {}
	~FrameSession() { closeMovie(); }

	void closeMovie() {
		if (movie && runtime)
			runtime->closeMovie(movie);

		movie = 0;
	}
};

void failFrameRecord(const FrameRecord &record, const Common::String &what, FrameTally &tally) {
	tally.failed++;

	if (tally.reported++ < kMaxReportedRecords)
		Testsuite::logPrintf("Info! %s at %d, %d bits: %s\n", record.movie.c_str(), record.movieTime, record.depth, what.c_str());
}

/** Opens what the record needs; false when there is nothing to compare with. */
bool openFrameRecord(FrameSession &session, const FrameRecord &record, FrameTally &tally) {
	if (session.movie && session.movieName == record.movie && session.depth == record.depth)
		return true;

	session.closeMovie();

	if (!session.runtime || session.depth != record.depth) {
		// The original calls its 5-5-5 display 16 bits
		session.model = QuickTime::DisplayModel::forDepth(record.depth == 16 ? 15 : record.depth);
		QuickTime::Options options;
		options.display = session.model;
		session.runtime.reset(QuickTime::Runtime::create(session.version, options));
		session.depth = record.depth;
	}

	if (!session.runtime) {
		session.unavailable = true;
		tally.unavailable++;
		return false;
	}

	session.movieName = record.movie;
	Common::FSNode node(session.moviesDirectory.join(record.movie));
	Common::SeekableReadStream *stream = node.createReadStream();
	session.movie = stream ? session.runtime->openMovie(stream, DisposeAfterUse::YES) : 0;

	if (!session.movie) {
		tally.unavailable++;
		return false;
	}

	return true;
}

void compareFrameRecord(FrameSession &session, const FrameRecord &record, FrameTally &tally) {
	if (record.status != "ok") {
		tally.skipped++;
		return;
	}

	if (!openFrameRecord(session, record, tally))
		return;

	QuickTime::Movie *movie = session.movie;
	movie->setCurrentTime(record.movieTime);
	movie->preroll(record.movieTime, kRateNormal);

	for (uint pass = 0; pass < 256 && !movie->needsRender(); pass++)
		session.runtime->task();

	const Graphics::Surface *frame = movie->render();
	if (!frame) {
		tally.unavailable++;
		return;
	}

	Common::Array<byte> ppm;
	makePpm(*frame, movie->palette() ? movie->palette() : session.model.palette, ppm);
	Common::MemoryReadStream stream(ppm.begin(), ppm.size());
	Common::String md5 = Common::computeStreamMD5AsString(stream);

	if (frame->w != record.width || frame->h != record.height)
		failFrameRecord(record, Common::String::format("the picture is %d x %d, not %d x %d", frame->w, frame->h, record.width, record.height), tally);
	else if (md5 != record.md5)
		failFrameRecord(record, "the md5 is " + md5 + ", not " + record.md5, tally);
	else
		tally.passed++;
}

void runFrameFile(const Common::FSNode &file, QuickTime::Version version, const Common::Path &moviesDirectory, FrameTally &tally) {
	Common::ScopedPtr<Common::SeekableReadStream> in(file.createReadStream());
	if (!in)
		return;

	FrameSession session(version, moviesDirectory);

	while (!in->eos() && !session.unavailable && !Engine::shouldQuit()) {
		FrameRecord record;
		if (parseFrameLine(in->readLine(), record))
			compareFrameRecord(session, record, tally);
	}
}

/** The folders of the pack and of its movies; asked of the user once. */
bool chooseReferenceFolders() {
	Choices &choice = choices();

	if (choice.packDirectory.exists() && choice.moviesDirectory.exists())
		return true;

	if (!ConfParams.isSessionInteractive())
		return false;

	GUI::BrowserDialog packBrowser(Common::U32String("Select the reference pack (the folder with frames_212.tsv)"), true);
	if (packBrowser.runModal() <= 0)
		return false;

	GUI::BrowserDialog moviesBrowser(Common::U32String("Select the folder of the movies of the pack"), true);
	if (moviesBrowser.runModal() <= 0)
		return false;

	choice.packDirectory = packBrowser.getResult();
	choice.moviesDirectory = moviesBrowser.getResult();
	return true;
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testReferencePack() {
	if (!chooseReferenceFolders()) {
		Testsuite::logPrintf("Info! Skipping test : testReferencePack, there is no reference pack to read\n");
		return kTestSkipped;
	}

	static const struct {
		const char *name;
		QuickTime::Version version;
	} files[] = {
		{"frames_11.tsv", QuickTime::kVersion1_1},
		{"frames_201.tsv", QuickTime::kVersion2_01},
		{"frames_212.tsv", QuickTime::kVersion2_12}
	};

	FrameTally tally;

	for (uint i = 0; i < ARRAYSIZE(files); i++) {
		Common::FSNode file = choices().packDirectory.getChild(files[i].name);

		if (!file.exists()) {
			Testsuite::logPrintf("Info! %s is not in the pack\n", files[i].name);
			continue;
		}

		runFrameFile(file, files[i].version, choices().moviesDirectory.getPath(), tally);
	}

	Testsuite::logPrintf("Info! Reference pack: %d passed, %d failed, %d skipped, %d not available\n", (int)tally.passed, (int)tally.failed,
	                     (int)tally.skipped, (int)tally.unavailable);

	if (tally.failed != 0)
		return kTestFailed;

	return tally.passed == 0 ? kTestSkipped : kTestPassed;
}

namespace {

// The resource pack of the library, which ScummVM keeps with its data files; 0 when it is not there
QuickTime::ResourcePack *resourcePack() {
	static Common::ScopedPtr<QuickTime::ResourcePack> pack;
	static bool tried = false;

	if (!tried) {
		tried = true;
		pack.reset(QuickTime::ResourcePack::open(Common::Path("quicktime.dat")));
	}

	return pack.get();
}

// The options of a run with QuickTime VR: the pictures of the bar and the cursors come from the resource pack when it is there
QuickTime::Options vrOptions(const QuickTime::DisplayModel &model) {
	QuickTime::Options options = chosenOptions(model);
	options.resources = resourcePack();
	return options;
}

Common::String vrStatus(QuickTime::Movie *movie) {
	QuickTimeVr::Player *player = movie->vr();
	QuickTimeVr::CursorRef cursor = player->cursor();
	const char *kind = player->nodeType(QuickTimeVr::kNodeIdCurrent) == QuickTimeVr::kNodeObject ? "object" : "panorama";
	const Common::String pointer = cursor.arrow ? Common::String("the arrow") : Common::String::format("cursor %d", (int)cursor.resourceId);

	return Common::String::format("node %u (%s of %u), pan %.1f, tilt %.1f, field of view %.1f, %s", (unsigned)player->nodeId(), kind,
	                              (unsigned)player->nodeCount(), player->pan(), player->tilt(), player->fieldOfView(), pointer.c_str());
}

// Go to a node by its place in the table of the nodes; the view of the node is shown when it is entered
void vrGoToNode(QuickTimeVr::Player *player, int step) {
	if (player->nodeCount() == 0)
		return;

	uint current = 0;
	for (uint i = 0; i < player->nodeCount(); i++) {
		if (player->nodeIdAt(i) == player->nodeId())
			current = i;
	}

	const uint next = (current + player->nodeCount() + step) % player->nodeCount();
	player->goToNode(player->nodeIdAt(next), 0, nullptr);
	player->update(QuickTimeVr::kImagingStatic);
}

// The keys of the test that are not for the movie
bool vrTestKey(QuickTime::Movie *movie, const Common::KeyState &key) {
	QuickTimeVr::Player *player = movie->vr();

	switch (key.keycode) {
	case Common::KEYCODE_n:
		vrGoToNode(player, 1);
		return true;
	case Common::KEYCODE_p:
		vrGoToNode(player, -1);
		return true;
	case Common::KEYCODE_b:
		player->goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr);
		player->update(QuickTimeVr::kImagingStatic);
		return true;
	case Common::KEYCODE_d:
		player->showDefaultView();
		player->update(QuickTimeVr::kImagingStatic);
		return true;
	case Common::KEYCODE_h:
		movie->setControllerVisible(!movie->controllerVisible());
		return true;
	default:
		return false;
	}
}

// The cursor that the player says the pointer has over its view, shown for as long as it is not the ordinary arrow
class VrCursor {
public:
	VrCursor() : _pushed(false), _shown(nullptr) {}

	~VrCursor() {
		restore();
	}

	void update(QuickTimeVr::Player *player) {
		const QuickTimeVr::CursorRef cursor = player->cursor();
		const Graphics::Cursor *image = cursor.arrow ? nullptr : player->cursorImage(cursor);

		if (image == _shown)
			return;

		if (!image) {
			restore();
			return;
		}

		if (!_pushed) {
			CursorMan.pushCursor(nullptr, 0, 0, 0, 0, 0);
			_pushed = true;
		}

		CursorMan.replaceCursor(image);
		_shown = image;
	}

	void restore() {
		if (_pushed)
			CursorMan.popCursor();

		_pushed = false;
		_shown = nullptr;
	}

private:
	bool _pushed;
	const Graphics::Cursor *_shown;
};

} // End of anonymous namespace

TestExitStatus QuickTimetests::testVr() {
	if (!askSession("Testing QuickTime VR", "The movie is played as a QuickTime VR movie. The mouse turns the view, Shift and Ctrl zoom it,\n"
	                "the arrow keys move it, N and P go to the next and the previous node, B back, D to the view that the node\n"
	                "starts in, H shows or hides the bar, Esc ends the test."))
		return kTestSkipped;

	Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(release().version, vrOptions(display())));
	if (!runtime)
		return kTestSkipped;

	Common::SeekableReadStream *stream = choices().movie.createReadStream();
	QuickTime::Movie *movie = stream ? runtime->openMovie(stream, DisposeAfterUse::YES) : 0;
	if (!movie) {
		Testsuite::logPrintf("Info! Skipping test : testVr, the library does not open this movie yet\n");
		return kTestSkipped;
	}

	if (!movie->vr()) {
		Testsuite::logPrintf("Info! Skipping test : testVr, %s does not play this movie as QuickTime VR\n", release().name);
		runtime->closeMovie(movie);
		return kTestSkipped;
	}

	// The bar of the player lies under the picture, with a few more lines for it
	Presenter presenter;
	if (!presenter.open(movie->box().width(), movie->box().height() + 20)) {
		runtime->closeMovie(movie);
		return kTestSkipped;
	}

	byte palette[256 * 3];
	memcpy(palette, display().palette, sizeof(palette));

	// Showing the controller switches the keys on
	movie->setControllerVisible(true);
	movie->setActive(true);
	VrCursor cursor;
	bool done = false;

	while (!done && !Engine::shouldQuit()) {
		runtime->task();
		cursor.update(movie->vr());

		if (movie->needsRender()) {
			const Graphics::Surface *frame = movie->render();

			if (movie->paletteChanged() && movie->palette())
				memcpy(palette, movie->palette(), sizeof(palette));

			presenter.show(frame, palette);
		}

		presenter.status(vrStatus(movie));

		Common::Event event;
		while (g_system->getEventManager()->pollEvent(event)) {
			switch (event.type) {
			case Common::EVENT_MOUSEMOVE:
			case Common::EVENT_LBUTTONDOWN:
			case Common::EVENT_LBUTTONUP:
				// The mouse of the screen is in the coordinates of the screen, the one of the movie in the ones of its picture
				event.mouse = Common::Point(event.mouse.x - presenter.lastPosition().x, event.mouse.y - presenter.lastPosition().y);
				movie->handleEvent(event);
				break;
			case Common::EVENT_KEYDOWN:
				if (event.kbd.keycode == Common::KEYCODE_ESCAPE)
					done = true;
				else if (!vrTestKey(movie, event.kbd))
					movie->handleEvent(event);

				break;
			case Common::EVENT_KEYUP:
				movie->handleEvent(event);
				break;
			default:
				break;
			}
		}

		g_system->delayMillis(5);
	}

	cursor.restore();
	runtime->closeMovie(movie);

	if (!Testsuite::handleInteractiveInput("Did the view, the nodes and the mouse do what they should?", "Yes", "No", kOptionLeft)) {
		Testsuite::logDetailedPrintf("QuickTime VR failed with %s\n", release().name);
		return kTestFailed;
	}

	return kTestPassed;
}

namespace {

void collectMovies(const Common::FSNode &folder, uint depth, Common::Array<Common::FSNode> &movies) {
	Common::FSList children;
	if (!folder.getChildren(children, Common::FSNode::kListAll))
		return;

	for (uint i = 0; i < children.size(); i++) {
		if (children[i].isDirectory()) {
			if (depth < 3)
				collectMovies(children[i], depth + 1, movies);
		} else if (children[i].getName().hasSuffixIgnoreCase(".mov")) {
			movies.push_back(children[i]);
		}
	}
}

// The folder whose movies the automatic test of QuickTime VR plays: the one of the movie of the session, or the one that the user names
bool vrFolder(Common::FSNode &folder) {
	if (choices().movie.exists()) {
		folder = choices().movie.getParent();
		return true;
	}

	if (!ConfParams.isSessionInteractive())
		return false;

	GUI::BrowserDialog browser(Common::U32String("Select the folder of the QuickTime VR movies"), true);
	if (browser.runModal() <= 0)
		return false;

	folder = browser.getResult();
	return true;
}

struct VrTally {
	uint movies;      // the movies that were looked at
	uint played;      // the movies that a release plays as QuickTime VR, each counted once for every release
	uint missing;     // movies that the latest release plays as QuickTime VR and an earlier one of the modern releases does not
	uint nodes;       // the nodes that were entered
	uint blank;       // the nodes whose picture has one colour
	uint failed;      // the nodes that could not be entered

	VrTally() : movies(0), played(0), missing(0), nodes(0), blank(0), failed(0) {}
};

// Visit the nodes of a movie that a release plays as QuickTime VR, as far as the first few go
void visitVrNodes(QuickTime::Runtime *runtime, QuickTime::Movie *movie, const Common::String &name, VrTally &tally) {
	QuickTimeVr::Player *player = movie->vr();
	const uint nodes = MIN<uint>(player->nodeCount(), 6);
	movie->setActive(true);

	for (uint i = 0; i < nodes; i++) {
		tally.nodes++;

		if (player->goToNode(player->nodeIdAt(i), 0, nullptr) != QuickTimeVr::kErrNone) {
			tally.failed++;
			Testsuite::logPrintf("Info! %s: node %u cannot be entered\n", name.c_str(), (unsigned)player->nodeIdAt(i));
			continue;
		}

		player->update(QuickTimeVr::kImagingStatic);
		runtime->task();
		const Graphics::Surface *frame = movie->render();

		bool blank = true;
		for (int y = 0; frame && blank && y < frame->h; y += 3) {
			for (int x = 0; x < frame->w && blank; x += 3)
				blank = frame->getPixel(x, y) == frame->getPixel(0, 0);
		}

		if (blank) {
			tally.blank++;
			Testsuite::logPrintf("Info! %s: the picture of node %u has one colour\n", name.c_str(), (unsigned)player->nodeIdAt(i));
		}
	}
}

} // End of anonymous namespace

TestExitStatus QuickTimetests::testVrMovies() {
	Common::FSNode folder;
	if (!vrFolder(folder)) {
		Testsuite::logPrintf("Info! Skipping test : testVrMovies, there is no folder of movies to play\n");
		return kTestSkipped;
	}

	Common::Array<Common::FSNode> movies;
	collectMovies(folder, 0, movies);

	// The six releases, the latest first: a movie that it plays as QuickTime VR is played so by the other two of the modern releases as well, and the
	// legacy ones play only what they have a player for
	static const struct {
		QuickTime::Version version;
		bool modern;
	} versions[] = {
		{QuickTime::kVersion5_02, true}, {QuickTime::kVersion4_12, true}, {QuickTime::kVersion3_0, true},
		{QuickTime::kVersion2_12, false}, {QuickTime::kVersion2_01, false}, {QuickTime::kVersion1_1, false}
	};

	VrTally tally;

	for (uint m = 0; m < movies.size() && !Engine::shouldQuit(); m++) {
		bool vrAtLatest = false;
		tally.movies++;

		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			Common::ScopedPtr<QuickTime::Runtime> runtime(createRuntime(versions[v].version, chosenOptions(QuickTime::DisplayModel::truecolor32())));
			if (!runtime)
				continue;

			Common::SeekableReadStream *stream = movies[m].createReadStream();
			QuickTime::Movie *movie = stream ? runtime->openMovie(stream, DisposeAfterUse::YES) : 0;
			if (!movie)
				continue;

			const Common::String name = Common::String::format("%s at release %d", movies[m].getName().c_str(), (int)versions[v].version);

			if (!movie->vr()) {
				if (versions[v].modern && vrAtLatest) {
					tally.missing++;
					Testsuite::logPrintf("Info! %s: it is not played as QuickTime VR\n", name.c_str());
				}

				runtime->closeMovie(movie);
				continue;
			}

			vrAtLatest = vrAtLatest || v == 0;
			tally.played++;
			visitVrNodes(runtime.get(), movie, name, tally);
			runtime->closeMovie(movie);
		}
	}

	Testsuite::logPrintf("Info! QuickTime VR: %u movies, %u plays as QuickTime VR, %u nodes entered, %u with one colour, %u that failed,"
	                     " %u not played by the earlier releases\n",
	                     tally.movies, tally.played, tally.nodes, tally.blank, tally.failed, tally.missing);

	if (tally.played == 0) {
		Testsuite::logPrintf("Info! Skipping test : testVrMovies, the library plays none of the movies as QuickTime VR yet\n");
		return kTestSkipped;
	}

	return tally.failed == 0 && tally.missing == 0 ? kTestPassed : kTestFailed;
}

QuickTimeTestSuite::QuickTimeTestSuite() {
	_isTsEnabled = false;
	addTest("testReleases", &QuickTimetests::testReleases, false);
	addTest("testPlayMovie", &QuickTimetests::testPlayMovie, true);
	addTest("testDisplayModels", &QuickTimetests::testDisplayModels, true);
	addTest("testScaling", &QuickTimetests::testScaling, true);
	addTest("testPlaybackControls", &QuickTimetests::testPlaybackControls, true);
	addTest("testPlaybackClock", &QuickTimetests::testPlaybackClock, false);
	addTest("testSound", &QuickTimetests::testSound, true);
	addTest("testComponents", &QuickTimetests::testComponents, false);
	addTest("testAgainstScummVMDecoder", &QuickTimetests::testAgainstScummVMDecoder, false);
	addTest("testReferencePack", &QuickTimetests::testReferencePack, false);
	addTest("testOldAgainstNew", &QuickTimetests::testOldAgainstNew, false);
	addTest("testVr", &QuickTimetests::testVr, true);
	addTest("testVrMovies", &QuickTimetests::testVrMovies, false);
}

} // End of namespace Testbed
