// Tests for engine/hcSink — where PRINTMSG and PRINTERR go. The default sink must write exactly what the macros
// wrote before the sink existed (messages to stdout, errors to stderr, formatted by genStreamMessage()), so every
// test that captures output keeps passing; an installed sink receives both instead, and nothing reaches the
// streams.

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "engine/hcSink.h"
#include "engine/hcTools.h"

//____the contract, checked by the compiler___________________________________

static_assert(std::is_abstract_v<hcSink>,                       "a sink is an interface");
static_assert(std::has_virtual_destructor_v<hcSink>,            "sinks are used through the base");
static_assert(!std::is_copy_constructible_v<hcSink>,            "a sink is installed by address, never copied");
static_assert(!std::is_copy_constructible_v<hcScopedSink>,      "one scope, one restore");
static_assert(!std::is_move_constructible_v<hcScopedSink>,      "one scope, one restore");

namespace {

/*!	\brief a sink that remembers what it was given	*/
class recordingSink final : public hcSink{
public:

	std::vector<std::pair<uint, std::string>> messages;	/*!< \brief level and text of every message, in order	*/
	std::vector<std::string> errors;						/*!< \brief every error, in order						*/

	void message(uint level, const std::string &text) override	{ messages.emplace_back(level, text); }
	void error(const std::string &text) override				{ errors.push_back(text); }
};

/*!	\brief what genStreamMessage() appends after the time and the source position	*/
bool endsWithMessage(const std::string &text, const std::string &message)
{
	const std::string tail = "| " + message + "\n";
	return text.size() >= tail.size() && text.compare(text.size() - tail.size(), tail.size(), tail) == 0;
}

}	// namespace

//____the default sink: the streams, as before________________________________

TEST(hcSink, TheDefaultSinkWritesMessagesToStdout)
{
	testing::internal::CaptureStdout();
	testing::internal::CaptureStderr();
	PRINTMSG(0, "a message");
	const std::string out = testing::internal::GetCapturedStdout();
	const std::string err = testing::internal::GetCapturedStderr();

	EXPECT_TRUE(endsWithMessage(out, "a message")) << out;
	EXPECT_NE(out.find("test_hcSink.cpp:"), std::string::npos) << "genStreamMessage() still names the source: " << out;
	EXPECT_TRUE(err.empty());
}

TEST(hcSink, TheDefaultSinkWritesErrorsToStderr)
{
	testing::internal::CaptureStdout();
	testing::internal::CaptureStderr();
	PRINTERR("an error");
	const std::string out = testing::internal::GetCapturedStdout();
	const std::string err = testing::internal::GetCapturedStderr();

	EXPECT_TRUE(endsWithMessage(err, "an error")) << err;
	EXPECT_TRUE(out.empty());
}

TEST(hcSink, TheCurrentSinkIsTheStreamSinkWhenNoneIsInstalled)
{
	EXPECT_EQ(&hcSink::current(), &hcStreamSink::instance());
}

//____installing a sink________________________________________________________

TEST(hcSink, AnInstalledSinkReceivesMessagesAndErrorsAndTheStreamsNothing)
{
	recordingSink sink;
	testing::internal::CaptureStdout();
	testing::internal::CaptureStderr();
	{
		const hcScopedSink scope(sink);
		PRINTMSG(0, "to the sink");
		PRINTERR("also to the sink");
	}
	EXPECT_TRUE(testing::internal::GetCapturedStdout().empty());
	EXPECT_TRUE(testing::internal::GetCapturedStderr().empty());

	ASSERT_EQ(sink.messages.size(), 1u);
	EXPECT_EQ(sink.messages[0].first, 0u);
	EXPECT_TRUE(endsWithMessage(sink.messages[0].second, "to the sink"));
	ASSERT_EQ(sink.errors.size(), 1u);
	EXPECT_TRUE(endsWithMessage(sink.errors[0], "also to the sink"));
}

TEST(hcSink, MessagesAboveTheVerbosityLevelNeverReachTheSink)
{
	recordingSink sink;
	const hcScopedSink scope(sink);
	PRINTMSG(VERBOSITY_LEVEL + 1, "too detailed");
	EXPECT_TRUE(sink.messages.empty());
}

TEST(hcSink, AScopedSinkRestoresThePreviousOne)
{
	recordingSink outer, inner;
	{
		const hcScopedSink outerScope(outer);
		{
			const hcScopedSink innerScope(inner);
			EXPECT_EQ(&hcSink::current(), &inner);
		}
		EXPECT_EQ(&hcSink::current(), &outer);
	}
	EXPECT_EQ(&hcSink::current(), &hcStreamSink::instance());
}

TEST(hcSink, InstallReturnsThePreviousSinkAndNullRestoresTheStreams)
{
	recordingSink sink;
	hcSink *previous = hcSink::install(&sink);
	EXPECT_EQ(previous, nullptr) << "no sink was installed: the stream sink is the default, not an installation";
	EXPECT_EQ(&hcSink::current(), &sink);

	EXPECT_EQ(hcSink::install(nullptr), &sink);
	EXPECT_EQ(&hcSink::current(), &hcStreamSink::instance());
}

TEST(hcSink, TheNullSinkDiscardsEverything)
{
	hcNullSink sink;
	testing::internal::CaptureStdout();
	testing::internal::CaptureStderr();
	{
		const hcScopedSink scope(sink);
		PRINTMSG(0, "gone");
		PRINTERR("gone too");
	}
	EXPECT_TRUE(testing::internal::GetCapturedStdout().empty());
	EXPECT_TRUE(testing::internal::GetCapturedStderr().empty());
}

//____the printers of hcTools that are not dumps_______________________________

TEST(hcSink, PrintHexCodedIntGoesThroughTheSink)
{
	recordingSink sink;
	{
		const hcScopedSink scope(sink);
		printHexCodedInt(0x1234ABCDu);
	}
	ASSERT_EQ(sink.messages.size(), 1u);
	EXPECT_EQ(sink.messages[0].second, "1234abcd\n") << "the text printf wrote, unchanged";
}

TEST(hcSink, PrintHexCodedIntStillWritesToStdoutByDefault)
{
	testing::internal::CaptureStdout();
	printHexCodedInt(0xFu);
	EXPECT_EQ(testing::internal::GetCapturedStdout(), "0000000f\n");
}
