// Tests for engine/hcTime — hcDate, the time type the whole project is built on.
// Calendar arithmetic, Julian Day conversion, the time standards (TT/TAI/UTC with
// the in-source leap-second table), string round trips, the binary format, and the
// contract the refactoring established: a trivially copyable value type whose
// default is the epoch, that does not convert implicitly from anything, and whose
// ordering follows the instant alone.
//
// They began as characterization tests against the code as it stood; the six bugs
// they pinned are fixed and no test here is skipped any more. The ones that used to
// document broken behaviour say so where the expectation changed.
//
// Conventions: month, day-of-month and day-of-year are 0-based (January = 0, the
// 1st = 0); absoluteTime is TT nanoseconds since J2000.0 (2000-01-01T12:00:00 TT);
// getWeekDay() counts 0 = Monday.

#include <gtest/gtest.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <locale>
#include <regex>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

#include "engine/hcTime.h"

//____the contract, checked by the compiler___________________________________________

// A value type that owns nothing: the compiler's copy, move and destructor are the
// whole of it, which is what let pass A delete the hand-written ones.
static_assert(std::is_trivially_copyable_v<hcDate>,       "hcDate must stay memcpy-able: exportBinary and the CUDA side rely on it");
static_assert(std::is_trivially_destructible_v<hcDate>,   "hcDate owns nothing");
static_assert(std::is_copy_constructible_v<hcDate>);
static_assert(std::is_copy_assignable_v<hcDate>);
static_assert(std::is_nothrow_move_constructible_v<hcDate>, "the user-declared copy constructor used to suppress the moves");
static_assert(std::is_nothrow_move_assignable_v<hcDate>);
static_assert(std::is_default_constructible_v<hcDate>);

// Nothing turns into an hcDate on its own: pass A made the double and string
// constructors explicit, so `hcDate d = 2010.0;` is a compile error now.
static_assert(!std::is_convertible_v<double, hcDate>,      "the fractional-year constructor is explicit");
static_assert(!std::is_convertible_v<std::string, hcDate>, "the timestamp constructor is explicit");
static_assert(!std::is_convertible_v<int, hcDate>);
static_assert(std::is_constructible_v<hcDate, double>,      "...but it is still constructible, just not implicitly");
static_assert(std::is_constructible_v<hcDate, std::string>);

// Comparison is on the instant and cannot throw.
static_assert(std::is_nothrow_invocable_r_v<bool, std::equal_to<>, const hcDate&, const hcDate&>);
static_assert(std::is_same_v<decltype(std::declval<const hcDate&>() <=> std::declval<const hcDate&>()), std::strong_ordering>,
              "a date is either before, after or the same instant — there is no unordered case");

// The binary format is a fixed 24 bytes; changing any of these changes every file
// carRotInfo, pfssSolutionInfo and instrument have ever written.
static_assert(sizeof(int128) == 16);
static_assert(sizeof(hcTimeStandard) == 4);
static_assert(sizeof(hcCalendarID) == 4);

// facSec is constexpr, so it can be used in a constant expression and needs no
// out-of-class definition — as a static const it would not have linked if odr-used.
static_assert(hcDate::facSec == 1000000000);
static_assert(std::is_same_v<decltype(hcDate::facSec), const int128>);

static_assert(std::is_trivially_copyable_v<hcJulianDate>);
static_assert(hcJulianDate{}.day == 0);

static const int128 NS = hcDate::facSec;              // nanoseconds per second
static const int128 DAY = 86400 * NS;

static hcDate j2000() { return hcDate(2000, 0, 0, 12, 0, 0, HC_TT, HC_GREGORIAN); }

// ---- static calendar helpers ---------------------------------------------------

TEST(hcDate, LeapYearsGregorianAndJulian)
{
	EXPECT_TRUE (hcDate::isLeapYear(2000, HC_GREGORIAN));
	EXPECT_FALSE(hcDate::isLeapYear(1900, HC_GREGORIAN));
	EXPECT_FALSE(hcDate::isLeapYear(2100, HC_GREGORIAN));
	EXPECT_TRUE (hcDate::isLeapYear(2024, HC_GREGORIAN));
	EXPECT_FALSE(hcDate::isLeapYear(2023, HC_GREGORIAN));
	EXPECT_TRUE (hcDate::isLeapYear(1900, HC_JULIAN));
}

TEST(hcDate, MonthLengths)
{
	EXPECT_EQ(hcDate::monthLength(2023, 0, HC_GREGORIAN), 31u);
	EXPECT_EQ(hcDate::monthLength(2023, 1, HC_GREGORIAN), 28u);
	EXPECT_EQ(hcDate::monthLength(2000, 1, HC_GREGORIAN), 29u);
	EXPECT_EQ(hcDate::monthLength(1900, 1, HC_GREGORIAN), 28u);
	EXPECT_EQ(hcDate::monthLength(1900, 1, HC_JULIAN), 29u);
	EXPECT_EQ(hcDate::monthLength(2023, 11, HC_GREGORIAN), 31u);
}

TEST(hcDate, MonthLengthRejectsAMonthThatDoesNotExist)
{
	// monthLength used to index its own 12-entry table with the caller's number and read past
	// the end for anything above 11 (the instance set() checked first, the static API did not).
	EXPECT_EQ(hcDate::monthLength(2023, 12, HC_GREGORIAN), 0u);
	EXPECT_EQ(hcDate::monthLength(2023, 99, HC_GREGORIAN), 0u);
}

TEST(hcDate, DayOfYearToMonthAndDay)
{
	EXPECT_EQ(hcDate::computeMonthFromDOY(2000, 0), 0);
	EXPECT_EQ(hcDate::computeDOMfromDOY(2000, 0), 0);
	EXPECT_EQ(hcDate::computeMonthFromDOY(2000, 59), 1);    // Feb 29 in a leap year
	EXPECT_EQ(hcDate::computeDOMfromDOY(2000, 59), 28);
	EXPECT_EQ(hcDate::computeMonthFromDOY(2001, 59), 2);    // Mar 1 otherwise
	EXPECT_EQ(hcDate::computeDOMfromDOY(2001, 59), 0);
	EXPECT_EQ(hcDate::computeMonthFromDOY(2001, 364), 11);
	EXPECT_EQ(hcDate::computeDOMfromDOY(2001, 364), 30);
	EXPECT_EQ(hcDate::computeDOMfromDOY(2001, 365), -1);    // no such day in a common year
}

TEST(hcDate, JulianDateOfYearsBeforeTheCommonEra)
{
	// getJDfromDate held the year in a uint, so every year before 1 wrapped to a huge value and
	// the Julian Date came out nonsense. JD 0 is 1 January 4713 BC at noon in the proleptic
	// Julian calendar, which is astronomical year -4712.
	long jd = -1;
	long double frac = -1;

	EXPECT_TRUE(getJDfromDate(-4712, 0, 0, 12, 0, 0, HC_JULIAN, jd, frac));
	EXPECT_EQ(jd, 0L);
	EXPECT_NEAR(static_cast<double>(frac), 0.0, 1e-9);

	// 0001-01-01T00:00 proleptic Gregorian is JD 1721425.5; year 0 is a leap year, so
	// -1-01-01T12:00 is 1721425.5 - 366 - 365 + 0.5.
	EXPECT_TRUE(getJDfromDate(-1, 0, 0, 12, 0, 0, HC_GREGORIAN, jd, frac));
	EXPECT_EQ(jd, 1720695L);
	EXPECT_NEAR(static_cast<double>(frac), 0.0, 1e-9);
}

// ---- Julian Day --------------------------------------------------------------------

TEST(hcDate, JulianDayOfJ2000)
{
	long jd; long double frac;
	ASSERT_TRUE(getJDfromDate(2000, 0, 0, 12, 0, 0, HC_GREGORIAN, jd, frac));
	EXPECT_EQ(jd, 2451545L);
	EXPECT_NEAR(double(frac), 0.0, 1e-9);
	ASSERT_TRUE(getJDfromDate(2000, 0, 0, 0, 0, 0, HC_GREGORIAN, jd, frac));
	EXPECT_EQ(jd, 2451544L);
	EXPECT_NEAR(double(frac), 0.5, 1e-9);
	EXPECT_EQ(getJDfromTT(0), 2451545L);
	EXPECT_EQ(getJDfromTT(DAY), 2451546L);
}

TEST(hcDate, JulianDateIsReturnedAsAValue)
{
	// getJulianDate and getModifiedJulianDate used to write through out-parameters; they
	// return an hcJulianDate now, and the day/frac split is the same value as before.
	const hcJulianDate jd = j2000().getJulianDate();
	EXPECT_EQ(jd.day, 2451544L);                      // J2000 is 11:58:55 UTC, so still the 1st's JD
	EXPECT_NEAR(static_cast<double>(jd.frac), 0.99925, 1e-4);

	const hcJulianDate noon = hcDate(2024, 0, 0, 12, 0, 0, HC_UTC).getJulianDate();
	EXPECT_EQ(noon.day, 2460311L);
	EXPECT_NEAR(static_cast<double>(noon.frac), 0.0, 1e-9);

	// MJD = JD - 2400000.5, so its day rolls over at midnight rather than noon
	const hcJulianDate mjd = hcDate(2024, 0, 0, 12, 0, 0, HC_UTC).getModifiedJulianDate();
	EXPECT_EQ(mjd.day, 60310L);
	EXPECT_NEAR(static_cast<double>(mjd.frac), 0.5, 1e-9);
	EXPECT_NEAR(static_cast<double>(noon.day + noon.frac) - static_cast<double>(mjd.day + mjd.frac),
	            2400000.5, 1e-6);

	EXPECT_EQ(hcJulianDate{}.day, 0L);                // default-constructed, not uninitialised
	EXPECT_EQ(static_cast<double>(hcJulianDate{}.frac), 0.0);
}

TEST(hcDate, SetByDayOfYearReportsFailure)
{
	// the day-of-year overload returned void, so a caller could not tell a bad date from a good
	// one; it returns bool like the month overload now.
	hcDate d;
	EXPECT_TRUE (d.set(2024, 59, 0, 0, 0, HC_UTC));    // 2024 is a leap year, doy 59 = Feb 29
	EXPECT_EQ(d.month, 1u);
	EXPECT_EQ(d.dom, 28u);

	EXPECT_FALSE(d.set(2023, 365, 0, 0, 0, HC_UTC));   // 2023 has 365 days, numbered 0..364
	EXPECT_TRUE (d == hcDate());                       // and a rejected date resets to the epoch
	EXPECT_FALSE(d.set(2024, 0, 24, 0, 0, HC_UTC));    // hour 24
	EXPECT_FALSE(d.set(2024, 0, 0, 0, 0, HC_TT, HC_JULIAN));   // only the Gregorian calendar
}

TEST(hcDate, SetRejectsASecondOfSixtyThatIsNotALeapSecond)
{
	// the check used to live in computeInternalTT, which reset the object *after* set() had
	// already returned true; set() now owns it and reports false.
	hcDate d;
	EXPECT_FALSE(d.set(2010, 5, 14, 23, 59, 60, HC_UTC));
	EXPECT_TRUE (d == hcDate());

	// 2005-12-31T23:59:60 UTC is a real leap second and is still accepted
	EXPECT_TRUE(d.set(2005, 11, 30, 23, 59, 60, HC_UTC));
	EXPECT_EQ(d.second, 60u);
	EXPECT_TRUE(d.isLeapSec());
}

TEST(hcDate, WeekDayCountsFromMonday)
{
	// 0 = Monday. getWeekDay() used to floor the Julian Date without the half-day offset, so
	// every instant before 12:00 UTC reported the previous weekday; it now uses the civil day.
	EXPECT_EQ(j2000().getWeekDay(), 5u);                               // 2000-01-01 was a Saturday
	EXPECT_EQ(hcDate(2024, 0, 0, 0, 0, 0, HC_UTC).getWeekDay(), 0u);   // 2024-01-01, midnight: Monday
	EXPECT_EQ(hcDate(2024, 0, 0, 13, 0, 0, HC_UTC).getWeekDay(), 0u);  // the same day, after noon
	EXPECT_EQ(hcDate(2024, 0, 6, 23, 59, 0, HC_UTC).getWeekDay(), 6u); // 2024-01-07 was a Sunday
}

// ---- construction and the epoch ------------------------------------------------------

TEST(hcDate, J2000IsTheZeroOfAbsoluteTime)
{
	const hcDate d = j2000();
	EXPECT_EQ(d.absoluteTime, 0);
	EXPECT_EQ(d.timeStandard, HC_TT);
	EXPECT_EQ(d.year, 2000L); EXPECT_EQ(d.month, 0u); EXPECT_EQ(d.dom, 0u); EXPECT_EQ(d.doy, 0u);
	EXPECT_EQ(d.hour, 12u); EXPECT_EQ(d.minute, 0u); EXPECT_EQ(d.second, 0u);
}

TEST(hcDate, DayOfYearConstructorAgreesWithMonthDayConstructor)
{
	const hcDate a(2000, 59u, 6, 0, 0, HC_TT, HC_GREGORIAN);   // doy 59 = Feb 29 2000
	const hcDate b(2000, 1, 28, 6, 0, 0, HC_TT, HC_GREGORIAN);
	EXPECT_TRUE(a == b);
	EXPECT_EQ(a.absoluteTime, b.absoluteTime);
}

TEST(hcDate, InvalidDateResetsToTheEpoch)
{
	// The error path used to leave absoluteTime = 0 (which is J2000) next to year = 0, a state
	// no instant corresponds to. It now resets to J2000 proper, so the object stays consistent.
	hcDate d = j2000();
	EXPECT_FALSE(d.set(2001, 1, 28, 0, 0, 0));              // Feb 29 2001 does not exist
	EXPECT_EQ(d.absoluteTime, 0);
	EXPECT_EQ(d.year, 2000L);
	EXPECT_EQ(d.hour, 12u);
	EXPECT_TRUE(d == hcDate());
	EXPECT_FALSE(d.set(2001, 12, 0, 0, 0, 0));              // month 12
	EXPECT_FALSE(d.set(2001, 0, 0, 24, 0, 0));              // hour 24
	EXPECT_FALSE(d.set(2001, 0, 0, 0, 0, 60, HC_TT));       // second 60 only in UTC
}

TEST(hcDate, DefaultConstructorIsTheJ2000Epoch)
{
	// It used to read the system clock, which made every hcDate member of every struct
	// non-deterministic and expensive to construct. "Now" is hcDate::now() and nothing else.
	const hcDate d;
	EXPECT_EQ(d.absoluteTime, 0);
	EXPECT_EQ(d.equTTtime, 0);
	EXPECT_EQ(d.timeSinceJ2000, 0);
	EXPECT_EQ(d.timeStandard, HC_TT);
	EXPECT_EQ(d.calendarID, HC_GREGORIAN);
	EXPECT_EQ(d.year, 2000L); EXPECT_EQ(d.month, 0u); EXPECT_EQ(d.dom, 0u);
	EXPECT_EQ(d.hour, 12u);   EXPECT_EQ(d.minute, 0u); EXPECT_EQ(d.second, 0u);
	EXPECT_TRUE(d == j2000());
}

TEST(hcDate, NowReadsTheSystemClock)
{
	const hcDate n = hcDate::now();
	EXPECT_GE(n.year, 2026L);
	EXPECT_EQ(n.timeStandard, HC_UTC);
	EXPECT_TRUE(n > hcDate());          // via operator<=>
}

TEST(hcDate, NowAgreesWithTheSystemClock)
{
	// now() counts microseconds of Unix time; std::chrono::system_clock is the clock it reads
	const auto microseconds = [](std::chrono::system_clock::time_point t) {
		const auto sinceEpoch = std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch());
		return static_cast<long long>(sinceEpoch.count());
	};
	const auto before = std::chrono::system_clock::now();
	const hcDate n = hcDate::now();
	const auto after = std::chrono::system_clock::now();
	const auto read = static_cast<long long>(n.getUnixTime() / 1000);	// nanoseconds to microseconds
	EXPECT_GE(read, microseconds(before));
	EXPECT_LE(read, microseconds(after));
	EXPECT_EQ(n.nanosec, 0u)            << "microseconds, no finer";
}

TEST(hcDate, SetSubSecondSetsTheNanosecondPart)
{
	hcDate d(1998, 11, 30, 23, 59, 60, HC_UTC);             // a leap second, sub-second parts zero
	const int128 whole = d.absoluteTime;

	EXPECT_TRUE(d.setSubSecond(250, 125, 7));
	EXPECT_EQ(d.millisec, 250u); EXPECT_EQ(d.microsec, 125u); EXPECT_EQ(d.nanosec, 7u);
	EXPECT_EQ(d.absoluteTime - whole, 250 * 1000000 + 125 * 1000 + 7);
	EXPECT_EQ(d.second, 60u);                               // the leap second survives the recompute

	EXPECT_FALSE(d.setSubSecond(1000, 0, 0));               // each component must be below 1000
	EXPECT_EQ(d.millisec, 250u);                            // and a rejected call changes nothing
}

TEST(hcDate, CopyAndAssignmentAreMemberwise)
{
	const hcDate a(2010, 4, 3, 10, 20, 30, HC_UTC);
	const hcDate b(a);
	EXPECT_TRUE(a == b);
	EXPECT_EQ(b.toSpiceString(), a.toSpiceString());
	hcDate c;
	c = a;
	EXPECT_TRUE(c == a);
	EXPECT_EQ(c.year, 2010L);
}

// ---- time standards -----------------------------------------------------------------

TEST(hcDate, LeapSecondsBeforeJ2000)
{
	EXPECT_EQ(j2000().numLSsinceBeginning(), 22u);          // 1972-07-01 … 1999-01-01
	EXPECT_FALSE(j2000().isLeapSec());
}

TEST(hcDate, TTMinusUTCAtJ2000Is64Point184Seconds)
{
	hcDate d = j2000();                                      // 12:00:00 TT
	d.convert2(HC_UTC);
	EXPECT_EQ(d.timeStandard, HC_UTC);
	EXPECT_EQ(d.hour, 11u); EXPECT_EQ(d.minute, 58u); EXPECT_EQ(d.second, 55u);
	EXPECT_EQ(d.millisec, 816u);
	EXPECT_EQ(d.absoluteTime, 0);                            // the instant is unchanged
	EXPECT_EQ(d.toString(), "2000-01-01T115855Z");
	EXPECT_EQ(j2000().toSpiceString(), "2000-01-01T11:58:55");
}

TEST(hcDate, TAIIs32Point184SecondsBehindTT)
{
	hcDate d = j2000();
	d.convert2(HC_TAI);
	EXPECT_EQ(d.hour, 11u); EXPECT_EQ(d.minute, 59u); EXPECT_EQ(d.second, 27u);
	EXPECT_EQ(d.millisec, 816u);
}

TEST(hcDate, UtcConstructionRoundTripsThroughTT)
{
	const hcDate u(2010, 4, 3, 10, 20, 30, HC_UTC);          // 2010-05-04T10:20:30 UTC
	EXPECT_EQ(u.toSpiceString(), "2010-05-04T10:20:30");
	EXPECT_EQ(u.toString(), "2010-05-04T102030Z");
	hcDate t = u;
	t.convert2(HC_TT);
	EXPECT_EQ(t.second, 36u);                                // + 66.184 s (34 leap seconds by 2010)
	EXPECT_EQ(t.minute, 21u);
	EXPECT_TRUE(t == u);
	EXPECT_EQ(u.numLSsinceBeginning(), 24u);                 // 24 entries of the table lie before 2010
}

TEST(hcDate, LeapSecondInstantIsValidOnlyInUtc)
{
	// 2005-12-31T23:59:60 UTC exists (table entry 189345665)
	hcDate ls(2005, 11, 30, 23, 59, 60, HC_UTC);
	EXPECT_EQ(ls.second, 60u);
	EXPECT_TRUE(ls.isLeapSec());
	const hcDate next(2006, 0, 0, 0, 0, 0, HC_UTC);
	EXPECT_EQ(next - ls, NS);
	EXPECT_EQ(ls.toSpiceString(), "2005-12-31T23:59:60");
}

TEST(hcDate, LeapSecondTableIsCompleteToTheLatestEntry)
{
	// 27 entries: the table ran to 2012-07-01 until 2015-07-01 (488980868) and 2017-01-01
	// (536500869) were added. No leap second has been announced since 2017-01-01, so a date
	// in 2020 sees all 27 and TT-UTC is 69.184 s.
	EXPECT_EQ(hcDate(2020, 0, 0, 0, 0, 0, HC_UTC).numLSsinceBeginning(), 27u);
	EXPECT_EQ(hcDate(2013, 0, 0, 0, 0, 0, HC_UTC).numLSsinceBeginning(), 25u);   // before 2015-07-01
	EXPECT_EQ(hcDate(2016, 0, 0, 0, 0, 0, HC_UTC).numLSsinceBeginning(), 26u);   // after it, before 2017-01-01
}

// ---- Unix time ----------------------------------------------------------------------

TEST(hcDate, UnixEpoch)
{
	hcDate d;
	d.setFromUnix(0);
	EXPECT_EQ(d.toString(), "1970-01-01T000000Z");
	EXPECT_EQ(d.getUnixTime(), 0);
	d.setFromUnix(946684800 * NS);                           // 2000-01-01T00:00:00 UTC
	EXPECT_EQ(d.toSpiceString(), "2000-01-01T00:00:00");
	EXPECT_EQ(d.getUnixTime(), 946684800 * NS);
}

// ---- strings -------------------------------------------------------------------------

TEST(hcDate, TimestampParsingAcceptsBothFormats)
{
	hcDate a("2010-05-04T10:20:30");
	hcDate b("2010-05-04T102030Z");
	EXPECT_TRUE(a == b);
	EXPECT_EQ(a.timeStandard, HC_UTC);
	EXPECT_EQ(a.year, 2010L); EXPECT_EQ(a.month, 4u); EXPECT_EQ(a.dom, 3u);
	hcDate c;
	EXPECT_FALSE(c.setFromTimeStamp("not a date"));
	EXPECT_TRUE(c.setFromTimeStamp("prefix 1999-12-31T23:59:59 suffix"));  // regex_search: embedded stamp is accepted
	EXPECT_EQ(c.year, 1999L);
}

TEST(hcDate, ToStringRoundTrip)
{
	const hcDate a(2021, 6, 14, 3, 4, 5, HC_UTC);
	EXPECT_TRUE(hcDate(a.toString()) == a);
	EXPECT_TRUE(hcDate(a.toSpiceString()) == a);
	EXPECT_TRUE(std::regex_match(a.toString(), std::regex("[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{6}Z")));
	EXPECT_EQ(a.getTOD().size(), 8u);                        // "HH:MM:SS"
}

// a locale that groups digits by three, as de_DE.UTF-8 does - made here, so that the test needs none installed
struct GroupedDigits : std::numpunct<char>
{
	char do_thousands_sep() const override { return '.'; }
	std::string do_grouping() const override { return "\3"; }
};

TEST(hcDate, TimestampsDoNotFollowTheGlobalLocale)
{
	// the three strings were formatted through the global C++ locale: where it groups digits the year came out as
	// "2.026", and the timestamp did not parse back
	const hcDate a(2026, 11, 2, 10, 20, 30, HC_UTC);
	const std::locale before = std::locale::global(std::locale(std::locale::classic(), new GroupedDigits));
	const std::string stamp = a.toString(), spice = a.toSpiceString(), tod = a.getTOD();
	std::locale::global(before);
	EXPECT_EQ(stamp, "2026-12-03T102030Z")                    << "was 2.026-12-03T102030Z";
	EXPECT_EQ(spice, "2026-12-03T10:20:30");
	EXPECT_EQ(tod, "10:20:30");
	EXPECT_TRUE(hcDate(stamp) == a)                           << "and so it parses back";
}

// ---- arithmetic and comparison -------------------------------------------------------

TEST(hcDate, ArithmeticAndOrdering)
{
	const hcDate a(2010, 4, 3, 10, 20, 30, HC_UTC);
	const hcDate b = a + DAY;
	EXPECT_EQ(b - a, DAY);
	EXPECT_EQ(b.toSpiceString(), "2010-05-05T10:20:30");
	EXPECT_TRUE(a < b);  EXPECT_TRUE(a <= b); EXPECT_TRUE(b > a); EXPECT_TRUE(b >= a);
	EXPECT_FALSE(a == b); EXPECT_TRUE(a <= a);
	hcDate c = b;
	c -= DAY;
	EXPECT_TRUE(c == a);
	c += 90 * NS;
	EXPECT_EQ(c.toSpiceString(), "2010-05-04T10:22:00");
	EXPECT_EQ((b - DAY).toSpiceString(), a.toSpiceString());
}

TEST(hcDate, MonthBoundariesAcrossLeapDay)
{
	hcDate d(2000, 1, 27, 0, 0, 0, HC_TT);                   // Feb 28 2000
	d += DAY;
	EXPECT_EQ(d.month, 1u); EXPECT_EQ(d.dom, 28u);           // Feb 29
	d += DAY;
	EXPECT_EQ(d.month, 2u); EXPECT_EQ(d.dom, 0u);            // Mar 1
	EXPECT_EQ(d.doy, 60u);
	hcDate e(1999, 11, 30, 23, 59, 59, HC_TT);
	e += NS;
	EXPECT_EQ(e.year, 2000L); EXPECT_EQ(e.doy, 0u); EXPECT_EQ(e.hour, 0u);
}

// ---- Carrington -----------------------------------------------------------------------

TEST(hcDate, CarringtonRotationNumberAndLongitude)
{
	const hcDate d(2010, 4, 3, 0, 0, 0, HC_UTC);             // 2010-05-04
	EXPECT_EQ(d.getCarringtonRotationNum(), 2096u);
	const double lon = d.getCarringtonLongitude();
	EXPECT_NEAR(lon, 211.53, 0.01);
	// crTime = 360 * rotation number + degrees travelled into it: 360*2096 + (360 - 211.53)
	const double crt = d.getCarringtonTime();
	EXPECT_NEAR(crt / 360.0, 2096.41, 0.01);
	EXPECT_EQ(static_cast<uint>(crt / 360.0), d.getCarringtonRotationNum());
}

TEST(hcDate, CarringtonRotationWindowContainsTheDate)
{
	const hcDate d(2010, 4, 3, 0, 0, 0, HC_UTC);
	const hcDate start = getCarringtonRotationStartDate(2096);
	const hcDate end = getCarringtonRotationEndDate(2096);
	EXPECT_EQ(start.toSpiceString(), "2010-04-22T18:22:01");
	EXPECT_EQ(end.toSpiceString(), "2010-05-19T23:54:22");
	EXPECT_TRUE(start < d);
	EXPECT_TRUE(d < end);
	EXPECT_NEAR(double(end - start) / double(DAY), 27.23, 0.01);   // this rotation; the mean is 27.2753
}

TEST(hcDate, CarringtonTimeRoundTrip)
{
	// The encoder counted rotations from n-1 while the decoder reads floor(crTime/360) as n,
	// so this used to come back one rotation (27.26 d) early.
	const hcDate d(2010, 4, 3, 0, 0, 0, HC_UTC);
	const hcDate back = getDateFromCarringtonTime(d.getCarringtonTime());
	EXPECT_LT(std::abs(double(back - d) / double(NS)), 60.0);
}

TEST(hcDate, CarringtonDecoderTerminatesForExtremeInputs)
{
	// getDateFromCarringtonTime iterates to a fixed point and had no bound on the loop. It stops
	// after 100 iterations now and returns the last estimate with an error message; this test
	// hangs the suite if that guard is ever lost. Real inputs converge in a handful of steps.
	EXPECT_NO_FATAL_FAILURE(getDateFromCarringtonTime(1e9));
	EXPECT_NO_FATAL_FAILURE(getDateFromCarringtonTime(-1e9));

	// and an ordinary rotation still lands where it should
	const hcDate start = getDateFromCarringtonTime(360.0 * 2096 + 0.01);
	EXPECT_EQ(start.toSpiceString(), "2010-04-22T18:22:01");
}

// ---- binary format --------------------------------------------------------------------

TEST(hcDate, BinaryRoundTrip)
{
	static_assert(sizeof(int128) == 16, "absoluteTime is written as 16 bytes");
	const hcDate a(2021, 6, 14, 3, 4, 5, HC_UTC);
	const std::filesystem::path f = std::filesystem::temp_directory_path() / ("hyperpac_test_hcTime_" + std::to_string(::getpid()) + ".bin");
	{
		std::ofstream out(f, std::ios::binary);
		hcDate w = a;
		EXPECT_TRUE(w.exportBinary(out));
	}
	EXPECT_EQ(std::filesystem::file_size(f), 16u + 4u + 4u);
	hcDate b;
	{
		std::ifstream in(f, std::ios::binary);
		EXPECT_TRUE(b.importBinary(in));
	}
	std::filesystem::remove(f);
	EXPECT_TRUE(b == a);
	EXPECT_EQ(b.timeStandard, HC_UTC);
	EXPECT_EQ(b.toSpiceString(), a.toSpiceString());
}

TEST(hcDate, BinaryRoundTripThroughAnyStream)
{
	// exportBinary took an ofstream and importBinary an ifstream, so the format could only
	// be exercised through a file. They take ostream and istream now.
	const hcDate a(2021, 6, 14, 3, 4, 5, HC_UTC);

	std::stringstream buffer(std::ios::in | std::ios::out | std::ios::binary);
	EXPECT_TRUE(a.exportBinary(buffer));
	EXPECT_EQ(buffer.str().size(), 24u);

	hcDate b;
	EXPECT_TRUE(b.importBinary(buffer));
	EXPECT_TRUE(b == a);
	EXPECT_EQ(b.timeStandard, HC_UTC);
}

TEST(hcDate, BinaryImportFromATruncatedStreamReportsFailure)
{
	// it used to return true unconditionally; it returns the stream's state now
	std::stringstream buffer(std::ios::in | std::ios::out | std::ios::binary);
	buffer.write("\0\0\0\0", 4);                      // four bytes where twenty-four are needed

	hcDate b;
	EXPECT_FALSE(b.importBinary(buffer));
}

//____value semantics_________________________________________________________________

TEST(hcDate, CopyMoveAndSelfAssignment)
{
	const hcDate a(2010, 4, 3, 10, 20, 30, HC_UTC);

	hcDate moved = a;
	const hcDate target = std::move(moved);
	EXPECT_TRUE(target == a);
	EXPECT_EQ(target.toSpiceString(), a.toSpiceString());

	hcDate self = a;
	self = self;                                        // the hand-written operator= guarded this
	EXPECT_TRUE(self == a);
	EXPECT_EQ(self.year, 2010L);
}

TEST(hcDate, OrderingAgreesWithEqualityAndWithTheInstant)
{
	const hcDate earlier(2010, 4, 3, 10, 20, 30, HC_UTC);
	const hcDate later = earlier + NS;
	hcDate sameInstantOtherStandard = earlier;
	sameInstantOtherStandard.convert2(HC_TAI);

	EXPECT_TRUE (earlier <  later);
	EXPECT_TRUE (earlier <= later);
	EXPECT_TRUE (later   >  earlier);
	EXPECT_TRUE (later   >= earlier);
	EXPECT_FALSE(earlier == later);
	EXPECT_TRUE (earlier != later);                     // C++20 gives != from ==

	// displayed differently, but the same point on the time line
	EXPECT_TRUE(sameInstantOtherStandard == earlier);
	EXPECT_FALSE(sameInstantOtherStandard < earlier);
	EXPECT_FALSE(sameInstantOtherStandard > earlier);
	EXPECT_NE(sameInstantOtherStandard.timeStandard, earlier.timeStandard);

	EXPECT_EQ((earlier <=> later),   std::strong_ordering::less);
	EXPECT_EQ((later   <=> earlier), std::strong_ordering::greater);
	EXPECT_EQ((earlier <=> sameInstantOtherStandard), std::strong_ordering::equal);
}
