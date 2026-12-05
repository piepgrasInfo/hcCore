#include "engine/hcTime.h"
#include "engine/hcConstants.h"
#include "engine/hcTools.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <regex>
#include <sstream>

using namespace std;

constexpr std::array<long int, 27> leapSeconds = { -867931157, -852033556, -820497555, -788961554, -757425553, -725803152,
									-694267151, -662731150, -631195149, -583934348, -552398347, -520862346,
									-457703945, -378734344, -315575943, -284039942, -236779141, -205243140,
									-173707139, -126273538, -79012737,  -31579136,   189345665,  284040066,
									394372867,   488980868,  536500869};

const int128 epochOffset_TAI 	= 32184000000;
const int128 epochOffset_UTC 	= 42184000000;			// what the UTC clock shows at J2000
const int128 epochOffset_UNIX	= 946727957816000000;	// what the UNIX clock shows at J2000

namespace {

constexpr uint numLeapSeconds = static_cast<uint>(leapSeconds.size());

constexpr int  carringtonEpochRotationNum	= 1891;		/*!< \brief Carrington rotation current at carringtonEpoch()	*/
constexpr double carringtonEpochLongitude	= 349.03;	/*!< \brief Carrington longitude (deg) at carringtonEpoch()	*/
constexpr uint maxCarringtonIterations		= 100;		/*!< \brief cap on getDateFromCarringtonTime's fixed point		*/
constexpr long jdJ2000						= 2451545;	/*!< \brief Julian Day number of the J2000.0 epoch				*/

/*!	\brief the TT instant, in nanoseconds since J2000, at which the i-th leap second begins
 *
 * 	Every table entry is a whole number of TT seconds since J2000 that sits 0.184 s before the UTC
 * 	instant at which the leap second takes effect: TT - TAI is 32.184 s and the table carries the
 * 	whole seconds of it. The leap second itself begins one second earlier still, which is where the
 * 	0.816 s comes from. Worked example: entry 189345665 is 2006-01-01T00:00:65 TT, UTC midnight is
 * 	0.184 s later, and 2005-12-31T23:59:60 UTC — the leap second — starts at entry - 0.816 s.
 */
int128 leapSecondStart(uint i)
{
	return leapSeconds[i] * hcDate::facSec - (hcDate::facSec - 184000000);
}

/*!	\brief how many leap seconds have been inserted at or before the TT instant tt					*/
uint leapSecondsBefore(int128 tt)
{
	uint counter = 0;
	while(counter < numLeapSeconds && leapSecondStart(counter) <= tt)
		++counter;

	return counter;
}

/*!	\brief adds one second to tt for every leap second it reaches, and returns how many
 *
 * 	Deliberately not leapSecondsBefore(): each second added can carry tt past the next entry, which
 * 	is what turning a UTC-based count into TT has to do.
 */
uint applyLeapSeconds(int128 &tt)
{
	uint counter = 0;
	while(counter < numLeapSeconds && leapSecondStart(counter) <= tt)
	{
		tt += hcDate::facSec;
		++counter;
	}

	return counter;
}

/*!	\brief integer division rounding towards minus infinity, as the calendar formulae require		*/
long int floorDiv(long int numerator, long int denominator)
{
	const long int quotient = numerator / denominator;
	return (numerator < 0 && numerator % denominator != 0) ? quotient - 1 : quotient;
}

/*!	\brief the division the calendar reconstruction performs for its two subtracted terms
 *
 * 	It truncates and then adds one when the numerator is negative and the division is inexact — the
 * 	opposite adjustment to floorDiv(). For JD < -32044, about 4800 BC, that puts the reconstructed
 * 	date two days off the standard algorithm; every later date takes the non-negative branch, where
 * 	the two agree. Kept exactly as written: correcting it is a behaviour change and belongs to an
 * 	item of its own.
 */
long int quotientAsWritten(long int numerator, long int denominator)
{
	const long int quotient = numerator / denominator;
	return (numerator < 0 && numerator % denominator != 0) ? quotient + 1 : quotient;
}

/*!	\brief 1995-01-01T00:00:00 UTC, the epoch the Carrington longitude fit is written against		*/
const hcDate &carringtonEpoch()
{
	static const hcDate epoch(1995, 0, 0, 0, 0, 0, HC_UTC, HC_GREGORIAN);
	return epoch;
}

}	// namespace


void printInt128(int128 value)
{
    if(value == 0)
    {
       cout << "0";
       return;
    }

    char string[70] 	= {0};
    char tempstr[41] 	= {0};

    const bool negative		= value<0 ? true : false;
    if(negative) value 	= -value;

    uint counter 		= 0;
    while (value != 0)
    {
        tempstr[counter++] 	= "0123456789"[value % 10];   // save last digit
        value 				/= 10;                        // drop it
    }
    tempstr[counter] 	= '\0';
    uint secCount 		= counter + (counter - 1) / 3;
    uint pCount 		= 0;

    string[0]			= negative ? '-' : '+';

    for(uint i=0;i<counter;++i)
    {
    	if(pCount == 3)
    	{
    		string[secCount--] 	= '.';
    		pCount 				= 0;
    	}
    	string[secCount--] = tempstr[i];
    	++pCount;
    }

    cout << string;
}

//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//
//                         hcDate
//
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------
//------------------------------------------------------------------------------------------------------------

bool hcDate::isLeapYear(long int year, hcCalendarID calendarID)
{
	if(calendarID == HC_JULIAN)
		return year%4 == 0;
	else if(calendarID == HC_GREGORIAN)
		return year%100 == 0 ? year%400 == 0 : year%4 == 0;

	PRINTERR("calendarID=" + to_string(calendarID) + " not supported");
	return false;
}

uint hcDate::monthLength(long int year, uint numMonth, hcCalendarID calendarID)
{
    static const uint daysPerMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if(calendarID != HC_GREGORIAN && calendarID != HC_JULIAN)
    {
        PRINTERR("calendarID=" + to_string(calendarID) + " not supported");
        return 0;
    }

    if(numMonth > 11)
    {
        PRINTERR("month " + to_string(numMonth) + " does not exist, months count from 0");
        return 0;
    }

    return numMonth == 1 && hcDate::isLeapYear(year, calendarID) ? daysPerMonth[numMonth] + 1 : daysPerMonth[numMonth];
}

int hcDate::computeDOMfromDOY(long int year, uint doy)
{
	uint month	= 0;
	int  retval	= static_cast<int>(doy);

    for(uint i=0; i<12; ++i)
    {
    	const int lengthOfMonth = static_cast<int>(hcDate::monthLength(year, i, HC_GREGORIAN));
        if(retval - lengthOfMonth >= 0)
        {
            retval -= lengthOfMonth;
            ++month;
        }
        else
            break;
    }

    if(month > 11)
    {
    	PRINTERR("DOY " + to_string(doy) + " does not exist in year " + to_string(year));
    	return -1;
    }

    return retval;
}

int hcDate::computeMonthFromDOY(long int year, uint doy)
{
	uint month	= 0;
	int  retval	= static_cast<int>(doy);

    for(uint i=0; i<12; ++i)
    {
    	const int lengthOfMonth = static_cast<int>(hcDate::monthLength(year, i, HC_GREGORIAN));
        if(retval - lengthOfMonth >= 0)
        {
            retval -= lengthOfMonth;
            ++month;
        }
        else
            break;
    }

    if(month > 11)
    {
    	PRINTERR("DOY " + to_string(doy) + " does not exist in year " + to_string(year));
    	return -1;
    }

    return static_cast<int>(month);
}

hcDate hcDate::now()
{
	hcDate retval;
	retval.setFromSystemTime();
	return retval;
}

hcDate::hcDate(long int yr, uint mon, uint dayOfMonth, uint hours, uint minutes, uint seconds,
                 hcTimeStandard timeID, hcCalendarID calID)
{
	set(yr, mon, dayOfMonth, hours, minutes, seconds, timeID, calID);
}

hcDate::hcDate(long int yr, uint dayOfYear, uint hours, uint minutes, uint seconds,
                 hcTimeStandard timeID, hcCalendarID calID)
{
	set(yr, dayOfYear, hours, minutes, seconds, timeID, calID);
}

hcDate::hcDate(double fractionalYear, hcTimeStandard timeID, hcCalendarID calID)
{
	const long yr			= static_cast<long>(trunc(fractionalYear));
	const uint numDays		= hcDate::isLeapYear(yr, calID) ? 366 : 365;
	const double yearFrac	= fractionalYear - static_cast<double>(yr);
	const uint dayOfYear	= static_cast<uint>(trunc(yearFrac * numDays));
	const uint s			= static_cast<uint>(trunc((yearFrac - static_cast<double>(dayOfYear) / numDays) * secondsPerDay * numDays));
	const uint hours		= s / 3600;
	const uint minutes		= (s - 3600 * hours) / 60;
	const uint seconds		= (s - 3600 * hours - 60 * minutes);

	set(yr, dayOfYear, hours, minutes, seconds, timeID, calID);
}

hcDate::hcDate(const std::string &timestamp)
{
	setFromTimeStamp(timestamp);
}

void hcDate::reset()
{
	*this = hcDate{};
}

bool hcDate::setSubSecond(uint millisecond, uint microsecond, uint nanosecond)
{
	if(millisecond > 999 || microsecond > 999 || nanosecond > 999)
	{
		PRINTERR("sub-second components must each be below 1000 (got " + to_string(millisecond)
				+ "/" + to_string(microsecond) + "/" + to_string(nanosecond) + ")");
		return false;
	}

	millisec	= millisecond;
	microsec	= microsecond;
	nanosec		= nanosecond;
	computeInternalTT();

	return true;
}

hcDate &hcDate::operator+=(int128 timeDiff)
{
	absoluteTime += timeDiff;
	convert2(timeStandard);
	return *this;
}

hcDate &hcDate::operator-=(int128 timeDiff)
{

	absoluteTime -= timeDiff;
	convert2(timeStandard);
	return *this;
}

int128 hcDate::operator-(const hcDate &other) const
{
    return this->absoluteTime - other.absoluteTime;
}

hcDate operator+(hcDate lhs, int128 timeDiff)
{
	lhs += timeDiff;
	return lhs;
}

hcDate operator-(hcDate lhs, int128 timeDiff)
{
	lhs -= timeDiff;
	return lhs;
}

bool hcDate::operator==(const hcDate &other) const noexcept
{
	return absoluteTime == other.absoluteTime;
}

std::strong_ordering hcDate::operator<=>(const hcDate &other) const noexcept
{
	return absoluteTime <=> other.absoluteTime;
}

bool hcDate::set(long int yr, uint dayOfYear, uint hours, uint minutes, uint seconds,
                 hcTimeStandard timeID, hcCalendarID calID){

    if(calID != HC_GREGORIAN)
    {
        PRINTERR("only the Gregorian calendar is supported (not enum " + to_string(calID) + ")");
        reset();
        return false;
    }

    if(!(timeID == HC_TT || timeID == HC_UTC || timeID == HC_TAI))
    {
        PRINTERR("time standard (enum " + to_string(timeID) + ") not supported");
        reset();
        return false;
    }

    const int mon			= computeMonthFromDOY(yr, dayOfYear);
    const int dayOfMonth	= computeDOMfromDOY(yr, dayOfYear);

	if(mon == -1 || dayOfMonth == -1)
	{
		PRINTERR("day of year " + to_string(dayOfYear) + " is not valid in year " + to_string(yr));
		reset();
		return false;
	}

    calendarID		= calID;
    timeStandard	= timeID;
    year			= yr;
    doy				= dayOfYear;
    month			= static_cast<uint>(mon);
    dom				= static_cast<uint>(dayOfMonth);
    hour			= hours;
    minute			= minutes;
    second			= seconds;
    millisec		= 0;
    microsec		= 0;
    nanosec			= 0;

    if(hours > 23 || minutes > 59
                  || (seconds > 60 && timeID == HC_UTC)
                  || (seconds > 59 && timeID == HC_TT)
                  || (seconds > 59 && timeID == HC_TAI))
    {
        PRINTERR("invalid time of day " + to_string(hours) + ":" + to_string(minutes) + ":" + to_string(seconds)
        		+ " for time standard enum " + to_string(timeID));
        reset();
        return false;
    }

    if(hcDate::isLeapYear(year, calendarID) ? dayOfYear > 365 : dayOfYear >= 365)
    {
        PRINTERR("day of year " + to_string(dayOfYear) + " does not exist in year " + to_string(yr));
        reset();
        return false;
    }

    computeInternalTT();

    return validateLeapSecond();
}

bool hcDate::set(long int yr, uint mon, uint dayOfMonth, uint hours, uint minutes, uint seconds,
                 hcTimeStandard timeID, hcCalendarID calID){

    if(calID != HC_GREGORIAN)
    {
    	PRINTERR("Only Gregorian calendar supported yet! (not enum " + to_string(calID) + ")");
        reset();
        return false;
    }

    if(!(timeID == HC_TT || timeID == HC_UTC || timeID == HC_TAI))
    {
        PRINTERR("Time standard (enum " + to_string(timeID) + ") not supported!");
        reset();
        return false;
    }

    calendarID		= calID;
    timeStandard	= timeID;
    year			= yr;
    month			= mon;
    dom				= dayOfMonth;
    hour			= hours;
    minute			= minutes;
    second			= seconds;
    millisec		= 0;
    microsec		= 0;
    nanosec			= 0;

    if(hours > 23 || minutes > 59
                  || (seconds > 60 && timeID == HC_UTC)
                  || (seconds > 59 && timeID == HC_TT)
                  || (seconds > 59 && timeID == HC_TAI))
    {
        PRINTERR("invalid time of day " + to_string(hours) + ":" + to_string(minutes) + ":" + to_string(seconds)
        		+ " for time standard enum " + to_string(timeID));
        reset();
        return false;
    }

    if(mon > 11)
    {
        PRINTERR("month " + to_string(mon) + " does not exist, months count from 0");
        reset();
        return false;
    }

    if(dayOfMonth >= hcDate::monthLength(yr, mon, calID))
    {
        PRINTERR("month " + to_string(mon) + " of year " + to_string(yr) + " has only "
        		+ to_string(hcDate::monthLength(yr, mon, calID)) + " days, day " + to_string(dayOfMonth) + " was given");
        reset();
        return false;
    }

    computeDOY();
    computeInternalTT();

    return validateLeapSecond();
}

/*	A second of 60 is only legal on a date the leap-second table names. The check needs
 * 	absoluteTime, which computeInternalTT() produces and isLeapSec() reads, so set() asks here
 * 	instead of having computeInternalTT() quietly reset the object after set() had already
 * 	reported success.
 */
bool hcDate::validateLeapSecond()
{
	if(second != 60 || isLeapSec())
		return true;

	PRINTERR("second 60 was given, but " + toSpiceString() + " is not a leap second");
	reset();

	return false;
}

void hcDate::setFromSystemTime()
{
	// microseconds, as the clock this replaces counted them
	const auto sinceEpoch = std::chrono::duration_cast<std::chrono::microseconds>(
			std::chrono::system_clock::now().time_since_epoch());
	setFromUnix(static_cast<int128>(sinceEpoch.count()) * 1000);

}

bool hcDate::setFromTimeStamp(const string &timestamp)
{
	const string regex1 = "([0-9]{4})-([0-9]{2})-([0-9]{2})T([0-9]{2}):([0-9]{2}):([0-9]{2})";
	const string regex2 = "([0-9]{4})-([0-9]{2})-([0-9]{2})T([0-9]{2})([0-9]{2})([0-9]{2})Z";

	const std::regex pattern1(regex1, std::regex::icase);
	const std::regex pattern2(regex2, std::regex::icase);

	match_results<string::const_iterator> what;

	if(std::regex_search(timestamp, what, pattern1))
	{
		//cout << timestamp << " is pattern 1\n";
		char *end;
		const long yr		= strtol(what[1].str().data(), &end, 10);
		const long mon		= strtol(what[2].str().data(), &end, 10);
		const long day		= strtol(what[3].str().data(), &end, 10);
		const long hours	= strtol(what[4].str().data(), &end, 10);
		const long minutes	= strtol(what[5].str().data(), &end, 10);
		const long seconds	= strtol(what[6].str().data(), &end, 10);

		return set(yr, static_cast<uint>(mon - 1), static_cast<uint>(day - 1),
				static_cast<uint>(hours), static_cast<uint>(minutes), static_cast<uint>(seconds), HC_UTC, HC_GREGORIAN);
	}

	if(std::regex_search(timestamp, what, pattern2))
	{
		//cout << timestamp << "is pattern 2\n";
		char *end;
		const long yr		= strtol(what[1].str().data(), &end, 10);
		const long mon		= strtol(what[2].str().data(), &end, 10);
		const long day		= strtol(what[3].str().data(), &end, 10);
		const long hours	= strtol(what[4].str().data(), &end, 10);
		const long minutes	= strtol(what[5].str().data(), &end, 10);
		const long seconds	= strtol(what[6].str().data(), &end, 10);

		return set(yr, static_cast<uint>(mon - 1), static_cast<uint>(day - 1),
				static_cast<uint>(hours), static_cast<uint>(minutes), static_cast<uint>(seconds), HC_UTC, HC_GREGORIAN);
	}

	return false;
}

void hcDate::setFromTT(int128 ttSinceJ2000)
{
	reset();
	absoluteTime = ttSinceJ2000;
	convert2(HC_TT);
}

void hcDate::setFromUnix(int128 unixTime)
{
	reset();
	this->absoluteTime = unixTime - epochOffset_UNIX;

	applyLeapSeconds(absoluteTime);

	convert2(HC_TT);
	convert2(HC_UTC);
}

void hcDate::setFromJD(long int julianDayNum, double frac)
{
    this->calendarID    = HC_GREGORIAN;
    this->timeStandard  = HC_TT;
    this->absoluteTime  = getTTfromJD(julianDayNum);
    absoluteTime += static_cast<int128>(frac * secondsPerDay * facSec);
    this->equTTtime     = absoluteTime;
    this->timeSinceJ2000= absoluteTime;
    setFromInternalTT();
}

void hcDate::setFromCarringtonTime(const double &crTime)
{
	*this = getDateFromCarringtonTime(crTime);
}

hcDate hcDate::getCarringtonRotStartDate() const
{
	return getCarringtonRotationStartDate(getCarringtonRotationNum());
}

hcDate hcDate::getCarringtonRotEndDate() const
{
	return getCarringtonRotationEndDate(getCarringtonRotationNum());
}

uint hcDate::computeDOY(){

    doy = 0;
    for(uint i=0;i<month;++i)
        doy += hcDate::monthLength(year, i, calendarID);

    doy += dom;
    return doy;
}

void hcDate::computeInternalTT()
{
	const long int a = (14 - (month+1)) / 12;
	const long int y = year + 4800 - a;
	const long int m = (month+1) + 12 * a - 3;

	const long int JD = (dom+1) + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045;

	equTTtime 	= getTTfromJD(JD) - (secondsPerDay / 2) * facSec;	// a Julian Day starts at noon
	equTTtime += hour 		* 3600 	* facSec;
	equTTtime += minute 	* 60 	* facSec;
	equTTtime += second     * facSec;
	equTTtime += millisec 	* (facSec / 1000);
	equTTtime += microsec 	* (facSec / 1000000);
	equTTtime += nanosec  	* (facSec / 1000000000);

	timeSinceJ2000	= equTTtime;

    if(timeStandard == HC_TT)
    {        
        absoluteTime 	= timeSinceJ2000;
    }

    if(timeStandard == HC_TAI)
    {
        timeSinceJ2000 	= equTTtime + epochOffset_TAI;
        absoluteTime 	= equTTtime + epochOffset_TAI;
    }

    if(timeStandard == HC_UTC)
    {
        timeSinceJ2000 	= equTTtime + epochOffset_UTC;
        absoluteTime	= equTTtime + epochOffset_UTC;

        timeSinceJ2000 += 2 * applyLeapSeconds(absoluteTime) * facSec;

        if(second == 60)
		{
			// whether this really is a leap second is set()'s to decide, once absoluteTime exists
			timeSinceJ2000 	-= 2 * facSec;
			absoluteTime	-= 1 * facSec;
		}
    }
}

hcJulianDate hcDate::getJulianDate() const
{
	hcDate temp = *this;
	temp.convert2(HC_UTC);

	hcJulianDate retval;
	getJDfromDate(temp.year, temp.month, temp.dom, temp.hour, temp.minute, temp.second, temp.calendarID,
			retval.day, retval.frac);

	return retval;
}

hcJulianDate hcDate::getModifiedJulianDate() const
{
	hcJulianDate retval = getJulianDate();

	retval.frac	-= 0.5L;
	retval.day	-= 2400000;

	if(retval.frac < 0.0L)
	{
		retval.frac	+= 1.0L;
		retval.day	-= 1;
	}

	return retval;
}

hcFloat getCarFit(hcFloat x)
{
	// the following procedure has been adopted as explained at http://umtof.umd.edu/pm/crn/CARRTIME.HTML
	const long double a1	= 0.26109;
	const long double a2	= -3.61907E-5;
	const long double a3	= 365.26103;
	const long double a4	= 1.91670;
	const long double a5	= -0.13059;
	const long double a6	= -0.00501286;
	const long double a7	= -0.0835779;
	const long double a8	= -0.17530;
	const long double a9	= -0.00560569;
	const long double a10= -0.0134916;

	const long double ret	= a1 + a2*x
						+ a4 * sinl(2*PI*x/a3) + a5 * sinl(4*PI*x/a3) + a6 * sinl(6*PI*x/a3)
						+ a7 * cosl(2*PI*x/a3) + a8 * cosl(4*PI*x/a3) + a9 * cosl(6*PI*x/a3) - (x>364 && x<713 ? a10 : 0.0);

	return ret;
}

long double hcDate::carringtonLongitudeRaw() const
{
	// whole seconds first, as the original did: the fit is written against integer seconds
	const long double x = static_cast<long double>((*this - carringtonEpoch()) / facSec) / secondsPerDay;

	return carringtonEpochLongitude - (360.0 * x / carringtonSynodicPeriodDays) + getCarFit(x);
}

double hcDate::getCarringtonLongitude() const
{
	const long double lon	= carringtonLongitudeRaw();
	const int n				= floor(lon/360.0);								// full rotations since the epoch

	return lon - n*360;
}

double hcDate::getCarringtonTime() const
{
	//Actually the canonical zero meridian used today is the one that passed through the ascending node of the solar equator
	//on the ecliptic at Greenwich mean noon on January 1, 1854 (Julian Day 239 8220.0)
	//hcDate ep(1854, 0, 0, 12, 0, 0, HC_UTC, HC_GREGORIAN);	// this is not the starting time
	//ep.setFromJD(2398167, 0.40193);							// TODO: is this the starting point or 1854-01-01 ?

	// crTime = 360 * rotation number + degrees travelled into that rotation, which is what
	// getDateFromCarringtonTime() decodes: it reads floor(crTime/360) as the rotation number.
	// Counting from n-1 here made the round trip land one rotation (27.26 d) early.
	const double longitude	= getCarringtonLongitude();
	const uint n				= getCarringtonRotationNum();
	const double retval 		= 360.0 * static_cast<int>(n) + (360.0 - longitude);
	return retval;
}

uint hcDate::getCarringtonRotationNum() const
{
	const int n = floor(carringtonLongitudeRaw()/360.0);

	return static_cast<uint>(carringtonEpochRotationNum - n);
}

int128 hcDate::getUnixTime() const
{
	int128 result = absoluteTime + epochOffset_UNIX - numLSsinceBeginning() * facSec;
	if(isLeapSec())
		result += 1 * facSec;
	return result;
}

string hcDate::getTOD() const
{
	hcDate date = *this;
	date.convert2(HC_UTC);
	std::array<char, 16> text{};
	std::snprintf(text.data(), text.size(), "%02u:%02u:%02u", date.hour, date.minute, date.second);
	return text.data();
}

void hcDate::setFromInternalTT()
{
	const bool thisIsLeapSecond = isLeapSec();
	if(thisIsLeapSecond && timeStandard == HC_UTC)
		equTTtime -= 1 * facSec;

	const long int JD = getJDfromTT(equTTtime);

	const long int a = JD + 32044;
	const long int b = floorDiv(4 * a + 3, 146097);
	const long int c = a - quotientAsWritten(146097 * b, 4);
	const long int d = floorDiv(4 * c + 3, 1461);
	const long int e = c - quotientAsWritten(1461 * d, 4);
	const long int m = floorDiv(5 * e + 2, 153);


	year 	= 100 * b + d - 4800 + m / 10;
	month 	= m + 3 - 12 * (m / 10) - 1;
	dom		= e - (153 * m + 2) / 5;

	int128 tempVal;

	tempVal = equTTtime - getTTfromJD(JD) + 43200 * facSec;

	if(tempVal >= secondsPerDay * facSec)
	{
		tempVal -= secondsPerDay * facSec;

		if(dom + 1 >= hcDate::monthLength(year, month, calendarID))
		{
			if(month == 11)
			{
				year 	+= 1;
				month 	=  0;
				dom 	=  0;
			}
			else
			{
				month	+= 1;
				dom 	=  0;
			}
		}
		else
		{
			dom	+= 1;
		}
	}

	hour = tempVal / 3600 / facSec;

	tempVal	= tempVal - 3600 * facSec * hour;						// seconds after hour started
	minute	= tempVal / 60 / facSec;

	tempVal = tempVal - 60   * facSec * minute;						// seconds after minute started
	second	= tempVal / facSec;

	tempVal = tempVal -        facSec * second;                     // milliseconds after second started
	millisec = (tempVal * 1000 ) / facSec;

	tempVal = tempVal - (millisec * facSec) / 1000;                  // you get the idea
	microsec = (tempVal * 1000000 ) / facSec;

	tempVal = tempVal - (microsec  * facSec ) / 1000000;
	nanosec = (tempVal * 1000000000) / facSec;

	if(timeStandard == HC_UTC && thisIsLeapSecond)
	{
		second 		+= 1;
		equTTtime 	+= 1 * facSec;
	}

	computeDOY();
}

void hcDate::convert2(hcTimeStandard target)
{
	if(target == HC_TT)
	{
		//cout << "TT\n";
		equTTtime		= absoluteTime;
		timeSinceJ2000	= absoluteTime;
		timeStandard	= target;
		setFromInternalTT();
		return;
	}

	if(target == HC_TAI)
	{
		//cout << "TAI\n";
		equTTtime		= absoluteTime - epochOffset_TAI;
		timeSinceJ2000	= absoluteTime;
		timeStandard	= target;
		setFromInternalTT();
		return;
	}

	if(target == HC_UTC)
	{
		//cout << "UTC\n";
		equTTtime		= absoluteTime - epochOffset_UTC;
		timeSinceJ2000	= absoluteTime;
		timeStandard	= target;

		const uint numLS = leapSecondsBefore(absoluteTime);
		equTTtime		-= numLS * facSec;
		timeSinceJ2000	+= numLS * facSec;

		if(isLeapSec())
		{
			equTTtime		+= 1 * facSec;
			timeSinceJ2000 	-= 1 * facSec;
		}
		setFromInternalTT();
		return;
	}

    PRINTERR("conversion from time standard enum " + to_string(timeStandard) + " to enum " + to_string(target) + " is not supported");
}

uint hcDate::numLSsinceBeginning() const
{
	return leapSecondsBefore(absoluteTime);
}

bool hcDate::isLeapSec() const
{
	for(uint i = 0; i < numLeapSeconds && leapSecondStart(i) <= absoluteTime; ++i)
		if(absoluteTime - leapSecondStart(i) < facSec)
			return true;

	return false;
}

/*	0 - monday
 * 	1 - tuesday
 * 	2 - wednesday
 * 	3 - thursday
 * 	4 - friday
 * 	5 - saturday
 * 	6 - sunday
 */
uint hcDate::getWeekDay() const
{
	const hcJulianDate julian = getJulianDate();

	// A Julian Day starts at noon, a civil day at midnight, so the JD of any instant before
	// 12:00 still carries the previous day's number plus a fraction of .5 or more. floor(JD+0.5)
	// is the civil day; taking the day number alone reported the previous weekday every morning.
	const long civilDay = static_cast<long>(floorl(julian.day + julian.frac + 0.5L));
	return static_cast<uint>(civilDay % 7);
}

string hcDate::toString() const
{
	hcDate date = *this;
	//cout << "this: " << this->year << "-" << this->month << "-" << this->dom << "\n";
	//cout << "date: " << date.year << "-" << date.month << "-" << date.dom << "\n";
	date.convert2(HC_UTC);
	//cout << "date: " << date.year << "-" << date.month << "-" << date.dom << "\n";
	std::array<char, 48> text{};
	std::snprintf(text.data(), text.size(), "%04ld-%02u-%02uT%02u%02u%02uZ",
			date.year, date.month+1, date.dom+1, date.hour, date.minute, date.second);
	return text.data();
}

string hcDate::toSpiceString() const
{
	hcDate date = *this;
	date.convert2(HC_UTC);
	std::array<char, 48> text{};
	std::snprintf(text.data(), text.size(), "%04ld-%02u-%02uT%02u:%02u:%02u",
			date.year, date.month+1, date.dom+1, date.hour, date.minute, date.second);
	return text.data();
}

/*	The on-disk format is 24 bytes in the host's own byte order: absoluteTime as 16 bytes of
 * 	TT nanoseconds since J2000, then the time standard and the calendar identifier as 4 bytes
 * 	each. Both enums have a fixed underlying type so that stays true whatever the compiler
 * 	would otherwise choose. Readers of files written before this: the layout is unchanged.
 */
static_assert(sizeof(int128) == 16,				"the binary format writes absoluteTime as 16 bytes");
static_assert(sizeof(hcTimeStandard) == 4,		"the binary format writes the time standard as 4 bytes");
static_assert(sizeof(hcCalendarID) == 4,		"the binary format writes the calendar id as 4 bytes");

bool hcDate::exportBinary(std::ostream &stream) const
{
	stream.write(reinterpret_cast<const char*>(&absoluteTime), sizeof(int128));
	stream.write(reinterpret_cast<const char*>(&timeStandard), sizeof(int));
	stream.write(reinterpret_cast<const char*>(&calendarID),   sizeof(int));

	return stream.good();
}

bool hcDate::importBinary(std::istream &stream)
{
	int128 absT = 0;
	stream.read(reinterpret_cast<char*>(&absT), sizeof(int128));
	setFromTT(absT);

	hcTimeStandard timeStd = HC_TT;
	stream.read(reinterpret_cast<char*>(&timeStd), sizeof(int));
	convert2(timeStd);

	stream.read(reinterpret_cast<char*>(&calendarID), sizeof(int));

	return stream.good();
}

void hcDate::dump() const{

    stringstream calendar, timestd, dayOfWeek;
    const uint dow = getWeekDay();

    calendar 	<< (calendarID == HC_GREGORIAN ? "GREGORIAN" : (calendarID == HC_JULIAN ? "JULIAN" : "UNKNOWN"));
    timestd  	<< (timeStandard == HC_TT ? "TT" : (timeStandard == HC_TAI ? "TAI" : (timeStandard == HC_UTC ? "UTC" : "UNKNOWN")));
    dayOfWeek	<< (dow==0?"Monday":(dow==1?"Tuesday":(dow==2?"Wednesday":(dow==3?"Thursday":(dow==4?"Friday":(dow==5?"Saturday":"Sunday"))))));

    const hcJulianDate julian = getJulianDate();

    cout << "--- Dumping date:---\n\n";
    cout << setw(30) << setfill(' ') << left << "CalendarID:" 		<< calendar.str() << "\n";
    cout << setw(30) << setfill(' ') << left << "Time Standard:" 	<< timestd.str() << "\n";
    cout << setw(30) << setfill(' ') << left << "Day of Week:" 		<< dayOfWeek.str() << "\n";
    cout << setw(30) << setfill(' ') << left << "YYYY-MM-DD_HH:MM:SS:MS:US:NS:";
    cout << setw(4)  << setfill('0') << right << year 	<< "-" << setw(2) << setfill('0') << right << (month + 1) 	<< "-";
    cout << setw(2)  << setfill('0') << right << (dom+1) << "_";
    cout << setw(2)  << setfill('0') << right << hour 	<< ":" << setw(2) << setfill('0') << right << minute      	<< ":";
    cout << setw(2)  << setfill('0') << right << second  << ":" << setw(3) << setfill('0') << right << millisec 		<< ":";
    cout << setw(3)  << setfill('0') << right << microsec<< ":" << setw(3) << setfill('0') << right << nanosec 		<< "\n";
    cout << setw(30) << setfill(' ') << left << "toString:" << toString() << "\n";
    cout << setw(30) << setfill(' ') << left << "Julian Day: " << julian.day << "\n";
    cout << setw(30) << setfill(' ') << left << "Julian Day Fraction: " << static_cast<double>(julian.frac) << "\n";
    cout << setw(30) << setfill(' ') << left << "UNIX:";printInt128(getUnixTime()); cout << "\n";
    cout << setw(30) << setfill(' ') << left << "AbsoluteTime (TT - s):";printInt128(absoluteTime / facSec);cout << "\n";
    cout << setw(30) << setfill(' ') << left << "AbsoluteTime (TT - ms):";printInt128(absoluteTime * 1000 / facSec);cout << "\n";
    cout << setw(30) << setfill(' ') << left << "AbsoluteTime (TT - ns):";printInt128(absoluteTime);cout << "\n";
    cout << setw(30) << setfill(' ') << left << "Nanoseconds since epoch:";printInt128(timeSinceJ2000);cout << "\n";
    cout << setw(30) << setfill(' ') << left << "Equ TT time (ns)";printInt128(equTTtime);cout << "\n";
    cout << "--------------------------------------------------------------------\n\n";

}

/*	WARNING: Julian Day is calculated from UT, not TT as is done here.
 * 	The difference is tiny, though this needs to be fixed if high accuracy
 * 	computations are necessary. Maybe introduce equUTCtime?
 */
int128 getTTfromJD(long int jd)
{
	return (jd - jdJ2000) * hcDate::facSec * secondsPerDay;
}

/*	WARNING: Julian Day is calculated from UT, not TT as is done here.
 * 	The difference is tiny, though this needs to be fixed if high accuracy
 * 	computations are necessary.  Maybe introduce equUTCtime?
 */
long int getJDfromTT(int128 tttime)
{
	const long double jd 	= jdJ2000 + tttime / 86400.0 / hcDate::facSec;
	const long retval		= floor(jd);

	return retval;
}

bool getJDfromDate(long int year, uint month, uint dom, uint hour, uint minute, uint second, hcCalendarID calendarID,
		long &jd, long double &frac)
{
	if(calendarID != HC_JULIAN && calendarID != HC_GREGORIAN)
	{
		PRINTERR("calendarID=" + to_string(calendarID) + " not supported");
		return false;
	}

	++month;
	++dom;

	const long y		= month > 2 ? year	: year - 1;			// a uint here wrapped every year before 1
	const uint m		= month > 2 ? month	: month + 12;
	const long double d	= dom + hour/24.0 + minute/1440.0 + second/86400.0;
	const long b		= calendarID == HC_JULIAN ? 0
							: 2 - static_cast<long>(floor(y/100.0)) + static_cast<long>(floor(y/400.0));

	const long double jdFrac	= floorl(365.25L*(y+4716)) + floorl(30.6001L*(m+1)) + d + b - 1524.5L;
	jd 					= static_cast<long>(floorl(jdFrac));
	frac				= jdFrac - jd;

	return true;
}

hcDate getDateFromCarringtonTime(const double &crTime)
{
	const int crNum			= floor(crTime/360.0);
	const long double crLong	= 360 - (crTime - crNum*360.0);

	hcDate date			= carringtonEpoch();

	int128 dist			= 3600*hcDate::facSec;
	long double x		= 0;
	uint iterations		= 0;

	while(static_cast<int>(dist/hcDate::facSec) != 0)
	{
		if(++iterations > maxCarringtonIterations)
		{
			PRINTERR("Carrington time " + to_string(crTime) + " did not converge within "
					+ to_string(maxCarringtonIterations) + " iterations; returning the last estimate");
			break;
		}

		x				= (crLong - (crNum - carringtonEpochRotationNum)*360.0 - carringtonEpochLongitude - getCarFit(x))
							* (-carringtonSynodicPeriodDays/360.0);
		const hcDate newDate	= carringtonEpoch() + x * hcDate::facSec * secondsPerDay;
		dist			= date - newDate;
		date			= newDate;
	}

	return date;
}

hcDate getCarringtonRotationStartDate(uint crNum)
{
	return getDateFromCarringtonTime(360.0*crNum + (double)0.01);
}

hcDate getCarringtonRotationEndDate(uint crNum)
{
	return getDateFromCarringtonTime(360.0*(crNum+1) - (double)0.01);
}
