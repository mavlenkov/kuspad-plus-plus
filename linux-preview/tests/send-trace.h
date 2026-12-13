#pragma once

// Test-only observer of the real ScintillaEditBase::send traffic through
// ELF interposition: LD_PRELOADed before the product libraries, this symbol
// wins the dynamic binding of every send() call, records the messages the
// tests need to see (calltip text and highlight, autocompletion list strings,
// registered images) and forwards everything to the real implementation
// resolved with dlsym(RTLD_NEXT). Nothing in the product is built or
// compiled differently for this; no widget properties mirror the data.
// SPDX-License-Identifier: GPL-3.0-or-later

#include <dlfcn.h>
#include <cstring>

#include <QByteArray>
#include <QList>

namespace SendTrace
{
struct Capture
{
	QByteArray callTip;
	int callTipHltStart = -1, callTipHltEnd = -1;
	int callTipShows = 0;
	QByteArray autocShow;
	int autocShows = 0;
	QList<int> registeredImages;

	void reset()
	{
		*this = Capture{};
	}
};

inline Capture &capture()
{
	static Capture instance;
	return instance;
}

using RealSend = long (*)(const void *, unsigned int, unsigned long, long);
using RealSends = long (*)(const void *, unsigned int, unsigned long, const char *);

inline RealSend realSend()
{
	static RealSend fn = reinterpret_cast<RealSend>(dlsym(RTLD_NEXT, "_ZNK17ScintillaEditBase4sendEjml"));
	return fn;
}

inline RealSends realSends()
{
	static RealSends fn = reinterpret_cast<RealSends>(dlsym(RTLD_NEXT, "_ZNK17ScintillaEditBase5sendsEjmPKc"));
	return fn;
}

inline void observe(unsigned int msg, unsigned long w, const char *text)
{
	constexpr unsigned int CALLTIPSHOW = 2200;
	constexpr unsigned int CALLTIPSETHLT = 2204;
	constexpr unsigned int AUTOCSHOW = 2100;
	constexpr unsigned int REGISTERIMAGE = 2405;
	auto &c = capture();
	if (msg == CALLTIPSHOW)
	{
		if (text)
			c.callTip = text;
		++c.callTipShows;
	}
	else if (msg == CALLTIPSETHLT)
	{
		c.callTipHltStart = int(w);
		c.callTipHltEnd = reinterpret_cast<intptr_t>(text);
	}
	else if (msg == AUTOCSHOW)
	{
		if (text)
			c.autocShow = text;
		++c.autocShows;
	}
	else if (msg == REGISTERIMAGE)
		c.registeredImages.append(int(w));
}
}

extern "C" long npp_trace_scintilla_send(const void *self, unsigned int msg, unsigned long w, long l)
	__asm__("_ZNK17ScintillaEditBase4sendEjml");

extern "C" long npp_trace_scintilla_send(const void *self, unsigned int msg, unsigned long w, long l)
{
	SendTrace::observe(msg, w, reinterpret_cast<const char *>(l));
	return SendTrace::realSend()(self, msg, w, l);
}

// The string variant sends() is a distinct exported symbol; several product
// calls (REGISTERIMAGE among them) go through it, so it is interposed as well.
extern "C" long npp_trace_scintilla_sends(const void *self, unsigned int msg, unsigned long w, const char *text)
	__asm__("_ZNK17ScintillaEditBase5sendsEjmPKc");

extern "C" long npp_trace_scintilla_sends(const void *self, unsigned int msg, unsigned long w, const char *text)
{
	SendTrace::observe(msg, w, text);
	return SendTrace::realSends()(self, msg, w, text);
}
