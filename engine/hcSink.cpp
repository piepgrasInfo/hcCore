#include "engine/hcSink.h"

#include <atomic>
#include <iostream>

// The sink implementation: the one place in hcCore, apart from the dump() printers, that writes to the standard
// streams (the I/O checks of the projects that build on hcCore exempt this file).

namespace {

/*!	\brief the installed sink; null means the stream sink	*/
std::atomic<hcSink *> installedSink{nullptr};

}	// namespace

hcSink &hcSink::current() noexcept
{
	hcSink *sink = installedSink.load(std::memory_order_acquire);
	return sink != nullptr ? *sink : hcStreamSink::instance();
}

hcSink *hcSink::install(hcSink *sink) noexcept
{
	return installedSink.exchange(sink, std::memory_order_acq_rel);
}

void hcStreamSink::message(uint /*level*/, const std::string &text)
{
	std::cout << text;
}

void hcStreamSink::error(const std::string &text)
{
	std::cerr << text;
}

hcStreamSink &hcStreamSink::instance() noexcept
{
	static hcStreamSink sink;
	return sink;
}

hcScopedSink::hcScopedSink(hcSink &sink) noexcept :
	previous(hcSink::install(&sink))
{}

hcScopedSink::~hcScopedSink()
{
	hcSink::install(previous);
}
