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

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/memstream.h"
#include "common/str.h"

#include "video/quicktime/legacy/data_handler.h"

// The reference lines are the output of the original QuickTime data handler for the same calls on
// the same file: after every call the answer, the places that the reader and the device are at and
// the blocks that the cache holds, in the order of the file and in the order of use.

namespace QuickTimeLegacyDataHandlerTest {

using namespace QuickTimeLegacy;

class ManualClock : public QuickTime::Clock {
public:
	ManualClock() : _now(1000) {}
	uint32 millis() override { return _now; }
	uint32 _now;
};

// The file that the reference lines were made from: 400000 bytes, or the first 5000
byte patternByte(uint32 i) {
	return (byte)((i * 31 + (i >> 8) * 7 + (i >> 16)) & 0xFF);
}

uint32 hashOf(const byte *data, int32 count) {
	uint32 hash = 2166136261u;
	for (int32 i = 0; i < count; i++)
		hash = (hash ^ data[i]) * 16777619u;

	return hash;
}

int32 number(const char *&text) {
	bool negative = *text == '-';
	if (negative)
		text++;

	int32 value = 0;
	while (*text >= '0' && *text <= '9')
		value = value * 10 + (*text++ - '0');

	if (*text == ':')
		text++;

	return negative ? -value : value;
}

const char *const kForward11[] = {
	"0 o:n => handle 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:100 => 100 hash=56641485 | pos=100 prev=0 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:100:3000 => 3000 hash=47870da5 | pos=3100 prev=100 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:20000:500 => 500 hash=596cd845 | pos=20500 prev=3100 dev=32768"
	" sorted=[0,16384] mru=[16384,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 t:1 => 1 | pos=20500 prev=3100 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 w:50 => | pos=20500 prev=3100 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"50 t:1 => 0 | pos=20500 prev=20500 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"50 r:30000:70000 => 70000 hash=3491c125 | pos=100000 prev=20500 dev=114688"
	" sorted=[0,16384,32768,49152,65536,81920,98304] mru=[98304,81920,65536,49152,32768,16384,0] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"50 r:100:10 => 10 hash=31c07a00 | pos=110 prev=100000 dev=114688"
	" sorted=[0,16384,32768,49152,65536,81920,98304] mru=[0,98304,81920,65536,49152,32768,16384] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"50 t:0 => 0 | pos=110 prev=100000 dev=114688"
	" sorted=[0,16384,32768,49152,65536,81920,98304] mru=[0,98304,81920,65536,49152,32768,16384] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"50 r:300000:70000 => 70000 hash=13108065 | pos=370000 prev=110 dev=376832"
	" sorted=[0,81920,98304,294912,311296,327680,344064,360448] mru=[360448,344064,327680,311296,294912,0,98304,81920] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"50 r:399000:5000 => 5000 hash=d877c9b5 | pos=404000 prev=370000 dev=400000"
	" sorted=[0,98304,294912,311296,327680,344064,360448,393216] mru=[393216,360448,344064,327680,311296,294912,0,98304] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"50 r:399000:1000 => 1000 hash=14337135 | pos=400000 prev=404000 dev=400000"
	" sorted=[0,98304,294912,311296,327680,344064,360448,393216] mru=[393216,360448,344064,327680,311296,294912,0,98304] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kReserve11[] = {
	"0 o:n => handle 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:100 => 100 hash=56641485 | pos=100 prev=0 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 c:100000:60000:2000 => 1 | pos=100 prev=0 dev=16384"
	" sorted=[0] mru=[0] res=[16384@20,32768@242,49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 w:30 => | pos=100 prev=0 dev=16384"
	" sorted=[0] mru=[0] res=[16384@20,32768@242,49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"30 t:0 => 1 | pos=100 prev=0 dev=32768"
	" sorted=[0,16384] mru=[16384,0] res=[32768@242,49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"30 w:30 => | pos=100 prev=0 dev=32768"
	" sorted=[0,16384] mru=[16384,0] res=[32768@242,49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"60 t:0 => 0 | pos=100 prev=0 dev=32768"
	" sorted=[0,16384] mru=[16384,0] res=[32768@242,49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"60 t:0 => 0 | pos=100 prev=0 dev=32768"
	" sorted=[0,16384] mru=[16384,0] res=[32768@242,49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"60 w:200 => | pos=100 prev=0 dev=32768"
	" sorted=[0,16384] mru=[16384,0] res=[32768@242,49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"260 t:0 => 1 | pos=100 prev=0 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] res=[49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"260 t:0 => 0 | pos=100 prev=0 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] res=[49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"260 t:0 => 0 | pos=100 prev=0 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] res=[49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"260 w:500 => | pos=100 prev=0 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] res=[49152@464,65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"760 t:0 => 1 | pos=100 prev=0 dev=65536"
	" sorted=[0,16384,32768,49152] mru=[49152,32768,16384,0] res=[65536@686,81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"760 t:0 => 1 | pos=100 prev=0 dev=81920"
	" sorted=[0,16384,32768,49152,65536] mru=[65536,49152,32768,16384,0] res=[81920@908,98304@1130,114688@1352,131072@1574,147456@1796] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"760 r:100000:60000 => 60000 hash=043db785 | pos=160000 prev=100 dev=163840"
	" sorted=[32768,49152,65536,81920,98304,114688,131072,147456] mru=[147456,131072,114688,98304,81920,65536,49152,32768] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"760 t:0 => 0 | pos=160000 prev=100 dev=163840"
	" sorted=[32768,49152,65536,81920,98304,114688,131072,147456] mru=[147456,131072,114688,98304,81920,65536,49152,32768] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"760 c:0:0:0 => 0 | pos=160000 prev=100 dev=163840"
	" sorted=[32768,49152,65536,81920,98304,114688,131072,147456] mru=[147456,131072,114688,98304,81920,65536,49152,32768] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"760 t:0 => 0 | pos=160000 prev=100 dev=163840"
	" sorted=[32768,49152,65536,81920,98304,114688,131072,147456] mru=[147456,131072,114688,98304,81920,65536,49152,32768] res=[] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kHandle11[] = {
	"0 o:h:8 => handle 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 c:0:30000:500 => 1 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[0@20,16384@270] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 w:10 => | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[0@20,16384@270] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"10 t:0 => 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[0@20,16384@270] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"10 t:1 => 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[0@20,16384@270] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"10 w:100 => | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[0@20,16384@270] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"110 t:0 => 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[0@20,16384@270] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"110 t:0 => 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[0@20,16384@270] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"110 c:0:0:0 => 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"110 p:0:70000 => 1 | pos=0 prev=0 dev=81920"
	" sorted=[0,16384,32768,49152,65536] mru=[65536,49152,32768,16384,0] res=[] blocks=8"
	" size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"110 t:1 => 0 | pos=0 prev=0 dev=81920"
	" sorted=[0,16384,32768,49152,65536] mru=[65536,49152,32768,16384,0] res=[] blocks=8"
	" size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"110 r:0:30000 => 30000 hash=794c2355 | pos=30000 prev=0 dev=81920"
	" sorted=[0,16384,32768,49152,65536] mru=[16384,0,65536,49152,32768] res=[] blocks=8"
	" size=399992 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kSeek11[] = {
	"0 o:n => handle 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 s:0:1000 => 1000 | pos=1000 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:-1:100 => 100 hash=0fcb0335 | pos=1100 prev=1000 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 s:1:200 => 1300 | pos=1300 prev=1000 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:-1:50 => 50 hash=c21939b0 | pos=1350 prev=1300 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 s:2:-100 => 399900 | pos=399900 prev=1300 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:-1:100 => 100 hash=ad9ede85 | pos=400000 prev=399900 dev=400000"
	" sorted=[0,393216] mru=[393216,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 s:2:1 => -1 | pos=400000 prev=399900 dev=400000"
	" sorted=[0,393216] mru=[393216,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 s:0:-1 => -1 | pos=400000 prev=399900 dev=400000"
	" sorted=[0,393216] mru=[393216,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 s:3:0 => -1 | pos=400000 prev=399900 dev=400000"
	" sorted=[0,393216] mru=[393216,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:-1:10 => 10 hash=404ba46d | pos=400010 prev=400000 dev=400000"
	" sorted=[0,393216] mru=[393216,0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kEnd11[] = {
	"0 o:n => handle 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:5000 => 5000 hash=51724675 | pos=5000 prev=0 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:4990:100 => 100 hash=2f4fa040 | pos=5090 prev=5000 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:5000:10 => 10 hash=404ba46d | pos=5010 prev=5090 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:5001:10 => -1 hash=00000000 | pos=5001 prev=5010 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:6000:10 => -1 hash=00000000 | pos=6000 prev=5001 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:0 => 0 hash=00000000 | pos=0 prev=6000 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:10:-5 => -1 hash=00000000 | pos=10 prev=0 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:-1:20 => 20 hash=13606679 | pos=30 prev=10 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 t:1 => 0 | pos=30 prev=30 dev=5000"
	" sorted=[0] mru=[0] res=[] blocks=8 size=5000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kTakeover11[] = {
	"0 o:n => handle 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:10 => 10 hash=fd5af140 | pos=10 prev=0 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => handle 1 | pos=0 prev=0 dev=16384"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:20000:10 => 10 hash=cc672c24 | pos=20010 prev=0 dev=32768"
	" sorted=[16384] mru=[16384] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => handle 2 | pos=0 prev=0 dev=32768"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:40000:10 => 10 hash=b07f3b90 | pos=40010 prev=0 dev=49152"
	" sorted=[32768] mru=[32768] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => handle 3 | pos=0 prev=0 dev=49152"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:60000:10 => 10 hash=85fad38c | pos=60010 prev=0 dev=65536"
	" sorted=[49152] mru=[49152] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => handle 4 | pos=0 prev=0 dev=65536"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:80000:10 => 10 hash=db830ab4 | pos=80010 prev=0 dev=81920"
	" sorted=[65536] mru=[65536] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => handle 5 | pos=0 prev=0 dev=81920"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:100000:10 => 10 hash=a44ff750 | pos=100010 prev=0 dev=114688"
	" sorted=[81920,98304] mru=[98304,81920] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => handle 6 | pos=0 prev=0 dev=114688"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:120000:10 => 10 hash=d79336dc | pos=120010 prev=0 dev=131072"
	" sorted=[114688] mru=[114688] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => handle 7 | pos=0 prev=0 dev=131072"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:140000:10 => 10 hash=ef5ed720 | pos=140010 prev=0 dev=147456"
	" sorted=[131072] mru=[131072] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 w:140000 => | pos=140010 prev=0 dev=147456"
	" sorted=[131072] mru=[131072] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"140000 o:n => handle 8 | pos=0 prev=0 dev=147456"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"140000 r:5:5 => 5 hash=01d0848a | pos=10 prev=0 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"140000 u:0 => | pos=10 prev=0 dev=16384 nocache size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"140000 r:0:100 => 100 hash=56641485 | pos=100 prev=10 dev=100 nocache"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"140000 u:8 => | pos=10 prev=0 dev=100"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"140000 z => 0",
	"140000 u:0 => | pos=100 prev=10 dev=100"
	" sorted=[] mru=[] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"140000 r:0:5 => 5 hash=3b040abb | pos=5 prev=100 dev=16384"
	" sorted=[0] mru=[0] res=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kForward201[] = {
	"0 o:n => error 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:20000 => 20000 hash=d190fea5 | pos=20000 prev=0 dev=32768"
	" sorted=[0,16384] mru=[16384,0] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 w:100 => | pos=20000 prev=0 dev=32768"
	" sorted=[0,16384] mru=[16384,0] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"100 t:1 => | pos=20000 prev=0 dev=49152"
	" sorted=[16384,32768] mru=[32768,16384] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"100 r:20000:20000 => 20000 hash=b7f5eaa5 | pos=40000 prev=20000 dev=49152"
	" sorted=[16384,32768] mru=[32768,16384] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"100 w:100 => | pos=40000 prev=20000 dev=49152"
	" sorted=[16384,32768] mru=[32768,16384] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"200 t:1 => | pos=40000 prev=20000 dev=65536"
	" sorted=[32768,49152] mru=[49152,32768] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"200 w:100 => | pos=40000 prev=20000 dev=65536"
	" sorted=[32768,49152] mru=[49152,32768] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"300 t:1 => | pos=40000 prev=20000 dev=81920"
	" sorted=[32768,49152,65536] mru=[65536,49152,32768] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"300 r:40000:20000 => 20000 hash=ce7f3ea5 | pos=60000 prev=40000 dev=81920"
	" sorted=[32768,49152,65536] mru=[49152,32768,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"300 w:200 => | pos=60000 prev=40000 dev=81920"
	" sorted=[32768,49152,65536] mru=[49152,32768,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"500 t:1 => | pos=60000 prev=40000 dev=98304"
	" sorted=[49152,65536,81920] mru=[81920,49152,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"500 t:1 => | pos=60000 prev=40000 dev=98304"
	" sorted=[49152,65536,81920] mru=[81920,49152,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"500 t:1 => | pos=60000 prev=40000 dev=98304"
	" sorted=[49152,65536,81920] mru=[81920,49152,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"500 r:60000:100 => 100 hash=35a5c4c9 | pos=60100 prev=60000 dev=98304"
	" sorted=[49152,65536,81920] mru=[49152,81920,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"500 w:300 => | pos=60100 prev=60000 dev=98304"
	" sorted=[49152,65536,81920] mru=[49152,81920,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"800 t:1 => | pos=60100 prev=60000 dev=114688"
	" sorted=[49152,65536,81920,98304] mru=[98304,49152,81920,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"800 t:1 => | pos=60100 prev=60000 dev=114688"
	" sorted=[49152,65536,81920,98304] mru=[98304,49152,81920,65536] blocks=8"
	" size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kRate201[] = {
	"0 o:n => error 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:40000 => 40000 hash=197964c5 | pos=40000 prev=0 dev=49152"
	" sorted=[0,16384,32768] mru=[32768,16384,0] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 d:100000 => 0 | pos=40000 prev=0 dev=49152"
	" sorted=[] mru=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:100 => 100 hash=56641485 | pos=100 prev=40000 dev=16384"
	" sorted=[0] mru=[0] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 d:200000 => 0 | pos=100 prev=40000 dev=16384"
	" sorted=[] mru=[] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:100 => 100 hash=56641485 | pos=100 prev=100 dev=16384"
	" sorted=[0] mru=[0] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 d:900000 => 0 | pos=100 prev=100 dev=16384"
	" sorted=[] mru=[] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:200000:10 => 10 hash=da12b41c | pos=200010 prev=100 dev=212992"
	" sorted=[196608] mru=[196608] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 w:300 => | pos=200010 prev=100 dev=212992"
	" sorted=[196608] mru=[196608] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"300 t:1 => | pos=200010 prev=100 dev=229376"
	" sorted=[196608,212992] mru=[212992,196608] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"300 r:0:1000 => 1000 hash=1e2f4335 | pos=1000 prev=200010 dev=16384"
	" sorted=[0,196608,212992] mru=[0,212992,196608] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"300 f => 0 | pos=1000 prev=200010 dev=16384"
	" sorted=[] mru=[] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"300 t:1 => | pos=1000 prev=1000 dev=16384"
	" sorted=[] mru=[] blocks=16 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kTwo201[] = {
	"0 o:n => error 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:0:3000 => 3000 hash=fea0e115 | pos=3000 prev=0 dev=16384"
	" sorted=[0] mru=[0] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 o:n => error 0 | pos=0 prev=0 dev=16384"
	" sorted=[] mru=[] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 r:50000:10 => 10 hash=e6267c4c | pos=50010 prev=0 dev=65536"
	" sorted=[49152] mru=[49152] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 t:1 => | pos=50010 prev=0 dev=65536"
	" sorted=[49152] mru=[49152] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"0 w:100 => | pos=50010 prev=0 dev=65536"
	" sorted=[49152] mru=[49152] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"100 t:1 => | pos=50010 prev=0 dev=81920"
	" sorted=[49152] mru=[49152] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"100 u:0 => | pos=3000 prev=0 dev=81920"
	" sorted=[0,65536] mru=[65536,0] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"100 r:3000:10 => 10 hash=b8af888c | pos=3010 prev=3000 dev=81920"
	" sorted=[0,65536] mru=[0,65536] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"100 w:100 => | pos=3010 prev=3000 dev=81920"
	" sorted=[0,65536] mru=[0,65536] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"200 t:1 => | pos=3010 prev=3000 dev=98304"
	" sorted=[0,65536,81920] mru=[81920,0,65536] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"200 z => 0",
	"200 u:1 => | pos=50010 prev=0 dev=0"
	" sorted=[49152] mru=[49152] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"200 r:50010:10 => 10 hash=ee5a9930 | pos=50020 prev=50010 dev=0"
	" sorted=[49152] mru=[49152] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
	"200 t:1 => | pos=50020 prev=50010 dev=0"
	" sorted=[49152] mru=[49152] blocks=8 size=400000 bs=16384 xfer=307200 seek=35 cache=98304 drive=0",
};

const char *const kForward212[] = {
	"0 o:h:0 => error 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] blocks=16 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 r:0:20000 => 20000 hash=d190fea5 | pos=20000 prev=0 dev=24576"
	" sorted=[0,8192,16384] mru=[16384,8192,0] blocks=16 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 w:100 => | pos=20000 prev=0 dev=24576"
	" sorted=[0,8192,16384] mru=[16384,8192,0] blocks=16 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"100 t:1 => | pos=20000 prev=0 dev=32768"
	" sorted=[8192,16384,24576] mru=[24576,16384,8192] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"100 r:20000:20000 => 20000 hash=b7f5eaa5 | pos=40000 prev=20000 dev=40960"
	" sorted=[8192,16384,24576,32768] mru=[32768,24576,16384,8192] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"100 w:100 => | pos=40000 prev=20000 dev=40960"
	" sorted=[8192,16384,24576,32768] mru=[32768,24576,16384,8192] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"200 t:1 => | pos=40000 prev=20000 dev=49152"
	" sorted=[16384,24576,32768,40960] mru=[40960,32768,24576,16384] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"200 w:100 => | pos=40000 prev=20000 dev=49152"
	" sorted=[16384,24576,32768,40960] mru=[40960,32768,24576,16384] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"300 t:1 => | pos=40000 prev=20000 dev=57344"
	" sorted=[24576,32768,40960,49152] mru=[49152,40960,32768,24576] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"300 r:40000:20000 => 20000 hash=ce7f3ea5 | pos=60000 prev=40000 dev=65536"
	" sorted=[24576,32768,40960,49152,57344] mru=[57344,49152,40960,32768,24576] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"300 w:200 => | pos=60000 prev=40000 dev=65536"
	" sorted=[24576,32768,40960,49152,57344] mru=[57344,49152,40960,32768,24576] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"500 t:1 => | pos=60000 prev=40000 dev=73728"
	" sorted=[32768,40960,49152,57344,65536] mru=[65536,57344,49152,40960,32768] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"500 t:1 => | pos=60000 prev=40000 dev=73728"
	" sorted=[32768,40960,49152,57344,65536] mru=[65536,57344,49152,40960,32768] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"500 t:1 => | pos=60000 prev=40000 dev=73728"
	" sorted=[32768,40960,49152,57344,65536] mru=[65536,57344,49152,40960,32768] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"500 r:60000:100 => 100 hash=35a5c4c9 | pos=60100 prev=60000 dev=73728"
	" sorted=[32768,40960,49152,57344,65536] mru=[57344,65536,49152,40960,32768] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"500 w:300 => | pos=60100 prev=60000 dev=73728"
	" sorted=[32768,40960,49152,57344,65536] mru=[57344,65536,49152,40960,32768] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"800 t:1 => | pos=60100 prev=60000 dev=81920"
	" sorted=[40960,49152,57344,65536,73728] mru=[73728,57344,65536,49152,40960] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"800 t:1 => | pos=60100 prev=60000 dev=81920"
	" sorted=[40960,49152,57344,65536,73728] mru=[73728,57344,65536,49152,40960] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
};

const char *const kRate212[] = {
	"0 o:h:0 => error 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] blocks=16 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 r:0:40000 => 40000 hash=197964c5 | pos=40000 prev=0 dev=40960"
	" sorted=[0,8192,16384,24576,32768] mru=[32768,24576,16384,8192,0] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 d:100000 => 0 | pos=40000 prev=0 dev=40960"
	" sorted=[0,8192,16384,24576,32768] mru=[32768,24576,16384,8192,0] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 r:0:100 => 100 hash=56641485 | pos=100 prev=40000 dev=40960"
	" sorted=[0,8192,16384,24576,32768] mru=[0,32768,24576,16384,8192] blocks=16"
	" size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 d:900000 => 0 | pos=100 prev=40000 dev=40960"
	" sorted=[] mru=[] blocks=32 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 r:200000:10 => 10 hash=da12b41c | pos=200010 prev=100 dev=204800"
	" sorted=[196608] mru=[196608] blocks=32 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"0 w:300 => | pos=200010 prev=100 dev=204800"
	" sorted=[196608] mru=[196608] blocks=32 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"300 t:1 => | pos=200010 prev=100 dev=212992"
	" sorted=[196608,204800] mru=[204800,196608] blocks=32 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"300 r:0:1000 => 1000 hash=1e2f4335 | pos=1000 prev=200010 dev=8192"
	" sorted=[0,196608,204800] mru=[0,204800,196608] blocks=32 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"300 f => 0 | pos=1000 prev=200010 dev=8192"
	" sorted=[] mru=[] blocks=32 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
	"300 t:1 => | pos=1000 prev=1000 dev=8192"
	" sorted=[] mru=[] blocks=32 size=400000 bs=8192 xfer=335872 seek=200 cache=114688 drive=2",
};

const char *const kNamed212[] = {
	"0 o:n => error 0 | pos=0 prev=0 dev=0"
	" sorted=[] mru=[] blocks=8 size=400000 bs=16384 xfer=256000 seek=40 cache=98304 drive=1",
	"0 r:0:5000 => 5000 hash=51724675 | pos=5000 prev=0 dev=16384"
	" sorted=[0] mru=[0] blocks=8 size=400000 bs=16384 xfer=256000 seek=40 cache=98304 drive=1",
	"0 r:100000:70000 => 70000 hash=3d84b9b5 | pos=170000 prev=5000 dev=180224"
	" sorted=[0,98304,114688,131072,147456,163840] mru=[163840,147456,131072,114688,98304,0] blocks=8"
	" size=400000 bs=16384 xfer=256000 seek=40 cache=98304 drive=1",
	"0 r:131072:131072 => 131072 hash=65770dc5 | pos=180224 prev=170000 dev=262144"
	" sorted=[0,98304,114688,131072,147456,163840] mru=[163840,147456,131072,114688,98304,0] blocks=8"
	" size=400000 bs=16384 xfer=256000 seek=40 cache=98304 drive=1",
	"0 r:5:1000 => 1000 hash=98fbc926 | pos=1005 prev=180224 dev=262144"
	" sorted=[0,98304,114688,131072,147456,163840] mru=[0,163840,147456,131072,114688,98304] blocks=8"
	" size=400000 bs=16384 xfer=256000 seek=40 cache=98304 drive=1",
	"0 t:1 => | pos=1005 prev=1005 dev=262144"
	" sorted=[0,98304,114688,131072,147456,163840] mru=[0,163840,147456,131072,114688,98304] blocks=8"
	" size=400000 bs=16384 xfer=256000 seek=40 cache=98304 drive=1",
};

struct Case {
	const char *name;
	QuickTime::Version version;
	bool small;
	const char *script;
	const char *const *lines;
	uint count;
};

const Case kCases[] = {
	{"forward11", QuickTime::kVersion1_1, false,
			"o:n;r:0:100;r:100:3000;r:20000:500;t:1;w:50;t:1;r:30000:70000;r:100:10;t:0;r:300000:70000;"
			"r:399000:5000;r:399000:1000",
		kForward11, ARRAYSIZE(kForward11)},
	{"reserve11", QuickTime::kVersion1_1, false,
			"o:n;r:0:100;c:100000:60000:2000;w:30;t:0;w:30;t:0;t:0;w:200;t:0;t:0;t:0;w:500;t:0;t:0;"
			"r:100000:60000;t:0;c:0:0:0;t:0",
		kReserve11, ARRAYSIZE(kReserve11)},
	{"handle11", QuickTime::kVersion1_1, false,
			"o:h:8;c:0:30000:500;w:10;t:0;t:1;w:100;t:0;t:0;c:0:0:0;p:0:70000;t:1;r:0:30000",
		kHandle11, ARRAYSIZE(kHandle11)},
	{"seek11", QuickTime::kVersion1_1, false,
			"o:n;s:0:1000;r:-1:100;s:1:200;r:-1:50;s:2:-100;r:-1:100;s:2:1;s:0:-1;s:3:0;r:-1:10",
		kSeek11, ARRAYSIZE(kSeek11)},
	{"end11", QuickTime::kVersion1_1, true,
			"o:n;r:0:5000;r:4990:100;r:5000:10;r:5001:10;r:6000:10;r:0:0;r:10:-5;r:-1:20;t:1",
		kEnd11, ARRAYSIZE(kEnd11)},
	{"takeover11", QuickTime::kVersion1_1, false,
			"o:n;r:0:10;o:n;r:20000:10;o:n;r:40000:10;o:n;r:60000:10;o:n;r:80000:10;o:n;r:100000:10;"
			"o:n;r:120000:10;o:n;r:140000:10;w:140000;o:n;r:5:5;u:0;r:0:100;u:8;z;u:0;r:0:5",
		kTakeover11, ARRAYSIZE(kTakeover11)},
	{"forward201", QuickTime::kVersion2_01, false,
			"o:n;r:0:20000;w:100;t:1;r:20000:20000;w:100;t:1;w:100;t:1;r:40000:20000;w:200;t:1;t:1;t:1;"
			"r:60000:100;w:300;t:1;t:1",
		kForward201, ARRAYSIZE(kForward201)},
	{"rate201", QuickTime::kVersion2_01, false,
			"o:n;r:0:40000;d:100000;r:0:100;d:200000;r:0:100;d:900000;r:200000:10;w:300;t:1;r:0:1000;f;"
			"t:1",
		kRate201, ARRAYSIZE(kRate201)},
	{"two201", QuickTime::kVersion2_01, false,
			"o:n;r:0:3000;o:n;r:50000:10;t:1;w:100;t:1;u:0;r:3000:10;w:100;t:1;z;u:1;r:50010:10;t:1",
		kTwo201, ARRAYSIZE(kTwo201)},
	{"forward212", QuickTime::kVersion2_12, false,
			"o:h:0;r:0:20000;w:100;t:1;r:20000:20000;w:100;t:1;w:100;t:1;r:40000:20000;w:200;t:1;t:1;"
			"t:1;r:60000:100;w:300;t:1;t:1",
		kForward212, ARRAYSIZE(kForward212)},
	{"rate212", QuickTime::kVersion2_12, false,
			"o:h:0;r:0:40000;d:100000;r:0:100;d:900000;r:200000:10;w:300;t:1;r:0:1000;f;t:1",
		kRate212, ARRAYSIZE(kRate212)},
	{"named212", QuickTime::kVersion2_12, false,
			"o:n;r:0:5000;r:100000:70000;r:131072:131072;r:5:1000;t:1",
		kNamed212, ARRAYSIZE(kNamed212)}
};

class Player {
public:
	explicit Player(const Case &test) : _test(test), _pool(test.version, _clock, DataHandlerSettings()), _current(nullptr), _readers(0) {
		_size = test.small ? 5000 : 400000;
		_data.resize(_size);
		for (uint32 i = 0; i < _size; i++)
			_data[i] = patternByte(i);

		_start = _clock._now;
	}

	// Runs the script and returns the lines it makes
	void run(Common::Array<Common::String> &lines) {
		Common::String rest(_test.script);
		while (!rest.empty()) {
			uint end = 0;
			while (end < rest.size() && rest[end] != ';')
				end++;

			Common::String op(rest.c_str(), end);
			rest = end < rest.size() ? Common::String(rest.c_str() + end + 1) : Common::String();
			if (!op.empty())
				lines.push_back(step(op));
		}
	}

private:
	Common::String step(const Common::String &op) {
		const bool first = _test.version == QuickTime::kVersion1_1;
		Common::String line = Common::String::format("%u %s =>", _clock._now - _start, op.c_str());
		const char *args = op.c_str() + 2;
		byte buffer[140000];

		switch (op[0]) {
		case 'o': {
			const bool byHandle = op[2] == 'h';
			Common::MemoryReadStream *stream = new Common::MemoryReadStream(_data.data(), _size, DisposeAfterUse::NO);
			DataReader *reader;
			if (byHandle) {
				const char *base = op.c_str() + 4;
				reader = _pool.openStream(stream, DisposeAfterUse::YES, number(base));
			} else {
				reader = _pool.openFile("file", stream, DisposeAfterUse::YES, _test.version == QuickTime::kVersion2_12 ? kDriveNetwork : kDriveDisk);
			}

			_open[_readers++] = reader;
			_current = reader;
			line += Common::String::format(first ? " handle %d" : " error %d", first ? (int)reader->id() : 0);
			break;
		}
		case 'u':
			_current = _open[number(args)];
			break;
		case 'z':
			_pool.close(_current);
			return line + " 0";
		case 'r': {
			const int32 offset = number(args);
			const int32 count = number(args);
			int32 result = _current->read(buffer, offset, count);
			if (!first)
				result = result == count ? count : -1;

			line += Common::String::format(" %d hash=%08x", (int)result, (unsigned)(result > 0 ? hashOf(buffer, result > count ? count : result) : 0));
			break;
		}
		case 's': {
			const int32 origin = number(args);
			line += Common::String::format(" %d", (int)_current->seek(number(args), (uint16)origin));
			break;
		}
		case 't':
			if (first)
				line += Common::String::format(" %d", (int)_current->task(number(args) != 0));
			else
				_pool.task();

			break;
		case 'c': {
			const int32 offset = number(args);
			const int32 count = number(args);
			line += Common::String::format(" %d", (int)_current->cacheControl(offset, count, (uint16)number(args)));
			break;
		}
		case 'p': {
			const int32 offset = number(args);
			line += Common::String::format(" %d", (int)_current->prefetch(offset, number(args)));
			break;
		}
		case 'w':
			_clock._now += (uint32)number(args);
			break;
		case 'f':
			_current->flushCache();
			line += " 0";
			break;
		case 'd':
			_current->setDataRate(number(args));
			line += " 0";
			break;
		default:
			break;
		}

		DataReader::State state;
		_current->state(state);
		line += Common::String::format(" | pos=%d prev=%d dev=%d", (int)state.position, (int)state.lastPosition, (int)state.devicePosition);
		if (state.hasCache) {
			line += " sorted=[";
			for (uint i = 0; i < state.sorted.size(); i++)
				line += Common::String::format("%s%d", i ? "," : "", (int)state.sorted[i]);

			line += "] mru=[";
			for (uint i = 0; i < state.use.size(); i++)
				line += Common::String::format("%s%d", i ? "," : "", (int)state.use[i]);

			line += "]";
			if (first) {
				line += " res=[";
				for (uint i = 0; i < state.reservedOffsets.size(); i++)
					line += Common::String::format("%s%d@%u", i ? "," : "", (int)state.reservedOffsets[i], (unsigned)(state.reservedTimes[i] - _start));

				line += "]";
			}

			line += Common::String::format(" blocks=%d", (int)state.blockCount);
		} else {
			line += " nocache";
		}

		line += Common::String::format(" size=%d bs=%d xfer=%d seek=%d cache=%d drive=%u", (int)state.fileSize, (int)state.blockSize, (int)state.transferRate,
				(int)state.seekTime, (int)state.cacheSize, (unsigned)state.drive);
		return line;
	}

	const Case &_test;
	ManualClock _clock;
	DataHandlerPool _pool;
	Common::Array<byte> _data;
	uint32 _size;
	uint32 _start;
	DataReader *_current;
	DataReader *_open[16];
	int _readers;
};

} // End of namespace QuickTimeLegacyDataHandlerTest

class QuickTimeLegacyDataHandlerTestSuite : public CxxTest::TestSuite {
public:
	// Every call answers what the original answers and leaves the cache as the original does
	void testCallsAgainstTheOriginal() {
		using namespace QuickTimeLegacyDataHandlerTest;

		for (uint c = 0; c < ARRAYSIZE(kCases); c++) {
			Player player(kCases[c]);
			Common::Array<Common::String> lines;
			player.run(lines);

			TS_ASSERT_EQUALS(lines.size(), kCases[c].count);
			for (uint i = 0; i < lines.size() && i < kCases[c].count; i++) {
				if (lines[i] != kCases[c].lines[i]) {
					Common::String message = Common::String::format("%s, call %u:\n  expected %s", kCases[c].name, i, kCases[c].lines[i]);
					TS_FAIL((message + "\n  got      " + lines[i]).c_str());
					break;
				}
			}
		}
	}
};
