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

#ifndef GK3_SHEEP_Z_REPORTER_H
#define GK3_SHEEP_Z_REPORTER_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SMessage;

class ZReporter {
public:
	ZReporter();
	explicit ZReporter(int dynamicCtor);
	virtual ~ZReporter();

	virtual int report(SMessage *message);
	virtual int reset();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ZReporter *object, Persist *persist, int version);
	static ZReporter *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	int getInfos() const { return _infos; }
	int getWarnings() const { return _warnings; }
	int getErrors() const { return _errors; }
	int getFatals() const { return _fatals; }
	bool getPrintInfos() const { return _printInfos; }
	void setPrintInfos(bool printInfos) { _printInfos = printInfos; }

protected:
	int _infos = 0;
	int _warnings = 0;
	int _errors = 0;
	int _fatals = 0;
	bool _printInfos = false;
};

class ZBasicReporter : public ZReporter {
public:
	ZBasicReporter();
	explicit ZBasicReporter(int dynamicCtor);
	~ZBasicReporter() override;

	int report(SMessage *message) override;
	int reset() override;

	static ZBasicReporter *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

} // End of namespace Gk3

#endif // GK3_SHEEP_Z_REPORTER_H
