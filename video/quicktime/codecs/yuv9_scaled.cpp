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

#include "video/quicktime/codecs/yuv9_scaled.h"

#include "common/util.h"

#include "video/quicktime/codecs/qt_codecs.h"

namespace QuickTime {

namespace {

// The contribution of a chroma value to a component, in levels of luma: the number that the sample
// stands for rounded to the nearest whole one, the halves up
int16 chromaTerm(int value, double factor) {
	const double biased = (double)value * factor + 1024.5;
	return (int16)((int64)biased - 1024);
}

// The coordinates that a table holds stay between the ends of the picture; a number below the lower
// end is taken as a large one and goes to the upper end
int clampCoordinate(uint32 value, uint32 minimum, uint32 maximum) {
	if (value < minimum)
		return (int)minimum;

	return value > maximum ? (int)maximum : (int)value;
}

// The offsets that a pass over the rows takes from the table of noise, one for each pixel. The cursor
// looks at where it is at the start of each row and of each block of four pixels, and when it is
// within 12 entries of the end of the table it goes back to an entry near the start, which is 17
// entries further each time.
class NoiseCursor {
public:
	NoiseCursor(const int8 *table, int start) : _table(table), _position(start), _restart(17) {}

	void checkEnd() {
		if (_position >= LumaNoise::kSize - 12) {
			_position = _restart;
			_restart = (_restart + 17) % 127;
		}
	}

	int next() { return _table[_position++]; }
	int at(int index) const { return _table[_position + index]; }
	void skip(int count) { _position += count; }

private:
	const int8 *_table;
	int _position;
	int _restart;
};

// What a pixel is made of: the luma, and the chroma as the indices of the tables
struct Sample {
	int luma;
	int blue;
	int red;
};

} // End of anonymous namespace

/**
 * The conversion of one row of pixels: the pieces that the row is cut into, which differ in what they
 * take for the chroma of a pixel.
 */
class Yuv9Scaler::Row {
public:
	Row(const Tables &tables, const Graphics::PixelFormat &format, bool quietsNumbers) :
			_tables(tables), _format(format), _sixteen(format.bytesPerPixel == 2), _triples(format.bytesPerPixel == 3), _quiet(quietsNumbers), _pairLayout(0), _rows(nullptr) {
		if (quietsNumbers && format.bytesPerPixel == 4 && format.rShift == 8 && format.gShift == 16 && format.bShift == 24)
			_pairLayout = 1;
		else if (quietsNumbers && format.bytesPerPixel == 4 && format.bShift == 8 && format.gShift == 16 && format.rShift == 24)
			_pairLayout = 2;
	}

	void convert(byte *out, int count, const Rows &rows, const Position *columns, NoiseCursor *noise) {
		_rows = &rows;
		if (_sixteen)
			convertWords(out, count, columns, noise);
		else if (_triples)
			convertTriples(out, count, columns);
		else
			convertPixels(out, count, columns);
	}

private:
	Sample sampleAt(const Position &column) const {
		Sample sample;
		sample.luma = _rows->luma[column.first >> 1];
		sample.blue = _rows->blue[column.first >> 2];
		sample.red = _rows->red[column.first >> 2];
		const int middle = (column.first + column.second) >> 3;
		sample.luma += _rows->lumaSecond[column.second >> 1];
		sample.blue += _rows->blue[middle];
		sample.red += _rows->red[middle];

		return sample;
	}

	int lumaAt(const Position &column) const {
		return _rows->luma[column.first >> 1] + _rows->lumaSecond[column.second >> 1];
	}

	int level(int index) const {
		const int precision = _sixteen ? 1 : 0;
		if (index < _tables.low)
			return 0;

		return index >= _tables.high ? (precision ? 31 : 255) : _tables.level[precision][index - _tables.low];
	}

	uint32 pixelOf(const Sample &sample, int noise, int &red, int &green, int &blue) const {
		const int luma = sample.luma + noise;
		red = level(luma + _tables.redFromCr[sample.red]);
		green = level(_tables.greenFromCb[sample.blue] + luma + _tables.greenFromCr[sample.red]);
		blue = level(luma + _tables.blueFromCb[sample.blue]);
		if (_sixteen)
			return ((uint32)red << _format.rShift) | ((uint32)green << (_format.gShift + 3 - _format.gLoss)) | ((uint32)blue << _format.bShift);

		return _format.RGBToColor((uint8)red, (uint8)green, (uint8)blue);
	}

	void convertWords(byte *out, int count, const Position *columns, NoiseCursor *noise) {
		int head = count;
		int blocks = 0;

		if (count > 6) {
			head = (int)((0u - (uint32)((uintptr)out / 2)) & 3);
			blocks = (count - head) / 4;
		}

		int tail = count - head - 4 * blocks;
		uint16 *words = (uint16 *)out;
		int red, green, blue;
		int x = 0;

		noise->checkEnd();
		for (int i = 0; i < head; i++, x++)
			words[x] = (uint16)pixelOf(sampleAt(columns[x]), noise->next(), red, green, blue);

		for (int i = 0; i < blocks; i++, x += 4) {
			noise->checkEnd();

			// the pixels of a pair take the chroma of the first one, the luma is their own
			Sample samples[4];
			samples[0] = sampleAt(columns[x]);
			samples[2] = sampleAt(columns[x + 2]);
			samples[1] = samples[0];
			samples[3] = samples[2];
			samples[1].luma = lumaAt(columns[x + 1]);
			samples[3].luma = lumaAt(columns[x + 3]);

			uint32 pixels[4];
			for (int k = 0; k < 4; k++)
				pixels[k] = pixelOf(samples[k], noise->at(k), red, green, blue);

			noise->skip(4);
			for (int k = 0; k < 4; k++)
				words[x + k] = (uint16)pixels[k];
		}

		for (int i = 0; i < tail; i++, x++)
			words[x] = (uint16)pixelOf(sampleAt(columns[x]), noise->next(), red, green, blue);
	}

	// The pixels of 24 bits, blue first: a row of at most 14 pixels is all head, otherwise the head takes
	// the pixels that bring the row to an address of a multiple of eight bytes and the blocks of eight
	// pixels, four pairs that share their chroma, are stored as three numbers of 64 bits
	void convertTriples(byte *out, int count, const Position *columns) {
		static const int kHeadPixels[8] = {0, 5, 2, 7, 4, 1, 6, 3};
		int head = count;
		int blocks = 0;
		if (count > 14) {
			head = kHeadPixels[(uintptr)out & 7];
			blocks = (count - head) >> 3;
		}

		const int tail = count - head - 8 * blocks;
		int red, green, blue;
		int x = 0;

		for (int i = 0; i < head; i++, x++) {
			pixelOf(sampleAt(columns[x]), 0, red, green, blue);
			storeTriple(out + 3 * x, red, green, blue);
		}

		for (int i = 0; i < blocks; i++, x += 8) {
			byte block[24];

			for (int pair = 0; pair < 4; pair++) {
				Sample first = sampleAt(columns[x + 2 * pair]);
				Sample second = first;
				second.luma = lumaAt(columns[x + 2 * pair + 1]);

				pixelOf(first, 0, red, green, blue);
				storeTriple(block + 6 * pair, red, green, blue);
				pixelOf(second, 0, red, green, blue);
				storeTriple(block + 6 * pair + 3, red, green, blue);
			}

			// moved through the floating point unit, which turns a signalling not-a-number into a quiet one
			for (int quad = 0; quad < 3; quad++) {
				byte *bytes = block + 8 * quad;
				const uint32 low = (uint32)bytes[0] | ((uint32)bytes[1] << 8) | ((uint32)bytes[2] << 16) | ((uint32)bytes[3] << 24);
				uint32 high = (uint32)bytes[4] | ((uint32)bytes[5] << 8) | ((uint32)bytes[6] << 16) | ((uint32)bytes[7] << 24);
				if (_quiet && (high & 0x7FF80000u) == 0x7FF00000u && ((high & 0x000FFFFFu) | low) != 0)
					bytes[6] |= 0x08;
			}

			memcpy(out + 3 * x, block, sizeof(block));
		}

		for (int i = 0; i < tail; i++, x++) {
			pixelOf(sampleAt(columns[x]), 0, red, green, blue);
			storeTriple(out + 3 * x, red, green, blue);
		}
	}

	static void storeTriple(byte *pixel, int red, int green, int blue) {
		pixel[0] = (byte)blue;
		pixel[1] = (byte)green;
		pixel[2] = (byte)red;
	}

	void convertPixels(byte *out, int count, const Position *columns) {
		int head = count;
		int blocks = 0;
		if (count > 2) {
			head = (int)((0u - (uint32)((uintptr)out / 4)) & 1);
			blocks = (count - head) / 2;
		}

		int tail = count - head - 2 * blocks;
		uint32 *pixels = (uint32 *)out;
		int red, green, blue;
		int x = 0;

		for (int i = 0; i < head; i++, x++)
			pixels[x] = pixelOf(sampleAt(columns[x]), 0, red, green, blue);

		for (int i = 0; i < blocks; i++, x += 2) {
			Sample samples[2];
			samples[0] = sampleAt(columns[x]);
			samples[1] = samples[0];
			samples[1].luma = lumaAt(columns[x + 1]);

			const uint32 first = pixelOf(samples[0], 0, red, green, blue);
			int lastRed, lastGreen, lastBlue;
			uint32 last = pixelOf(samples[1], 0, lastRed, lastGreen, lastBlue);

			// the pair is moved as a number of 64 bits through the floating point unit, which turns a
			// signalling not-a-number into a quiet one: the fourth bit of the green of the last pixel
			if (_pairLayout != 0) {
				const uint32 lowWord = _pairLayout == 1 ? (((uint32)red << 8) | ((uint32)green << 16) | ((uint32)blue << 24)) :
					(((uint32)blue << 8) | ((uint32)green << 16) | ((uint32)red << 24));
				const uint32 highWord = _pairLayout == 1 ? (((uint32)lastRed << 8) | ((uint32)lastGreen << 16) | ((uint32)lastBlue << 24)) :
					(((uint32)lastBlue << 8) | ((uint32)lastGreen << 16) | ((uint32)lastRed << 24));
				if ((highWord & 0x7FF80000u) == 0x7FF00000u && ((highWord & 0x000FFFFFu) | lowWord) != 0)
					last = _format.RGBToColor((uint8)lastRed, (uint8)(lastGreen | 0x08), (uint8)lastBlue);
			}
			pixels[x] = first;
			pixels[x + 1] = last;
		}

		for (int i = 0; i < tail; i++, x++)
			pixels[x] = pixelOf(sampleAt(columns[x]), 0, red, green, blue);
	}

	const Tables &_tables;
	const Graphics::PixelFormat &_format;
	const bool _sixteen;
	const bool _triples;
	const bool _quiet;
	int _pairLayout;
	const Rows *_rows;
};

Yuv9Scaler::Yuv9Scaler() : _doubleNoise(8) {
	buildTables(_double, 1);
}

void Yuv9Scaler::buildTables(Tables &tables, int shift) {
	// the levels 16 to 235 of luma, or the sums of two of them, are spread over 0 to 255, and the
	// value is rounded; a component of a display of 15 bits keeps its top five bits
	tables.low = 16 << shift;
	tables.high = 236 << shift;
	const double span = (double)(tables.high - tables.low - 1);
	for (int i = tables.low; i < tables.high; i++) {
		const uint32 value = (uint32)(int64)((double)(i - tables.low) / span * 255.0 + 0.5);
		tables.level[0][i - tables.low] = (byte)value;
		tables.level[1][i - tables.low] = (byte)(value >> 3);
	}

	// the chroma values go from 0 to 255, or for the sums of two of them from 0 to 510; none is
	// the number that stands for no colour but the middle of the range
	const int middle = 128 << shift;
	for (int i = 0; i < (256 << shift); i++) {
		tables.blueFromCb[i] = chromaTerm(i - middle, 1.733);
		tables.greenFromCb[i] = chromaTerm(i - middle, -0.337);
		tables.redFromCr[i] = chromaTerm(i - middle, 1.371);
		tables.greenFromCr[i] = chromaTerm(i - middle, -0.698);
	}
}

void Yuv9Scaler::widen(const byte *plane, int pitch, int columns, int rows, Common::Array<byte> &widened) const {
	// Each row of the plane makes two: the row itself with a sample between every two of its
	// samples, and a row in between the one that was made from it and the next one (the last row is
	// repeated).
	const int widenedPitch = columns * 2;
	widened.resize(widenedPitch * rows * 2);

	for (int row = 0; row < rows; row++) {
		const byte *source = plane + row * pitch;
		byte *out = widened.data() + row * 2 * widenedPitch;
		for (int i = 0; i < columns - 1; i++) {
			out[2 * i] = source[i];
			out[2 * i + 1] = (byte)((source[i] + source[i + 1]) >> 1);
		}

		out[2 * columns - 2] = source[columns - 1];
		out[2 * columns - 1] = source[columns - 1];
	}

	for (int row = 0; row < rows; row++) {
		const byte *first = widened.data() + row * 2 * widenedPitch;
		byte *between = widened.data() + (row * 2 + 1) * widenedPitch;
		if (row == rows - 1) {
			memcpy(between, first, widenedPitch);
			continue;
		}

		const byte *second = first + 2 * widenedPitch;
		for (int i = 0; i < widenedPitch; i++)
			between[i] = (byte)((first[i] + second[i]) >> 1);
	}
}

// The columns that a picture that is made larger covers: a run of columns of the target takes the same
// column of the picture, and the columns of a run take the next column of the picture as their second
// sample after the first half of it. The two tables, which the rows of even and odd place use, differ
// by where the odd column of a run goes. The picture is cut into blocks of eight columns, and the last
// column of one is not used as a first sample for more than a column when the tables are made so.
void Yuv9Scaler::buildEnlargedColumns(int step, int start, int count, int minimum, int maximum) {
	bool toggle = true;
	int firstIndex = 0;
	int secondIndex = 0;
	int position = start;
	int source = start >> 16;

	while (count > 0) {
		unsigned run = 0;
		int next;

		do {
			position += step;
			next = position >> 16;
			run++;
		} while (next == source);

		unsigned firstRepeat = run >> 1;
		unsigned secondRepeat = run >> 1;
		unsigned firstAdvance = run >> 1;
		unsigned secondAdvance = run >> 1;

		if (run & 1) {
			if (toggle) {
				firstRepeat++;
				secondAdvance++;
			} else {
				firstAdvance++;
				secondRepeat++;
			}

			toggle = !toggle;
		} else if (run > 2) {
			firstRepeat++;
			firstAdvance--;
		}

		if (((uint32)source & 7) == 7) {
			if (run == 1) {
				firstRepeat = 0;
				firstAdvance = 1;
				secondRepeat = 0;
				secondAdvance = 1;
			} else {
				firstRepeat = 1;
				firstAdvance = run - 1;
				secondRepeat = 1;
				secondAdvance = run - 1;
			}
		}

		const int here = clampCoordinate((uint32)source, (uint32)minimum, (uint32)maximum) << 1;
		const int there = clampCoordinate((uint32)next, (uint32)minimum, (uint32)maximum) << 1;
		for (unsigned i = 0; i < firstRepeat && firstIndex < count; i++, firstIndex++) {
			_firstColumns[firstIndex].first = here;
			_firstColumns[firstIndex].second = here;
		}

		for (unsigned i = 0; i < secondRepeat && secondIndex < count; i++, secondIndex++) {
			_secondColumns[secondIndex].first = here;
			_secondColumns[secondIndex].second = here;
		}

		for (unsigned i = 0; i < firstAdvance && firstIndex < count; i++, firstIndex++) {
			_firstColumns[firstIndex].first = here;
			_firstColumns[firstIndex].second = there;
		}

		for (unsigned i = 0; i < secondAdvance && secondIndex < count; i++, secondIndex++) {
			_secondColumns[secondIndex].first = here;
			_secondColumns[secondIndex].second = there;
		}

		source = next;
		if (firstIndex >= count)
			break;
	}
}

// The columns that a picture that is made smaller covers: a column of the target takes the column of
// the picture at its middle, and the one half a step on, both of them kept within the picture.
void Yuv9Scaler::buildReducedColumns(int step, int start, int count, int minimum, int maximum, int rounding) {
	const int halfStep = step / 2;
	int position = start + rounding;
	int halfPosition = halfStep + start + rounding;

	for (int i = 0; i < count; i++) {
		Position entry;
		entry.first = clampCoordinate((uint32)(position >> 16), (uint32)minimum, (uint32)maximum);
		entry.second = clampCoordinate((uint32)(halfPosition >> 16), (uint32)minimum, (uint32)maximum);
		position += step;
		halfPosition += step;

		// the last column of a block of eight keeps to the same column and goes on by one
		if ((entry.first & 7) == 7 && entry.second == entry.first)
			entry.second = clampCoordinate((uint32)entry.first + 1, (uint32)minimum, (uint32)maximum);

		entry.first <<= 1;
		entry.second <<= 1;
		_firstColumns[i] = entry;
		_secondColumns[i] = entry;
	}
}

void Yuv9Scaler::buildColumns(int step, int start, int count, int minimum, int maximum, bool separate, int rounding) {
	_firstColumns.resize(count);
	_secondColumns.resize(count);
	if (step < 0x10000)
		buildEnlargedColumns(step, start, count, minimum, maximum);
	else
		buildReducedColumns(step, start, count, minimum, maximum, rounding);

	// the rows of odd place use the same columns unless the picture is made much larger
	if (!separate) {
		for (int i = 0; i < count; i++)
			_secondColumns[i] = _firstColumns[i];
	}
}

// The rows are made the way the columns are, with one table, and the coordinates are not shifted.
void Yuv9Scaler::buildRows(int step, int start, int count, int minimum, int maximum) {
	_rowTable.resize(count);
	if (step < 0x10000) {
		bool toggle = true;
		int position = start;
		int source = start >> 16;
		int index = 0;

		while (count > 0) {
			unsigned run = 0;
			int next;

			do {
				position += step;
				next = position >> 16;
				run++;
			} while (next == source);

			unsigned repeatRows = run >> 1;
			unsigned advanceRows = run >> 1;
			if (run & 1) {
				if (toggle)
					repeatRows++;
				else
					advanceRows++;

				toggle = !toggle;
			}

			if (((uint32)source & 7) == 7) {
				if (run == 1) {
					repeatRows = 0;
					advanceRows = 1;
				} else {
					repeatRows = 1;
					advanceRows = run - 1;
				}
			}

			const int here = (uint16)clampCoordinate((uint32)source, (uint32)minimum, (uint32)maximum);
			const int there = (uint16)clampCoordinate((uint32)next, (uint32)minimum, (uint32)maximum);
			for (unsigned i = 0; i < repeatRows && index < count; i++, index++) {
				_rowTable[index].first = here;
				_rowTable[index].second = here;
			}

			for (unsigned i = 0; i < advanceRows && index < count; i++, index++) {
				_rowTable[index].first = here;
				_rowTable[index].second = there;
			}

			source = next;
			if (index >= count)
				break;
		}
	} else {
		const int halfStep = step / 2;
		int position = start;
		for (int i = 0; i < count; i++) {
			const int first = CLIP<int>(position >> 16, minimum, maximum);
			const int second = CLIP<int>((halfStep + position) >> 16, minimum, maximum);
			position += step;
			_rowTable[i].first = first;
			_rowTable[i].second = second;
			if ((first & 7) == 7 && second == first)
				_rowTable[i].second = CLIP<int>(first + 1, minimum, maximum);
		}
	}
}

bool Yuv9Scaler::convert(const byte *luma, int lumaPitch, const byte *u, const byte *v, int chromaPitch, int width, int height,
		const Common::Rect &source, const Common::Rect &target, const Common::Rect &visible, int32 xScale, int32 yScale,
		bool quietsNumbers, Graphics::Surface &destination) {
	const int bytes = destination.format.bytesPerPixel;
	if ((bytes < 2 || bytes > 4) || xScale <= 0 || yScale <= 0 || visible.isEmpty() || target.isEmpty() || width <= 0 || height <= 0)
		return false;

	Common::Rect bounds = source;
	bounds.clip(Common::Rect(width, height));
	if (bounds.isEmpty() || source.isEmpty())
		return false;

	// the steps from one pixel of the target to the next, in numbers of pixels of the part drawn
	const int32 xStep = fixedPointQuotient((int32)((uint32)source.width() << 16), (int32)((uint32)target.width() << 16));
	const int32 yStep = fixedPointQuotient((int32)((uint32)source.height() << 16), (int32)((uint32)target.height() << 16));
	if (xStep <= 0 || yStep <= 0)
		return false;

	// a picture that is made much larger takes its columns for the rows of odd place from a table of its own
	const bool separate = fixedPointQuotient(0x10000, xScale) <= 0x6000;

	const int columnCount = target.width() + (target.width() & 1);
	const int rowCount = (target.height() + 3) & ~3;
	// two samples are taken for each pixel: the columns are those of the middle of the pixel
	buildColumns(xStep, (int32)((uint32)source.left << 16), columnCount, bounds.left, bounds.right - 1, separate, 0x7FFF);
	buildRows(yStep, (int32)((uint32)source.top << 16), rowCount, bounds.top, bounds.bottom - 1);

	const int chromaColumns = (width + 3) / 4;
	const int chromaRows = (height + 3) / 4;
	widen(u, chromaPitch, chromaColumns, chromaRows, _widenedU);
	widen(v, chromaPitch, chromaColumns, chromaRows, _widenedV);
	const int widenedPitch = chromaColumns * 2;

	const int8 *noiseTable = _doubleNoise.offsets();
	Row row(_double, destination.format, quietsNumbers);

	// the rows of even place are converted first and then the ones of odd place, and each pass takes
	// the offsets of the noise from a place of its own
	const int firstRow = visible.top - target.top;
	const int lastRow = visible.bottom - target.top - 1;
	const int leftOffset = visible.left - target.left;
	const int count = MIN<int>(visible.width(), destination.w);
	for (int pass = 0; pass < 2; pass++) {
		NoiseCursor noise(noiseTable, (pass + 1) * (LumaNoise::kSize / 4));
		for (int y = firstRow; y <= lastRow; y++) {
			if ((y & 1) != pass || y < 0 || y >= rowCount || y - firstRow >= destination.h)
				continue;

			Rows rows;
			rows.luma = luma + lumaPitch * _rowTable[y].first;
			rows.lumaSecond = luma + lumaPitch * _rowTable[y].second;
			rows.blue = _widenedU.data() + widenedPitch * (_rowTable[y].first >> 1);
			rows.red = _widenedV.data() + widenedPitch * (_rowTable[y].first >> 1);

			const Position *columns = (pass ? _secondColumns : _firstColumns).data() + leftOffset;
			row.convert((byte *)destination.getBasePtr(0, y - firstRow), count, rows, columns, &noise);
		}
	}

	return true;
}

} // End of namespace QuickTime
