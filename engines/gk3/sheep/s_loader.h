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

#ifndef GK3_SHEEP_S_LOADER_H
#define GK3_SHEEP_S_LOADER_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/sheep/s_message.h"

namespace Gk3 {

class SLoadContext;
class SLoader;
class SObject;
class SObjectData;
class SysExports;
class ZReporter;

class SLoadMessage : public SMessage {
public:
	SLoadMessage();
	~SLoadMessage() override;

	void beginMessage() override;

private:
	friend class SLoadContext;

	SLoadContext *_context;
};

class SLoadContext {
public:
	SLoadContext();
	virtual ~SLoadContext();

	virtual void attach();
	virtual bool isLoaded(bool nameOnly);

	SLoadMessage *getMessage() { return &_message; }
	const char *getName() const { return _name; }
	const byte *getBuffer() const { return _buffer; }
	uint32 getLength() const { return _length; }
	SysExports *getSysExports() const { return _sysExports; }
	ZReporter *getReporter() const { return _reporter; }
	SObjectData *getObjectData() const { return _objectData; }

	void setBuffer(const byte *buffer, uint32 length) {
		_buffer = buffer;
		_length = length;
	}

	SObjectData *takeObjectData() {
		SObjectData *objectData = _objectData;

		_objectData = nullptr;
		return objectData;
	}

private:
	friend class SLoader;
	friend class SLoadMessage;

	SLoadMessage _message;
	char _componentName[13];
	const char *_name;
	const byte *_buffer;
	uint32 _length;
	SysExports *_sysExports;
	SObjectData *_objectData;
	ZReporter *_reporter;
	SLoader *_loader;
};

class SLoaderBase {
public:
	SLoaderBase();
	virtual ~SLoaderBase();

	virtual void setContext(SLoadContext *context);
	virtual void setContextViaSlot1(SLoadContext *context);
	virtual bool contextIsReady();
	virtual bool onLoaded() = 0;

protected:
	SLoadContext *_context;
};

class SLoader : public SLoaderBase {
public:
	SLoader(int compileMode, int functionSet);
	~SLoader() override;

	bool onLoaded() override;

	bool load(const char *name, const byte *buffer, uint32 length, ZReporter *reporter, SysExports *sysExports);
	bool loadAndLink(const char *name, const byte *buffer, uint32 length, SObject *target, SysExports *sysExports, ZReporter *reporter);
	void dumpObjectData(Common::String *out);

protected:
	SObjectData *_objectData;
	SObject *_target;
	SysExports *_sysExports;
};

class CompileSession : public SLoader {
public:
	CompileSession(int compileMode, int functionSet);
	~CompileSession() override;

	bool onLoaded() override;
};

} // End of namespace Gk3

#endif // GK3_SHEEP_S_LOADER_H
