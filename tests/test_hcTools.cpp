// Characterization tests for engine/hcTools — the string, file, colour and
// numeric helpers most of the project calls. They pin today's behaviour; tests
// that would exercise a known bug are skipped with the finding they document
// (refactor/units/engine/hcTools/plan.md) and become live when it is fixed.

#include <gtest/gtest.h>

#include <cmath>
#include <filesystem>
#include <algorithm>
#include <fstream>
#include <type_traits>
#include <string>

#include "engine/hcConstants.h"
#include "engine/hcTools.h"

//____the contract, checked by the compiler___________________________________

// percentileDataStruct is a value: pass A replaced a hand-written operator= with the
// compiler's, and nothing in it owns anything.
static_assert(std::is_trivially_copyable_v<percentileDataStruct>,     "the nineteen values are one std::array and nothing else");
static_assert(std::is_trivially_destructible_v<percentileDataStruct>);
static_assert(std::is_nothrow_move_constructible_v<percentileDataStruct>);
static_assert(std::is_nothrow_move_assignable_v<percentileDataStruct>);
static_assert(std::is_default_constructible_v<percentileDataStruct>);
static_assert(std::is_same_v<percentiles, percentileDataStruct>,      "the alias the project uses");

// the levels table is the thing the accessors and fromSortedSamples() agree on
static_assert(percentileDataStruct::numLevels == 19);
static_assert(percentileDataStruct::levels.size() == percentileDataStruct::numLevels);
static_assert(percentileDataStruct::levels.front() == 0);
static_assert(percentileDataStruct::levels.back()  == 100);
static_assert([]{
	for(uint i = 1; i < percentileDataStruct::numLevels; ++i)
		if(percentileDataStruct::levels[i] <= percentileDataStruct::levels[i - 1])
			return false;
	return true;
}(), "the levels must be strictly increasing, or fromSortedSamples() indexes backwards");

namespace fs = std::filesystem;

class TempDir : public ::testing::Test
{
protected:
	fs::path dir;
	void SetUp() override
	{
		dir = fs::temp_directory_path() / ("hyperpac_test_hcTools_" + std::to_string(::getpid()));
		fs::create_directories(dir);
	}
	void TearDown() override { fs::remove_all(dir); }
};

// ---- strings ---------------------------------------------------------------

TEST(hcTools, StrParserReturnsTabulatedEntries)
{
	EXPECT_EQ(strParser("alpha beta gamma", " ", 0), "alpha");
	EXPECT_EQ(strParser("alpha beta gamma", " ", 1), "beta");
	EXPECT_EQ(strParser("alpha beta gamma", " ", 2), "gamma");
}

TEST(hcTools, StrParserCollapsesRepeatedDividers)
{
	EXPECT_EQ(strParser("a   b", " ", 1), "b");
	EXPECT_EQ(strParser("  lead", " ", 0), "");     // an empty first entry before the leading divider
}

TEST(hcTools, StrParserPastTheEndReturnsNewlineSentinel)
{
	EXPECT_EQ(strParser("a b", " ", 2), "\n");
	EXPECT_EQ(strParser("a b", " ", 7), "\n");
}

TEST(hcTools, StrParserEmptyInputOrDividerReturnsEmpty)
{
	EXPECT_EQ(strParser("", " ", 0), "");
	EXPECT_EQ(strParser("a b", "", 0), "");
}

TEST(hcTools, StrParserWithMultiCharacterDivider)
{
	// this used to overrun the heap and leak: the divider characters were copied into
	// `new char(numDiv)`, which is one char, not numDiv of them. find_first_of needs no buffer.
	EXPECT_EQ(strParser("a,b;c", ",;", 0), "a");
	EXPECT_EQ(strParser("a,b;c", ",;", 1), "b");
	EXPECT_EQ(strParser("a,b;c", ",;", 2), "c");
	EXPECT_EQ(strParser("a,;b", ",;", 1), "b");            // a run of different dividers is one separator
	EXPECT_EQ(strParser_singleDiv("a,b;c", ",;", 2), "c");
	EXPECT_EQ(numTabEntries("a,b;c", ",;"), 3u);
}

TEST(hcTools, StrParserSingleDivKeepsEmptyFields)
{
	EXPECT_EQ(strParser_singleDiv("a,,c", ",", 0), "a");
	EXPECT_EQ(strParser_singleDiv("a,,c", ",", 1), " ");    // an empty field reads as one blank
	EXPECT_EQ(strParser_singleDiv("a,,c", ",", 2), "c");
	EXPECT_EQ(strParser_singleDiv("a,b,", ",", 2), " ");    // trailing divider: last entry is blank
	EXPECT_EQ(strParser_singleDiv("a,b", ",", 5), "");      // past the end
}

TEST(hcTools, NumTabEntriesCountsFields)
{
	EXPECT_EQ(numTabEntries("a b c", " "), 3u);
	EXPECT_EQ(numTabEntries("single", " "), 1u);
	EXPECT_EQ(numTabEntries("a\tb\tc\td", "\t"), 4u);
}

TEST(hcTools, NumTabEntriesOfAnEmptyLineOrDividerIsZero)
{
	// strParser() answers "" for both, never the "\n" numTabEntries() waited for: it did not return
	EXPECT_EQ(numTabEntries("", " "), 0u);
	EXPECT_EQ(numTabEntries("a b", ""), 0u);
}

TEST(hcTools, ToStrFormatsLikeAStream)
{
	EXPECT_EQ(toStr(3.5), "3.5");
	EXPECT_EQ(toStr(-2), "-2");
	EXPECT_EQ(toStr(0.0), "0");
}

TEST(hcTools, GenStreamMessageCarriesFileLineAndText)
{
	const std::string m = genStreamMessage("some/file.cpp", 42, "hello");
	EXPECT_NE(m.find("some/file.cpp:42"), std::string::npos);
	EXPECT_NE(m.find("hello"), std::string::npos);
	EXPECT_EQ(m.back(), '\n');
}

// ---- colour packing --------------------------------------------------------

TEST(hcTools, RgbaPackingRoundTrips)
{
	const uint packed = char2RGBA8(0x12, 0x34, 0x56, 0x78);
	EXPECT_EQ(packed, 0x78563412u);                 // little-endian byte order: R in the low byte
	unsigned char r, g, b, a;
	RGBA82char(packed, r, g, b, a);
	EXPECT_EQ(r, 0x12); EXPECT_EQ(g, 0x34); EXPECT_EQ(b, 0x56); EXPECT_EQ(a, 0x78);
}

TEST(hcTools, RgbaExtremes)
{
	EXPECT_EQ(char2RGBA8(0, 0, 0, 0), 0u);
	EXPECT_EQ(char2RGBA8(255, 255, 255, 255), 0xFFFFFFFFu);
}

// ---- numerics --------------------------------------------------------------

TEST(hcTools, PosTransformMapsIntervals)
{
	EXPECT_FLOAT_EQ(posTransform(0, 255, -128, 127, 0), -128.f);
	EXPECT_FLOAT_EQ(posTransform(0, 255, -128, 127, 255), 127.f);
	EXPECT_FLOAT_EQ(posTransform(0, 10, 0, 1, 5), 0.5f);
}

TEST(hcTools, SortSortsAscending)
{
	hcFloat arr[] = {3.0, 1.0, 2.0, -5.0};
	std::sort(arr, arr + 4);
	EXPECT_EQ(arr[0], -5.0); EXPECT_EQ(arr[1], 1.0); EXPECT_EQ(arr[2], 2.0); EXPECT_EQ(arr[3], 3.0);
}

// ---- percentiles -----------------------------------------------------------

TEST(hcTools, PercentileStructParsesStrings)
{
	const percentileDataStruct p("0", "1", "2", "5", "10", "20", "25", "30", "40", "50",
	                             "60", "70", "75", "80", "90", "95", "98", "99", "100");
	EXPECT_FLOAT_EQ(p.perc00(), 0.f);
	EXPECT_FLOAT_EQ(p.perc50(), 50.f);
	EXPECT_FLOAT_EQ(p.perc100(), 100.f);
	EXPECT_NE(p.toString().find("50.0000"), std::string::npos);
}

TEST(hcTools, PercentileStructDefaultsToZeroAndAssigns)
{
	percentileDataStruct z;
	EXPECT_FLOAT_EQ(z.perc99(), 0.f);
	const percentileDataStruct p("1", "1", "1", "1", "1", "1", "1", "1", "1", "1",
	                             "1", "1", "1", "1", "1", "1", "1", "1", "1");
	z = p;
	EXPECT_FLOAT_EQ(z.perc99(), 1.f);
	z += p;
	EXPECT_FLOAT_EQ(z.perc99(), 2.f);
	z /= 4.0;
	EXPECT_FLOAT_EQ(z.perc99(), 0.5f);
}

TEST(hcTools, PercentileStructMalformedFieldIsReported)
{
	// it used to call strtof and throw the end pointer away, so "abc" became 0 with nothing said.
	// The value is still 0 — the struct has no way to refuse construction — but the field is named
	// on stderr, and the fields around it are unaffected.
	const percentileDataStruct p("abc", "1", "1", "1", "1", "1", "1", "1", "1", "1",
	                             "1", "1", "1", "1", "1", "1", "1", "1", "12abc");
	EXPECT_FLOAT_EQ(p.perc00(), 0.f);      // not a number at all
	EXPECT_FLOAT_EQ(p.perc100(), 0.f);     // trailing garbage is not a number either
	EXPECT_FLOAT_EQ(p.perc01(), 1.f);      // its neighbours parse normally
	EXPECT_FLOAT_EQ(p.perc99(), 1.f);
}

TEST(hcTools, PercentileStructFromSortedSamples)
{
	// hcImageFITS used to spell out nineteen assignments; the percentile knowledge lives here now
	hcFloat samples[100];
	for(uint i=0; i<100; ++i) samples[i] = static_cast<hcFloat>(i);

	const percentiles p = percentiles::fromSortedSamples(samples, 100);
	EXPECT_FLOAT_EQ(p.perc00(),   0.f);     // the smallest sample
	EXPECT_FLOAT_EQ(p.perc50(),  50.f);
	EXPECT_FLOAT_EQ(p.perc90(),  90.f);
	EXPECT_FLOAT_EQ(p.perc100(), 99.f);     // the largest sample, not one past the end

	EXPECT_EQ(percentiles::numLevels, 19u);
	EXPECT_EQ(percentiles::levels[0], 0u);
	EXPECT_EQ(percentiles::levels[18], 100u);
	EXPECT_FLOAT_EQ(p[9], p.perc50());      // the index operator agrees with the named accessor

	const percentiles empty = percentiles::fromSortedSamples(samples, 0);
	EXPECT_FLOAT_EQ(empty.perc50(), 0.f);
}

// ---- files -----------------------------------------------------------------

TEST_F(TempDir, DoesFileExist)
{
	const fs::path f = dir / "present.txt";
	{ std::ofstream(f) << "x"; }
	EXPECT_TRUE(doesFileExist(f.string()));
	EXPECT_TRUE(doesFileExist(f.c_str()));
	EXPECT_FALSE(doesFileExist((dir / "absent.txt").string()));
	EXPECT_TRUE(checkFileEx(f.string(), ""));
	EXPECT_FALSE(checkFileEx((dir / "absent.txt").string(), "test"));
}

TEST_F(TempDir, DirectoryExistsIsReallyPathExists)
{
	EXPECT_TRUE(directoryExists(dir.string()));
	EXPECT_FALSE(directoryExists((dir / "nope").string()));
	const fs::path f = dir / "file.txt";
	{ std::ofstream(f) << "x"; }
	EXPECT_FALSE(directoryExists(f.string()));  // a plain file is not a directory; it used to say true
}

TEST_F(TempDir, CreateDirBuildsNestedDirectories)
{
	const fs::path nested = dir / "a" / "b" / "c";
	EXPECT_TRUE(createDir(nested.string()));
	EXPECT_TRUE(fs::is_directory(nested));
	EXPECT_TRUE(createDir(nested.string()));    // idempotent
}

TEST_F(TempDir, CreateFolderStructureToMakesTheParentOfAFile)
{
	const fs::path file = dir / "x" / "y" / "data.bin";
	EXPECT_TRUE(createFolderStructureTo(file.string().c_str()));
	EXPECT_TRUE(fs::is_directory(file.parent_path()));
	EXPECT_FALSE(fs::exists(file));
}

//____gaps the earlier tests left_____________________________________________

TEST(hcTools, PosTransformDoesNotClamp)
{
	// documented, because it is easy to assume otherwise: a value outside the source interval
	// maps outside the target one
	EXPECT_FLOAT_EQ(posTransform(0.f, 255.f, -128.f, 127.f, 0.f),   -128.f);
	EXPECT_FLOAT_EQ(posTransform(0.f, 255.f, -128.f, 127.f, 255.f),  127.f);
	EXPECT_GT(posTransform(0.f, 255.f, -128.f, 127.f, 300.f), 127.f);
	EXPECT_LT(posTransform(0.f, 255.f, -128.f, 127.f, -10.f), -128.f);
}

TEST(hcTools, PercentilesToStringHasOneColumnPerLevel)
{
	const percentiles p("0", "1", "2", "5", "10", "20", "25", "30", "40", "50",
	                    "60", "70", "75", "80", "90", "95", "98", "99", "100");
	const std::string s = p.toString();

	// nineteen right-aligned columns of width 8, one space between them
	EXPECT_EQ(s.size(), percentiles::numLevels * 8 + (percentiles::numLevels - 1));
	EXPECT_NE(s.find(" 50.0000"), std::string::npos);
	EXPECT_NE(s.find("100.0000"), std::string::npos);

	EXPECT_FLOAT_EQ(p[0],  p.perc00());
	EXPECT_FLOAT_EQ(p[18], p.perc100());
}

TEST_F(TempDir, CheckFileExReportsOnlyWhenAskedWho)
{
	const fs::path absent = dir / "nope.txt";
	EXPECT_FALSE(checkFileEx(absent.string(), ""));       // silent
	EXPECT_FALSE(checkFileEx(absent.string(), "test"));   // names the caller
	const fs::path f = dir / "here.txt";
	{ std::ofstream(f) << "x"; }
	EXPECT_TRUE(checkFileEx(f.string(), "test"));
}

//------------------------------------------------------------------------------------------------------------
// the bit helper (moved from engine/negotiator)

TEST(hcTools, IsBitSetReadsTheBitsOfAnUnsignedInt)
{
	EXPECT_TRUE (isBitSet(0b1011u, 0));
	EXPECT_TRUE (isBitSet(0b1011u, 1));
	EXPECT_FALSE(isBitSet(0b1011u, 2));
	EXPECT_TRUE (isBitSet(0b1011u, 3));
	EXPECT_FALSE(isBitSet(0u, 0));

	// bit 31 is the top bit of a uint; `1 << 31` on a signed int is undefined behaviour,
	// which is what this used to do
	EXPECT_TRUE (isBitSet(0x80000000u, 31));
	EXPECT_FALSE(isBitSet(0x7FFFFFFFu, 31));
}

TEST(hcTools, IsBitSetRefusesABitThatDoesNotExist)
{
	// it warned about the "float range" and then shifted anyway, which is undefined for k >= 32
	EXPECT_FALSE(isBitSet(0xFFFFFFFFu, 32));
	EXPECT_FALSE(isBitSet(0xFFFFFFFFu, 99));
}

//------------------------------------------------------------------------------------------------------------
// byte order

TEST(hcTools, ByteOrderHelpersWithTheTopBitSet)
{
	// the multipliers were int literals: 0x01000000 times a top byte of 0x80 or more does not fit an int, which
	// is undefined behaviour (make check-asan stops there)
	unsigned char lowFirst[4]  = {0x11, 0x22, 0x33, 0xFF};
	unsigned char highFirst[4] = {0x80, 0x22, 0x33, 0x44};
	EXPECT_EQ(getIntLE(lowFirst), 0xFF332211u);
	EXPECT_EQ(getInt(highFirst), 0x80223344u);
	EXPECT_EQ(getInt(lowFirst, 0), 0xFF332211u);      // zero: little-endian
	EXPECT_EQ(getInt(highFirst, 1), 0x80223344u);     // non-zero: big-endian
	EXPECT_EQ(changeEndian(0x80223344u), 0x44332280u);
}
