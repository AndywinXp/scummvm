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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_ICM_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_ICM_SUPPORT_H

#include "backends/fs/posix/posix-fs-factory.h"
#include "backends/graphics/null/null-graphics.h"
#include "backends/modular-backend.h"
#include "backends/mutex/null/null-mutex.h"
#include "common/array.h"
#include "common/endian.h"
#include "common/ptr.h"
#include "common/system.h"

#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModernIcmTest {

using namespace QuickTime;
using namespace QuickTimeModern;

/**
 * A system that has a screen format, which Cinepak asks for when its decoder is
 * made, and the files of the host.
 */
class IcmSystem : public ModularMixerBackend, public ModularGraphicsBackend {
public:
	IcmSystem() {
		NullGraphicsManager *graphics = new NullGraphicsManager();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		graphics->initSize(16, 16, &format);
		_graphicsManager = graphics;
		_fsFactory = new POSIXFilesystemFactory();
	}

	uint32 getMillis(bool skipRecord = false) override { return 0; }
	void delayMillis(uint msecs) override {}
	void getTimeAndDate(TimeDate &td, bool skipRecord = false) const override { td = TimeDate(); }
	Common::MutexInternal *createMutex() override { return new NullMutexInternal(); }
	void quit() override {}
	void logMessage(LogMessageType::Type type, const char *message) override {}
};

/**
 * The system for the length of a test: it is the system of the program from the
 * making of the object to its end.
 */
class IcmWorld {
public:
	IcmWorld() { g_system = new IcmSystem(); }

	~IcmWorld() {
		g_system->destroy();
		g_system = nullptr;
	}
};

/** What the ICM told a codec in one call. */
struct IcmCall {
	uint32 conditions;
	int32 startLine;
	int32 stopLine;
	Common::Rect source;
	Common::Rect destination;
	uint32 destinationFormat;
	bool hasSurface;
	uint32 callerFlags;
	uint16 mode;
	bool hasMask;
	int32 frameNumber;
	uint32 accuracy;

	IcmCall() : conditions(0), startLine(0), stopLine(0), destinationFormat(0), hasSurface(false), callerFlags(0), mode(0), hasMask(false), frameNumber(0),
		accuracy(0) {}
};

/**
 * A codec that does what it is told: answers a speed, a list of formats and
 * flags, writes a pattern of its own into the rows that it is given, and
 * keeps a record of the calls.
 *
 * Pixel (x, y) of a 32 bit picture becomes 0xFF000000 | fill << 16 | y << 8 | x,
 * of a 24 bit one the bytes x, y and fill.
 */
class IcmFakeCodec : public ImageCodec {
public:
	IcmFakeCodec(uint16 speed, uint32 flags = 0) : _speed(speed), _infoResult(kNoErr), _preResult(kNoErr), _bandResult(kNoErr), _completion(0), _fill(0),
			_opened(0), _closed(0), _flushes(0) {
		_wants.flags = flags;
		_wants.extendWidth = 0;
		_wants.extendHeight = 0;
	}

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override {
		_opened++;
		return kNoErr;
	}

	void close(QuickTime::ComponentInstance *instance) override { _closed++; }

	QuickTime::ComponentResult getCodecInfo(QuickTime::ComponentInstance *instance, QuickTime::CodecInfo &info) override {
		info.decompressionSpeed = _speed;
		return _infoResult;
	}

	QuickTime::ComponentResult preDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) override {
		_pre.push_back(record(frame));
		wants = _wants;
		return _preResult;
	}

	QuickTime::ComponentResult bandDecompress(QuickTime::ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override {
		_bands.push_back(record(frame));
		completion = _completion;
		if (frame.progress) {
			frame.progress->update(1, 2);
			frame.progress->update(2, 2);
		}

		if (_bandResult == kNoErr && frame.destination) {
			Graphics::Surface &surface = *frame.destination;
			for (int y = frame.startLine; y < frame.stopLine && y < surface.h; y++) {
				for (int x = 0; x < surface.w; x++) {
					const uint32 value = 0xFF000000u | ((uint32)_fill << 16) | ((uint32)(y & 0xFF) << 8) | (uint32)(x & 0xFF);
					byte *pixel = (byte *)surface.getBasePtr(x, y);
					if (surface.format.bytesPerPixel == 4) {
						*(uint32 *)pixel = value;
					} else if (surface.format.bytesPerPixel == 3) {
						// memory order red, green, blue
						pixel[0] = (byte)x;
						pixel[1] = (byte)y;
						pixel[2] = _fill;
					} else if (surface.format.bytesPerPixel == 2) {
						*(uint16 *)pixel = (uint16)(((x & 0x1F) << 10) | ((y & 0x1F) << 5) | (_fill & 0x1F));
					} else {
						*pixel = (byte)(x + y + _fill);
					}
				}
			}
		}

		return _bandResult;
	}

	QuickTime::ComponentResult flush(QuickTime::ComponentInstance *instance) override {
		_flushes++;
		return kNoErr;
	}

	CodecWants &wants() { return _wants; }
	void setFill(byte fill) { _fill = fill; }
	void setInfoResult(ComponentResult result) { _infoResult = result; }
	void setPreResult(ComponentResult result) { _preResult = result; }
	void setBandResult(ComponentResult result) { _bandResult = result; }
	void setCompletion(uint16 completion) { _completion = completion; }
	const Common::Array<IcmCall> &preCalls() const { return _pre; }
	const Common::Array<IcmCall> &bandCalls() const { return _bands; }
	int opened() const { return _opened; }
	int closed() const { return _closed; }
	int flushes() const { return _flushes; }

private:
	static IcmCall record(const IcmFrame &frame) {
		IcmCall call;
		call.conditions = frame.conditions;
		call.startLine = frame.startLine;
		call.stopLine = frame.stopLine;
		call.source = frame.sourceRect;
		call.destination = frame.destinationRect;
		call.destinationFormat = frame.destinationFormat;
		call.hasSurface = frame.destination != nullptr;
		call.callerFlags = frame.callerFlags;
		call.mode = frame.mode.mode;
		call.hasMask = frame.mask != nullptr;
		call.frameNumber = frame.frameNumber;
		call.accuracy = frame.accuracy;
		return call;
	}

	uint16 _speed;
	CodecWants _wants;
	ComponentResult _infoResult;
	ComponentResult _preResult;
	ComponentResult _bandResult;
	uint16 _completion;
	byte _fill;
	Common::Array<IcmCall> _pre;
	Common::Array<IcmCall> _bands;
	int _opened;
	int _closed;
	int _flushes;
};

const OSType kFakeFormat = MKTAG('f', 'a', 'k', 'e');

struct IcmEnv {
	Version version;
	ModernCapabilities capabilities;
	QuickTimeModern::ComponentManager components;
	ImageCodecManager icm;
	DisplayModel display;
	Compositor compositor;
	int _made;

	IcmEnv(Version version, uint depth = 32, int width = 16, int height = 8) : version(version),
			capabilities(ModernCapabilities::forVersion(version)),
			components(version), icm(components, version, capabilities), display(displayOf(depth)), compositor(display, version), _made(0) {
		compositor.setBox(Common::Rect(width, height));
	}

	/**
	 * The display of a depth; the indexed ones show the default colour tables,
	 * as the modern releases do.
	 */
	static DisplayModel displayOf(uint depth) {
		DisplayModel model = DisplayModel::forDepth(depth);
		DescriptionPalette table;
		if (model.isIndexed() && displayPalette(depth, table)) {
			memcpy(model.palette, table.rgb, table.colors * 3);
			model.paletteMode = DisplayModel::kPaletteCustom;
		}

		return model;
	}

	/**
	 * Register a fake codec of the fake format; the manager owns it. The registry
	 * sorts by manufacturer, so the makers of the codecs of a test say their order.
	 */
	ComponentID add(IcmFakeCodec *codec, uint32 flags = 0, OSType format = kFakeFormat, OSType maker = 0) {
		ComponentInfo info;
		info.name = "fake";
		if (!maker)
			maker = MKTAG('m', 'a', 'k', 'a') + (uint32)(++_made);
		return components.registerComponent(ComponentDescription(kImageCodecComponentType, format, maker, flags, 0), info, codec, kRegisterOwned);
	}

	IcmDestination destination() {
		IcmDestination target;
		target.surface = compositor.surface().surfacePtr();
		target.rect = compositor.box();
		if (display.isIndexed()) {
			target.palette = compositor.palette();
			target.paletteSize = display.paletteSize();
			target.depth = display.depth;
		}

		return target;
	}
};

SampleDescription fakeDescription(uint16 width, uint16 height, uint16 depth = 32, OSType format = kFakeFormat) {
	SampleDescription description;
	description.kind = kMediaVideo;
	description.format = format;
	description.video.width = width;
	description.video.height = height;
	description.video.depth = depth;
	description.video.clutId = -1;
	return description;
}

uint32 pixelAt(IcmEnv &env, int x, int y) {
	return env.compositor.surface().getPixel(x, y);
}

} // End of namespace QuickTimeModernIcmTest

#endif
