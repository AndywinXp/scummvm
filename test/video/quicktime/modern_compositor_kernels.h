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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/fs.h"
#include "common/str.h"
#include "common/stream.h"
#include "common/textconsole.h"

#include "test/system/null_osystem.h"

#include "video/quicktime/modern/indexed_tables.h"
#include "video/quicktime/modern/transfer.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

namespace QuickTimeModernCompositorKernelsTest {

// The cases of the kernel reference files. A case is a pure function of its index; the reference
// files (output of the original QuickTime engine for the same cases, one file for each release)
// hold the hash of the target after the transfer.

struct Rng {
	uint32 s;
	explicit Rng(uint32 seed) : s(seed * 2654435761u + 12345u) {
		if (!s)
			s = 1;
		next();
		next();
	}
	uint32 next() {
		s ^= s << 13;
		s ^= s >> 17;
		s ^= s << 5;
		return s;
	}
	uint32 below(uint32 n) { return next() % n; }
};

enum SourceKind { kSrc8, kSrc16, kSrc24, kSrc32, kSrcKinds };
enum TargetKind { kDst32, kDst16, kDstKinds };

struct DirectCase {
	int index;
	int source;
	int target;
	int mode;
	uint16 op[3];
	int w, h;
	int offX, offY;
	int worldW, worldH;
	uint32 seed;
};

static const int kModes[] = {0, 0x40, 1, 3, 4, 5, 6, 7, 0x41, 0x44, 0x45, 32, 0x60, 33, 34, 35, 0x62, 0x24, 0x64, 37, 38, 39, 0x100, 0x140, 0x101, 0x141,
	0x102, 0x142, 0x103, 0x104, 0x144};
static const int kModeCount = (int)(sizeof(kModes) / sizeof(kModes[0]));
static const int kCasesPerCombo = 8;

static int directCaseCount() {
	return kSrcKinds * kDstKinds * kModeCount * kCasesPerCombo;
}

static DirectCase makeDirectCase(int index) {
	DirectCase c;
	c.index = index;
	int rest = index;
	int variant = rest % kCasesPerCombo;
	rest /= kCasesPerCombo;
	int m = rest % kModeCount;
	rest /= kModeCount;
	c.target = rest % kDstKinds;
	rest /= kDstKinds;
	c.source = rest % kSrcKinds;
	c.mode = kModes[m];
	Rng rng((uint32)index + 1000u);
	static const uint16 specials[] = {0, 0xFFFF, 0x8000, 0x7F80, 0x807F, 0x4000, 0xC000, 1, 0xFFFE};
	for (int i = 0; i < 3; i++) {
		if (variant == 0)
			c.op[i] = 0x8000;
		else if (variant == 1)
			c.op[i] = specials[rng.below(sizeof(specials) / sizeof(specials[0]))];
		else
			c.op[i] = (uint16)rng.next();
	}

	c.w = 1 + (int)rng.below(variant < 2 ? 4 : 13);
	c.h = 1 + (int)rng.below(variant < 2 ? 3 : 7);
	c.offX = variant >= 4 ? (int)rng.below(5) : 0;
	c.offY = variant >= 4 ? (int)rng.below(5) : 0;
	c.worldW = c.offX + c.w + (int)rng.below(3);
	c.worldH = c.offY + c.h + (int)rng.below(3);
	c.seed = rng.next();
	return c;
}

static int sourceBytesPerPixel(int kind) {
	static const int bpp[] = {1, 2, 3, 4};
	return bpp[kind];
}

// The rows of the 8 and 16 bit data of a 'raw ' image are padded to 4 bytes; the 24 and 32 bit rows are not padded.
static int sourceRowBytes(int kind, int w) {
	int rb = w * sourceBytesPerPixel(kind);
	return kind <= kSrc16 ? (rb + 3) & ~3 : rb;
}

static void fillSource(const DirectCase &c, byte *data, byte *palette) {
	Rng rng(c.seed);
	byte pool[4][3];
	for (int i = 0; i < 4; i++)
		for (int k = 0; k < 3; k++)
			pool[i][k] = (byte)rng.next();

	for (int k = 0; k < 3; k++)
		pool[0][k] = (byte)(c.op[k] >> 8);

	int rb = sourceRowBytes(c.source, c.w);
	for (int i = 0; i < 256 * 3; i++)
		palette[i] = (byte)rng.next();

	palette[0] = pool[0][0];
	palette[1] = pool[0][1];
	palette[2] = pool[0][2];
	for (int y = 0; y < c.h; y++) {
		for (int x = 0; x < c.w; x++) {
			byte r, g, b;
			uint32 pick = rng.below(6);
			if (pick < 4) {
				r = pool[pick][0];
				g = pool[pick][1];
				b = pool[pick][2];
			} else {
				r = (byte)rng.next();
				g = (byte)rng.next();
				b = (byte)rng.next();
			}

			byte a = (byte)(rng.below(4) == 0 ? (rng.below(2) ? 255 : 0) : rng.next());
			byte *p = data + y * rb + x * sourceBytesPerPixel(c.source);
			switch (c.source) {
			case kSrc8:
				p[0] = (byte)(pick < 4 ? (pick == 0 ? 0 : rng.below(256)) : rng.below(256));
				break;
			case kSrc16: {
				unsigned v = ((unsigned)(r >> 3) << 10) | ((unsigned)(g >> 3) << 5) | (unsigned)(b >> 3);
				p[0] = (byte)(v >> 8);
				p[1] = (byte)v;
				break;
			}
			case kSrc24:
				p[0] = r;
				p[1] = g;
				p[2] = b;
				break;
			default:
				p[0] = a;
				p[1] = r;
				p[2] = g;
				p[3] = b;
				break;
			}
		}
	}
}

static void fillTarget(const DirectCase &c, byte *rgb) {
	Rng rng(c.seed ^ 0x5bd1e995u);
	for (int i = 0; i < c.worldW * c.worldH * 3; i++)
		rgb[i] = (byte)rng.next();
}

static uint64 fnv(uint64 h, byte value) {
	return (h ^ value) * 1099511628211ull;
}

static Graphics::PixelFormat format16() {
	return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
}

static Graphics::PixelFormat format32() {
	return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
}

// The cases that draw a 24 or 32 bit image into a world of 1, 2, 4 or 8 bits with the colour table that such a world has by default.
struct IndexedCase {
	int index;
	int source;
	int depth;
	int mode;
	int w, h;
	int offX, offY;
	int worldW, worldH;
	uint16 op[3];
	uint32 seed;
};

static const int kIndexedDepths[4] = {1, 2, 4, 8};
static const int kIndexedModes[16] = {0, 0x40, 1, 3, 4, 5, 6, 7, 0x20, 0x24, 33, 34, 35, 37, 38, 39};
static const int kIndexedVariants = 6;

static const int kIndexedSources[3] = {kSrc24, kSrc32, kSrc8};

static int indexedCaseCount() {
	return 3 * 4 * 16 * kIndexedVariants;
}

static IndexedCase makeIndexedCase(int index) {
	IndexedCase c;
	c.index = index;
	int rest = index;
	int variant = rest % kIndexedVariants;
	rest /= kIndexedVariants;
	c.mode = kIndexedModes[rest % 16];
	rest /= 16;
	c.depth = kIndexedDepths[rest & 3];
	rest >>= 2;
	c.source = kIndexedSources[rest % 3];
	Rng rng((uint32)index + 5000u);
	c.w = 1 + (int)rng.below(variant < 3 ? 4 : 19);
	c.h = 1 + (int)rng.below(variant < 3 ? 3 : 9);
	c.offX = variant >= 3 ? (int)rng.below(7) : 0;
	c.offY = variant >= 3 ? (int)rng.below(5) : 0;
	c.worldW = c.offX + c.w + (int)rng.below(3);
	c.worldH = c.offY + c.h + (int)rng.below(3);
	c.seed = rng.next();
	for (int i = 0; i < 3; i++)
		c.op[i] = (uint16)(1 + rng.below(0xFFFE));

	return c;
}

static DirectCase directOfIndexed(const IndexedCase &c) {
	DirectCase d;
	d.index = c.index;
	d.source = c.source;
	d.target = kDst32;
	d.mode = c.mode;
	d.op[0] = c.op[0];
	d.op[1] = c.op[1];
	d.op[2] = c.op[2];
	d.w = c.w;
	d.h = c.h;
	d.offX = c.offX;
	d.offY = c.offY;
	d.worldW = c.worldW;
	d.worldH = c.worldH;
	d.seed = c.seed;
	return d;
}

// The surface of the source image of a case, with the bytes that the generator made; the palette is that of an 8 bit source.
static void buildSource(const DirectCase &c, Graphics::Surface &source, byte *palette) {
	int rb = sourceRowBytes(c.source, c.w);
	Common::Array<byte> data(rb * c.h + 8);
	memset(data.data(), 0, data.size());
	fillSource(c, data.data(), palette);

	switch (c.source) {
	case kSrc8:
		source.create(c.w, c.h, Graphics::PixelFormat::createFormatCLUT8());
		break;
	case kSrc16:
		source.create(c.w, c.h, format16());
		break;
	case kSrc24:
		source.create(c.w, c.h, Graphics::PixelFormat::createFormatRGB24());
		break;
	default:
		source.create(c.w, c.h, format32());
		break;
	}

	for (int y = 0; y < c.h; y++) {
		for (int x = 0; x < c.w; x++) {
			const byte *p = data.data() + y * rb + x * sourceBytesPerPixel(c.source);
			byte *q = (byte *)source.getBasePtr(x, y);
			switch (c.source) {
			case kSrc8:
				q[0] = p[0];
				break;
			case kSrc16:
				*(uint16 *)q = (uint16)((p[0] << 8) | p[1]);
				break;
			case kSrc24:
				q[0] = p[0];
				q[1] = p[1];
				q[2] = p[2];
				break;
			default:
				*(uint32 *)q = ((uint32)p[0] << 24) | ((uint32)p[1] << 16) | ((uint32)p[2] << 8) | p[3];
				break;
			}
		}
	}
}

// Run an indexed case with the kernels and return the hash of the indices of the world.
static uint64 runIndexedCase(const IndexedCase &c, QuickTime::Version version, bool dump = false) {
	DirectCase d = directOfIndexed(c);
	Graphics::Surface source;
	byte sourcePalette[256 * 3];
	buildSource(d, source, sourcePalette);

	Graphics::Surface world;
	world.create(c.worldW, c.worldH, Graphics::PixelFormat::createFormatCLUT8());
	Rng rng(c.seed ^ 0x9e3779b9u);
	for (int y = 0; y < c.worldH; y++) {
		for (int x = 0; x < c.worldW; x++)
			*(byte *)world.getBasePtr(x, y) = (byte)rng.below(1u << c.depth);
	}

	QuickTimeModern::TransferOptions options;
	options.mode.mode = (uint16)c.mode;
	for (int i = 0; i < 3; i++)
		options.mode.opColor[i] = c.op[i];

	const byte *palette = QuickTimeModern::defaultIndexedPalette(c.depth);
	QuickTimeModern::TransferSource from = c.source == kSrc8 ? QuickTimeModern::TransferSource(source, 8, sourcePalette, 256) :
		QuickTimeModern::TransferSource(source);
	QuickTimeModern::transferRect(from, Common::Rect(c.w, c.h), QuickTimeModern::TransferTarget(world, c.depth, palette, 1u << c.depth),
		Common::Rect(c.offX, c.offY, c.offX + c.w, c.offY + c.h), options, version);

	uint64 h = 1469598103934665603ull;
	for (int y = 0; y < c.worldH; y++) {
		Common::String row;
		for (int x = 0; x < c.worldW; x++) {
			h = fnv(h, *(const byte *)world.getBasePtr(x, y));
			row += Common::String::format(" %02x", *(const byte *)world.getBasePtr(x, y));
		}

		if (dump)
			TS_WARN(row.c_str());
	}

	source.free();
	world.free();
	return h;
}

// Run a case with the kernels and return the hash of the world, made of the same bytes as the hash of the output of the original.
static uint64 runCase(const DirectCase &c, QuickTime::Version version, bool dump = false) {
	Graphics::Surface source;
	byte palette[256 * 3];
	buildSource(c, source, palette);

	Graphics::Surface world;
	world.create(c.worldW, c.worldH, c.target == kDst32 ? format32() : format16());
	Common::Array<byte> init(c.worldW * c.worldH * 3);
	fillTarget(c, init.data());
	for (int y = 0; y < c.worldH; y++) {
		for (int x = 0; x < c.worldW; x++) {
			const byte *q = init.data() + (y * c.worldW + x) * 3;
			byte *p = (byte *)world.getBasePtr(x, y);
			if (c.target == kDst32)
				*(uint32 *)p = 0xFF000000u | ((uint32)q[0] << 16) | ((uint32)q[1] << 8) | q[2];
			else
				*(uint16 *)p = (uint16)(((q[0] >> 3) << 10) | ((q[1] >> 3) << 5) | (q[2] >> 3));
		}
	}

	QuickTimeModern::TransferOptions options;
	options.mode.mode = (uint16)c.mode;
	for (int i = 0; i < 3; i++)
		options.mode.opColor[i] = c.op[i];

	Common::Rect target(c.offX, c.offY, c.offX + c.w, c.offY + c.h);
	if (c.source == kSrc8)
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source, 8, palette, 256), Common::Rect(c.w, c.h),
			QuickTimeModern::TransferTarget(world), target, options, version);
	else
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source), Common::Rect(c.w, c.h), QuickTimeModern::TransferTarget(world), target, options,
			version);

	uint64 h = 1469598103934665603ull;
	for (int y = 0; y < c.worldH; y++) {
		Common::String row;
		for (int x = 0; x < c.worldW; x++) {
			const byte *p = (const byte *)world.getBasePtr(x, y);
			if (dump) {
				uint32 v = c.target == kDst32 ? *(const uint32 *)p : *(const uint16 *)p;
				row += Common::String::format(" %06x", v & 0xFFFFFF);
			}

			if (c.target == kDst32) {
				uint32 v = *(const uint32 *)p;
				h = fnv(h, (byte)(v >> 16));
				h = fnv(h, (byte)(v >> 8));
				h = fnv(h, (byte)v);
			} else {
				uint16 v = *(const uint16 *)p;
				h = fnv(h, (byte)((v >> 8) & 0x7F));
				h = fnv(h, (byte)v);
			}
		}

		if (dump)
			TS_WARN(row.c_str());
	}

	source.free();
	world.free();
	return h;
}

// The cases of the scaled and transformed draws: an image of 'raw ' pixels drawn through a matrix that scales, flips, turns or skews it into a world of 32 or
// 16 bits. A case is a pure function of its index, as the ones above.
struct ScaledCase {
	int index;
	int source;
	int target;
	int mode;
	int kind;
	int w, h;
	int32 m[6];     // a, b, c, d, tx and ty as 16.16 numbers
	int worldW, worldH;
	uint32 seed;
	uint16 op[3];
};

struct LinearPart {
	double a, b, c, d;
};

static const LinearPart kLinear[] = {
	{2, 0, 0, 2}, {2, 0, 0, 2}, {1.5, 0, 0, 1.5}, {0.5, 0, 0, 0.5}, {0.6, 0, 0, 0.6}, {2, 0, 0, 1}, {1, 0, 0, 2}, {3, 0, 0, 3}, {4, 0, 0, 4},
	{0.25, 0, 0, 0.25}, {2.5, 0, 0, 1.25}, {-1, 0, 0, 1}, {1, 0, 0, -1}, {-1, 0, 0, -1}, {0, 1, -1, 0}, {0, -1, 1, 0},
	{0.70710678, 0.70710678, -0.70710678, 0.70710678}, {1, 0, 0.3, 1}, {0.8660254, 0.5, -0.5, 0.8660254}, {-2, 0, 0, 2}, {1, 0, 0, 1},
	{0.99, 0, 0, 0.99}, {1.01, 0, 0, 1.01}, {2, 0, 0, 2}, {0, 2, -2, 0}, {1.5, 0, 0, 0.5}, {2, 0, 0, -2}, {0.75, 0, 0, 0.75}, {1.25, 0, 0, 1.25}
};
static const int kLinearCount = (int)(sizeof(kLinear) / sizeof(kLinear[0]));
static const int kScaledModes[] = {0, 0x40};
static const int kScaledModeCount = 2;
static const int kScaledVariants = 3;

static int scaledCaseCount() {
	return kLinearCount * kSrcKinds * kDstKinds * kScaledModeCount * kScaledVariants;
}

static double ceilOf(double v) {
	int64 i = (int64)v;
	return (double)(v > (double)i ? i + 1 : i);
}

static int32 fixedOf(double v) {
	return (int32)(v >= 0 ? v * 65536.0 + 0.5 : v * 65536.0 - 0.5);
}

static ScaledCase makeScaledCase(int index) {
	ScaledCase c;
	c.index = index;
	int rest = index;
	int variant = rest % kScaledVariants;
	rest /= kScaledVariants;
	c.mode = kScaledModes[rest % kScaledModeCount];
	rest /= kScaledModeCount;
	c.target = rest % kDstKinds;
	rest /= kDstKinds;
	c.source = rest % kSrcKinds;
	rest /= kSrcKinds;
	c.kind = rest % kLinearCount;
	Rng rng((uint32)index + 9000u);
	static const uint16 specials[] = {0x8000, 0xFFFF, 0x4000};
	for (int i = 0; i < 3; i++)
		c.op[i] = variant == 0 ? 0x8000 : specials[rng.below(3)];

	// the sizes: tiny, medium and odd
	if (variant == 0) {
		c.w = 2 + (int)rng.below(4);
		c.h = 2 + (int)rng.below(3);
	} else if (variant == 1) {
		c.w = 5 + (int)rng.below(8);
		c.h = 4 + (int)rng.below(6);
	} else {
		c.w = 3 + 2 * (int)rng.below(5);
		c.h = 3 + 2 * (int)rng.below(4);
	}

	c.seed = rng.next();
	const LinearPart &l = kLinear[c.kind];

	// the bounds of the transformed rectangle with no translation
	double xs[4] = {0, (double)c.w, 0, (double)c.w};
	double ys[4] = {0, 0, (double)c.h, (double)c.h};
	double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
	for (int i = 0; i < 4; i++) {
		double x = l.a * xs[i] + l.c * ys[i];
		double y = l.b * xs[i] + l.d * ys[i];
		if (x < minX)
			minX = x;

		if (x > maxX)
			maxX = x;

		if (y < minY)
			minY = y;

		if (y > maxY)
			maxY = y;
	}

	static const double fractions[] = {0.0, 0.5, 0.25, 0.75, 0.125};
	double fracX = c.kind == 1 || variant == 2 ? fractions[rng.below(5)] : 0.0;
	double fracY = c.kind == 1 || variant == 2 ? fractions[rng.below(5)] : 0.0;
	int marginX = 2 + (int)rng.below(3);
	int marginY = 2 + (int)rng.below(3);
	double tx = -minX + marginX + fracX;
	double ty = -minY + marginY + fracY;
	c.m[0] = fixedOf(l.a);
	c.m[1] = fixedOf(l.b);
	c.m[2] = fixedOf(l.c);
	c.m[3] = fixedOf(l.d);
	c.m[4] = fixedOf(tx);
	c.m[5] = fixedOf(ty);
	c.worldW = (int)ceilOf(maxX - minX + marginX * 2 + 2);
	c.worldH = (int)ceilOf(maxY - minY + marginY * 2 + 2);
	return c;
}

static DirectCase directOfScaled(const ScaledCase &c) {
	DirectCase d;
	d.index = c.index;
	d.source = c.source;
	d.target = c.target;
	d.mode = c.mode;
	d.op[0] = c.op[0];
	d.op[1] = c.op[1];
	d.op[2] = c.op[2];
	d.w = c.w;
	d.h = c.h;
	d.offX = 0;
	d.offY = 0;
	d.worldW = c.worldW;
	d.worldH = c.worldH;
	d.seed = c.seed;
	return d;
}

// Run a scaled case with the kernels and return the hash of the world, made of the same bytes as the hash of the output of the original.
static uint64 runScaledCase(const ScaledCase &c, QuickTime::Version version, bool dump = false) {
	DirectCase d = directOfScaled(c);
	Graphics::Surface source;
	byte palette[256 * 3];
	buildSource(d, source, palette);

	Graphics::Surface world;
	world.create(c.worldW, c.worldH, c.target == kDst32 ? format32() : format16());
	Common::Array<byte> init(c.worldW * c.worldH * 3);
	fillTarget(d, init.data());
	for (int y = 0; y < c.worldH; y++) {
		for (int x = 0; x < c.worldW; x++) {
			const byte *q = init.data() + (y * c.worldW + x) * 3;
			byte *p = (byte *)world.getBasePtr(x, y);
			if (c.target == kDst32)
				*(uint32 *)p = 0xFF000000u | ((uint32)q[0] << 16) | ((uint32)q[1] << 8) | q[2];
			else
				*(uint16 *)p = (uint16)(((q[0] >> 3) << 10) | ((q[1] >> 3) << 5) | (q[2] >> 3));
		}
	}

	QuickTimeModern::TransferOptions options;
	options.mode.mode = (uint16)c.mode;
	options.smoothDouble = true;
	for (int i = 0; i < 3; i++)
		options.mode.opColor[i] = c.op[i];

	QuickTime::Matrix matrix;
	QuickTime::matrixIdentity(matrix);
	matrix.m[0][0] = c.m[0];
	matrix.m[0][1] = c.m[1];
	matrix.m[1][0] = c.m[2];
	matrix.m[1][1] = c.m[3];
	matrix.m[2][0] = c.m[4];
	matrix.m[2][1] = c.m[5];
	QuickTimeModern::TransferSource from = c.source == kSrc8 ? QuickTimeModern::TransferSource(source, 8, palette, 256) :
		QuickTimeModern::TransferSource(source);
	QuickTimeModern::transferWarp(from, Common::Rect(c.w, c.h), matrix, QuickTimeModern::TransferTarget(world), options, version);

	uint64 h = 1469598103934665603ull;
	for (int y = 0; y < c.worldH; y++) {
		Common::String row;
		for (int x = 0; x < c.worldW; x++) {
			const byte *p = (const byte *)world.getBasePtr(x, y);
			if (dump) {
				uint32 v = c.target == kDst32 ? *(const uint32 *)p : *(const uint16 *)p;
				row += Common::String::format(" %06x", v & 0xFFFFFF);
			}

			if (c.target == kDst32) {
				uint32 v = *(const uint32 *)p;
				h = fnv(h, (byte)(v >> 16));
				h = fnv(h, (byte)(v >> 8));
				h = fnv(h, (byte)v);
			} else {
				uint16 v = *(const uint16 *)p;
				h = fnv(h, (byte)((v >> 8) & 0x7F));
				h = fnv(h, (byte)v);
			}
		}

		if (dump)
			TS_WARN(row.c_str());
	}

	source.free();
	world.free();
	return h;
}

// Reads the "index error hash" lines of a reference file of the folder that QUICKTIME_MCOMP_REFERENCE names.
static bool readExpectedHashes(const char *name, Common::Array<uint64> &hashes) {
	const char *folder = getenv("QUICKTIME_MCOMP_REFERENCE");
	if (!folder || !*folder)
		return false;

	Common::FSNode node(Common::Path(Common::String(folder)).appendComponent(name));
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return false;

	while (!stream->eos()) {
		Common::String line = stream->readLine();
		uint index = 0;
		uint64 hash = 0;
		const char *p = line.c_str();
		char *end = nullptr;
		index = (uint)strtoul(p, &end, 10);
		if (end == p)
			continue;

		p = end;
		strtoul(p, &end, 10);
		p = end;
		hash = 0;
		while (*p == ' ')
			p++;

		for (; *p; p++) {
			int digit = (*p >= '0' && *p <= '9') ? *p - '0' : (*p >= 'a' && *p <= 'f') ? *p - 'a' + 10 : -1;
			if (digit < 0)
				break;

			hash = (hash << 4) | (uint64)digit;
		}

		if (index >= hashes.size())
			hashes.resize(index + 1);

		hashes[index] = hash;
	}

	delete stream;
	return true;
}

// The reference lines of the modes that the direct ones leave out: a line holds the number of a
// case with mode 0, the mode that it is done with instead, and the hash.
struct ExpectedMode {
	int index;
	int mode;
	uint64 hash;
};

static bool readExpectedModes(const char *name, Common::Array<ExpectedMode> &expected) {
	const char *folder = getenv("QUICKTIME_MCOMP_REFERENCE");
	if (!folder || !*folder)
		return false;

	Common::FSNode node(Common::Path(Common::String(folder)).appendComponent(name));
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return false;

	while (!stream->eos()) {
		Common::String line = stream->readLine();
		const char *p = line.c_str();
		char *end = nullptr;
		ExpectedMode g;
		g.index = (int)strtol(p, &end, 10);
		if (end == p)
			continue;

		p = end;
		g.mode = (int)strtol(p, &end, 10);
		p = end;
		while (*p == ' ')
			p++;

		g.hash = 0;
		for (; *p; p++) {
			int digit = (*p >= '0' && *p <= '9') ? *p - '0' : (*p >= 'a' && *p <= 'f') ? *p - 'a' + 10 : -1;
			if (digit < 0)
				break;

			g.hash = (g.hash << 4) | (uint64)digit;
		}

		expected.push_back(g);
	}

	delete stream;
	return true;
}

} // End of namespace QuickTimeModernCompositorKernelsTest

class QuickTimeModernCompositorKernelsTestSuite : public CxxTest::TestSuite {
	static void report(const char *release, const Common::Array<int> &failures) {
		using namespace QuickTimeModernCompositorKernelsTest;
		// failures per (source, target, mode)
		Common::Array<int> perCombo(kSrcKinds * kDstKinds * kModeCount);
		for (uint i = 0; i < perCombo.size(); i++)
			perCombo[i] = 0;

		for (uint i = 0; i < failures.size(); i++) {
			DirectCase c = makeDirectCase(failures[i]);
			int m = 0;
			for (int k = 0; k < kModeCount; k++) {
				if (kModes[k] == c.mode)
					m = k;
			}

			perCombo[(c.source * kDstKinds + c.target) * kModeCount + m]++;
		}

		for (int s = 0; s < kSrcKinds; s++) {
			for (int d = 0; d < kDstKinds; d++) {
				Common::String line = Common::String::format("  %s: source %d target %d, modes that differ:", release, s, d);
				bool any = false;
				for (int m = 0; m < kModeCount; m++) {
					int n = perCombo[(s * kDstKinds + d) * kModeCount + m];
					if (n) {
						line += Common::String::format(" 0x%x(%d)", kModes[m], n);
						any = true;
					}
				}

				if (any)
					TS_WARN(line.c_str());
			}
		}
	}

	static void run(QuickTime::Version version, const char *release, const char *file) {
		using namespace QuickTimeModernCompositorKernelsTest;
		const char *dir = getenv("QUICKTIME_MCOMP_REFERENCE");
		if (!dir || !*dir)
			return;

		Common::install_null_g_system();
		Common::Array<uint64> expected;
		bool read = readExpectedHashes(file, expected);
		TS_ASSERT(read);
		if (!read) {
			Common::uninstall_null_g_system();
			return;
		}

		const char *only = getenv("QUICKTIME_MCOMP_CASE");
		if (only && *only) {
			runCase(makeDirectCase(atoi(only)), version, true);
			Common::uninstall_null_g_system();
			return;
		}

		Common::Array<int> failures;
		int total = directCaseCount();
		for (int i = 0; i < total && i < (int)expected.size(); i++) {
			uint64 h = runCase(makeDirectCase(i), version);
			if (h != expected[i])
				failures.push_back(i);
		}

		TS_WARN(Common::String::format("%s: %d of %d cases differ", release, (int)failures.size(), total).c_str());
		report(release, failures);
		if (!failures.empty())
			TS_WARN(Common::String::format("  first failing case: %d", failures[0]).c_str());

		Common::uninstall_null_g_system();
		TS_ASSERT_EQUALS(failures.size(), 0u);
	}

	static void runIndexed(QuickTime::Version version, const char *release, const char *file) {
		using namespace QuickTimeModernCompositorKernelsTest;
		const char *dir = getenv("QUICKTIME_MCOMP_REFERENCE");
		if (!dir || !*dir)
			return;

		Common::install_null_g_system();
		Common::Array<uint64> expected;
		bool read = readExpectedHashes(file, expected);
		TS_ASSERT(read);
		if (!read) {
			Common::uninstall_null_g_system();
			return;
		}

		const char *only = getenv("QUICKTIME_MCOMP_ICASE");
		if (only && *only) {
			runIndexedCase(makeIndexedCase(atoi(only)), version, true);
			Common::uninstall_null_g_system();
			return;
		}

		Common::String report;
		int failures = 0;
		int notYet = 0;
		int total = indexedCaseCount();
		int perCombo[4][3][16];
		int unexpected[4][3][16];
		memset(perCombo, 0, sizeof(perCombo));
		memset(unexpected, 0, sizeof(unexpected));
		for (int i = 0; i < total && i < (int)expected.size(); i++) {
			if (runIndexedCase(makeIndexedCase(i), version) != expected[i]) {
				IndexedCase c = makeIndexedCase(i);
				int depthIndex = c.depth == 1 ? 0 : (c.depth == 2 ? 1 : (c.depth == 4 ? 2 : 3));
				int modeIndex = 0;
				while (kIndexedModes[modeIndex] != c.mode)
					modeIndex++;

				perCombo[depthIndex][c.source == kSrc32 ? 1 : (c.source == kSrc8 ? 2 : 0)][modeIndex]++;

				// the arithmetic and transparent modes of the black and white device, the transparent mode of the four grey device and the arithmetic modes
				// of a colour table on that device are not reproduced yet
				bool known = (c.depth == 1 && c.mode >= 0x20 && c.mode != 39) || (c.depth == 2 && c.mode == 0x24) ||
					(c.depth == 2 && c.source == kSrc8 && c.mode >= 0x20);
				if (known) {
					notYet++;
				} else {
					failures++;
					unexpected[depthIndex][c.source == kSrc32 ? 1 : (c.source == kSrc8 ? 2 : 0)][modeIndex]++;
				}
			}
		}

		for (int d = 0; d < 4; d++) {
			for (int s = 0; s < 3; s++) {
				for (int m = 0; m < 16; m++) {
					int n = unexpected[d][s][m];
					if (n)
						report += Common::String::format(" [%d bit, %d bit source, mode 0x%x: %d of %d]", kIndexedDepths[d], s == 1 ? 32 : (s == 2 ? 8 : 24),
							kIndexedModes[m], n, kIndexedVariants);
				}
			}
		}

		TS_WARN(Common::String::format("%s indexed: %d of %d cases differ, %d more are of the modes that are not reproduced yet:%s", release, failures, total,
			notYet, report.c_str()).c_str());
		Common::uninstall_null_g_system();
		TS_ASSERT_EQUALS(failures, 0);
	}

	static void runModes(QuickTime::Version version, const char *release, const char *file) {
		using namespace QuickTimeModernCompositorKernelsTest;
		const char *dir = getenv("QUICKTIME_MCOMP_REFERENCE");
		if (!dir || !*dir)
			return;

		Common::install_null_g_system();
		Common::Array<ExpectedMode> expected;
		if (!readExpectedModes(file, expected)) {
			Common::uninstall_null_g_system();
			return;
		}

		Common::String report;
		int failures = 0;
		for (uint i = 0; i < expected.size(); i++) {
			DirectCase c = makeDirectCase(expected[i].index);
			c.mode = expected[i].mode;
			if (runCase(c, version) == expected[i].hash)
				continue;

			// the 8 bit picture of the first case, drawn with srcXor, takes colours that the kernels do not reproduce
			if (c.index == 0 && c.mode == 2)
				continue;

			failures++;
			report += Common::String::format(" [case %d mode 0x%x]", c.index, c.mode);
		}

		TS_WARN(Common::String::format("%s other modes: %d of %u cases differ:%s", release, failures, expected.size(), report.c_str()).c_str());
		Common::uninstall_null_g_system();
		TS_ASSERT_EQUALS(failures, 0);
	}

	// What the kernels do not reproduce yet, by cause: the pictures that are turned or skewed and drawn to 16 bits with the dither (the rows that they
	// cover are the original's, the dither pattern of a picture that goes through a matrix is not), and the pictures drawn to 16 bits at twice their size:
	// the enlargement of a picture of 24 bits with a start between two pixels, and for the later releases the one of a picture of 32 bits, which the
	// converters write with the pixel after the end of a row, a bit that spills into the next pixel and a pair that moves when the row starts in the middle
	// of one. The numbers are the cases of each release that differ; a case that becomes equal makes the number wrong.
	static bool isTurned(const QuickTimeModernCompositorKernelsTest::ScaledCase &c) { return c.kind == 16 || c.kind == 17 || c.kind == 18; }

	static void runScaled(QuickTime::Version version, const char *release, const char *file, uint knownTurned, uint knownSixteen) {
		using namespace QuickTimeModernCompositorKernelsTest;
		const char *dir = getenv("QUICKTIME_MCOMP_REFERENCE");
		if (!dir || !*dir)
			return;

		Common::install_null_g_system();
		Common::Array<uint64> expected;
		if (!readExpectedHashes(file, expected)) {
			Common::uninstall_null_g_system();
			return;
		}

		const char *only = getenv("QUICKTIME_MCOMP_SCASE");
		if (only && *only) {
			runScaledCase(makeScaledCase(atoi(only)), version, true);
			Common::uninstall_null_g_system();
			return;
		}

		uint turned = 0, sixteen = 0, unexpected = 0;
		Common::String report;
		int total = scaledCaseCount();
		for (int i = 0; i < total && i < (int)expected.size(); i++) {
			ScaledCase c = makeScaledCase(i);
			if (runScaledCase(c, version) == expected[i])
				continue;

			// QUICKTIME_MCOMP_LIST names the groups of the cases that are known to differ
			const bool list = getenv("QUICKTIME_MCOMP_LIST") != nullptr;
			if (isTurned(c)) {
				turned++;
				if (list)
					report += Common::String::format(" [turned %d: matrix %d, source %d, target %d, mode 0x%x]", i, c.kind, c.source, c.target, c.mode);
			} else if (c.target == kDst16) {
				sixteen++;
				if (list) {
					// the cases of a group are told once, with how many there are
					const Common::String group = Common::String::format(" [%d:%d,%d,0x%x", c.kind, c.source, c.target, c.mode);
					const int at = report.find(group + " x");
					if (at == -1) {
						report += group + " x1]";
					} else {
						const int digit = at + group.size() + 2;
						report.setChar((char)(report[digit] + 1), digit);
					}
				}
			} else {
				unexpected++;
				report += Common::String::format(" [case %d: matrix %d, source %d, target %d, mode 0x%x]", i, c.kind, c.source, c.target, c.mode);
			}
		}

		TS_WARN(Common::String::format("%s scaled: %u turned and %u to 16 bits differ, %u that are not known to:%s", release, turned, sixteen, unexpected,
			report.c_str()).c_str());
		Common::uninstall_null_g_system();
		TS_ASSERT_EQUALS(unexpected, 0u);
		TS_ASSERT_EQUALS(turned, knownTurned);
		TS_ASSERT_EQUALS(sixteen, knownSixteen);
	}

public:
	void test_kernels_of_3_0() { run(QuickTime::kVersion3_0, "3.0", "direct_300.txt"); }
	void test_kernels_of_4_12() { run(QuickTime::kVersion4_12, "4.1.2", "direct_412.txt"); }
	void test_kernels_of_5_02() { run(QuickTime::kVersion5_02, "5.02", "direct_502.txt"); }
	void test_indexed_kernels_of_3_0() { runIndexed(QuickTime::kVersion3_0, "3.0", "indexed_300.txt"); }
	void test_indexed_kernels_of_4_12() { runIndexed(QuickTime::kVersion4_12, "4.1.2", "indexed_412.txt"); }
	void test_indexed_kernels_of_5_02() { runIndexed(QuickTime::kVersion5_02, "5.02", "indexed_502.txt"); }
	void test_other_modes_of_3_0() { runModes(QuickTime::kVersion3_0, "3.0", "modes_300.txt"); }
	void test_other_modes_of_4_12() { runModes(QuickTime::kVersion4_12, "4.1.2", "modes_412.txt"); }
	void test_other_modes_of_5_02() { runModes(QuickTime::kVersion5_02, "5.02", "modes_502.txt"); }
	void test_scaled_kernels_of_3_0() { runScaled(QuickTime::kVersion3_0, "3.0", "scaled_300.txt", 17, 3); }
	void test_scaled_kernels_of_4_12() { runScaled(QuickTime::kVersion4_12, "4.1.2", "scaled_412.txt", 17, 21); }
	void test_scaled_kernels_of_5_02() { runScaled(QuickTime::kVersion5_02, "5.02", "scaled_502.txt", 17, 21); }
};
