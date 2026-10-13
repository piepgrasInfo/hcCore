#ifndef HCTIME_H
#define HCTIME_H

#include <compare>
#include <iosfwd>		// only std::ostream& / std::istream& parameters are declared here
#include <string>


using int128 = __int128_t;	/*!< \brief signed 128-bit integer: every time value in this header counts in it	*/
using uint = unsigned int;	/*!< \brief the project's spelling of unsigned int									*/

static_assert(sizeof(int128) == 16,
		"hcDate keeps time as 128-bit nanoseconds since J2000; a narrower type cannot hold the range");

/*!	\file
 * 	\brief hcDate, the instant in time the whole project is built on, and the calendar arithmetic around it
 *
 * 	Everything dated in HyperpaC — a PFSS solution, a magnetogram, a spacecraft trajectory sample,
 * 	a Carrington rotation — carries an hcDate. The class stores one instant as a signed 128-bit
 * 	count of nanoseconds of Terrestrial Time since the J2000.0 epoch, and presents it in whichever
 * 	of TT, TAI or UTC the caller asked for.
 *
 * 	Two conventions bite newcomers and are worth stating once: **months and days of the month count
 * 	from zero** (January is 0, the first of the month is 0), and the day of year counts from zero
 * 	as well, while hours, minutes and seconds count normally. The strings produced by toString()
 * 	and toSpiceString() add the one back, so they read the way a human expects.
 */

/*!	\brief the calendar in use for a date																				*/
enum hcCalendarIdentifier : int
{
	HC_GREGORIAN,	/*!< \brief the Gregorian calendar, with the century exception to the leap rule	*/
	HC_JULIAN		/*!< \brief the Julian calendar, where every fourth year is a leap year			*/
};
using hcCalendarID = hcCalendarIdentifier;		/*!< \brief shorthand for hcCalendarIdentifier				*/

/*!	\brief the time standard a date is displayed in
 *
 * 	HC_TT is Terrestrial Time, the scale hcDate::absoluteTime counts in. HC_TAI is atomic time,
 * 	32.184 s behind TT exactly. HC_UTC additionally carries the leap seconds of the table in
 * 	hcTime.cpp, which is what makes it the only one of the three where a second of 60 can occur.
 */
enum hcTimeStandard : int
{
	HC_TT,		/*!< \brief Terrestrial Time, the scale hcDate::absoluteTime counts in				*/
	HC_UTC,		/*!< \brief Coordinated Universal Time, the only one of the three carrying leap seconds	*/
	HC_TAI		/*!< \brief International Atomic Time, exactly 32.184 s behind TT					*/
};

/*!	\brief writes a 128-bit integer to stdout in groups of three digits, which no stream does
 * 	\param	value			the number to print
 */
void printInt128(int128 value);

/*!	\brief a Julian Day number kept as a whole day plus the fraction of a day
 *
 * 	The value is day + frac. They are kept apart because a double cannot hold a present-day Julian
 * 	Date (about 2.46e6) to sub-second precision, and because callers of hcDate::getJulianDate()
 * 	nearly always want the two separately anyway.
 */
struct hcJulianDate
{
	long		day		= 0;	/*!< \brief whole Julian Day number											*/
	long double	frac	= 0;	/*!< \brief fraction of the day elapsed since noon UT, in [0, 1)			*/
};

/*!	\brief one instant in time, in Terrestrial Time, with a calendar view of it
 *
 * 	**What it models.** A point on the time line, held in #absoluteTime as nanoseconds of
 * 	Terrestrial Time since J2000.0 (2000-01-01T12:00:00 TT). Everything else the class exposes —
 * 	the year, month, day, hour and the two other counters — is a *view* of that one number in the
 * 	standard named by #timeStandard. Two hcDates are equal, and order, by the instant alone; the
 * 	standard they happen to be displayed in does not enter into it.
 *
 * 	**Value semantics.** hcDate owns nothing, is trivially copyable, and copying it is the whole of
 * 	assignment. A default-constructed hcDate is the J2000.0 epoch — it does *not* read the clock;
 * 	now() does that.
 *
 * 	**The public fields are a view, and writing them is not supported.** They are public for
 * 	historical reasons and are read all over the project, but assigning to one leaves #absoluteTime
 * 	unchanged and the object inconsistent: the synchronisation used to be a public method and is
 * 	now private, so the supported way in is a set() overload, one of the setFromXxx() methods, or
 * 	setSubSecond(). Privatising them behind getters is a change of about 180 lines across a dozen
 * 	files and is recorded as deferred.
 *
 * 	**Units and frames.** Times are nanoseconds unless a name says otherwise; #facSec is the
 * 	conversion. Angles out of the Carrington methods are degrees. Nothing here is a duration type:
 * 	subtracting two dates gives a plain int128 of nanoseconds.
 *
 * 	**Threads.** Const members are safe to call concurrently on the same object — the ones that
 * 	need a different standard work on a copy. Concurrent mutation is not.
 *
 * 	\warning Months and days of the month count from **zero**. January is 0 and the first of the
 * 			 month is 0, as is the first day of the year.
 * 	\todo	 Make the calendar fields private with getters, so the view cannot be written; see
 * 			 refactor/BUGS.md.
 */
class hcDate{
public:

	static constexpr int128 facSec = 1000000000;
		/*!< \brief nanoseconds per second: the unit every int128 in this class counts in			*/

	/*!	\brief length of a month in days
	 * 	\param	year			the year, needed because February depends on it
	 * 	\param	numMonth		the month, counting from 0 for January
	 * 	\param	calendarID		which calendar's leap rule to apply
	 * 	\return the number of days, or 0 with an error for a month above 11 or an unknown calendar
	 */
	[[nodiscard]] static uint monthLength(long int year, uint numMonth, hcCalendarID calendarID);

	/*!	\brief day of month from day of year, both counting from 0
	 * 	\param	year			the year, needed for the leap day
	 * 	\param	doy				day of year, 0 for 1 January
	 * 	\return the day of the month, or -1 with an error if that day of year does not exist
	 */
	[[nodiscard]] static int computeDOMfromDOY(long int year, uint doy);

	/*!	\brief month from day of year, both counting from 0
	 * 	\param	year			the year, needed for the leap day
	 * 	\param	doy				day of year, 0 for 1 January
	 * 	\return the month, or -1 with an error if that day of year does not exist
	 */
	[[nodiscard]] static int computeMonthFromDOY(long int year, uint doy);

	/*!	\brief whether a year carries a leap day
	 * 	\param	year			the year to test
	 * 	\param	calendarID		HC_GREGORIAN applies the century rule, HC_JULIAN does not
	 * 	\return true if February has 29 days that year
	 */
	[[nodiscard]] static bool isLeapYear(long int year, hcCalendarID calendarID);

	/*!	\brief the current instant, read from the system clock, displayed in UTC
	 * 	\return a date for now; this is the only thing in the class that reads the clock
	 */
	[[nodiscard]] static hcDate now();

    hcCalendarID calendarID     = HC_GREGORIAN; /*!< \brief calendar the view below is expressed in							*/
    hcTimeStandard timeStandard = HC_TT;        /*!< \brief time standard the view below is expressed in						*/

    int128 absoluteTime         = 0;            /*!< \brief the instant: nanoseconds of TT since J2000.0 — the one authoritative field	*/
    int128 equTTtime            = 0;            /*!< \brief what a TT clock reads at this instant, in nanoseconds since J2000			*/
    int128 timeSinceJ2000       = 0;            /*!< \brief nanoseconds since J2000 as counted in #timeStandard							*/

    long int year   = 2000;	/*!< \brief year, negative before the common era; -4712 is the Julian Day epoch	*/
    uint doy        = 0;	/*!< \brief day of year, 0 for 1 January										*/

    uint month      = 0;	/*!< \brief month, 0 for January												*/
    uint dom        = 0;	/*!< \brief day of month, 0 for the 1st											*/
    uint hour       = 12;	/*!< \brief hour of day, 0..23													*/
    uint minute     = 0;	/*!< \brief minute of hour, 0..59												*/
    uint second     = 0;	/*!< \brief second of minute, 0..59, or 60 during an inserted leap second		*/
    uint millisec   = 0;	/*!< \brief milliseconds of the second, 0..999									*/
    uint microsec   = 0;	/*!< \brief microseconds of the millisecond, 0..999								*/
    uint nanosec    = 0;	/*!< \brief nanoseconds of the microsecond, 0..999								*/

    hcDate() = default;
    	/*!< \brief the J2000.0 epoch, 2000-01-01T12:00:00 TT; use now() for the current time		*/

	/*!	\brief a date from calendar values
	 * 	\param	yr				the year
	 * 	\param	mon				the month, 0 for January
	 * 	\param	dayOfMonth		the day of the month, 0 for the 1st
	 * 	\param	hours			hour of day, 0..23
	 * 	\param	minutes			minute of hour, 0..59
	 * 	\param	seconds			second of minute, 0..59, or 60 on a date the leap-second table names
	 * 	\param	timeID			the standard the values are given in
	 * 	\param	calID			the calendar the values are given in
	 *
	 * 	An invalid date leaves the object at the J2000.0 epoch and reports the reason; construction
	 * 	cannot fail, so use the matching set() overload when the outcome matters.
	 */
    hcDate(long int yr, uint mon, uint dayOfMonth, uint hours, uint minutes, uint seconds,
            hcTimeStandard timeID = HC_TT, hcCalendarID calID = HC_GREGORIAN);

	/*!	\brief a date from a day of year rather than a month and day
	 * 	\param	yr				the year
	 * 	\param	dayOfYear		day of year, 0 for 1 January
	 * 	\param	hours			hour of day, 0..23
	 * 	\param	minutes			minute of hour, 0..59
	 * 	\param	seconds			second of minute
	 * 	\param	timeID			the standard the values are given in
	 * 	\param	calID			the calendar the values are given in
	 */
    hcDate(long int yr, uint dayOfYear, uint hours, uint minutes, uint seconds,
			hcTimeStandard timeID = HC_TT, hcCalendarID calID = HC_GREGORIAN);

	/*!	\brief a date from a fractional year, as used by some instrument data files
	 * 	\param	fractionalYear	e.g. 2010.5 for the middle of 2010; the fraction is of that year's length
	 * 	\param	timeID			the standard the value is given in
	 * 	\param	calID			the calendar the value is given in
	 */
    explicit hcDate(double fractionalYear, hcTimeStandard timeID = HC_TT,
    		hcCalendarID calID = HC_GREGORIAN);

	/*!	\brief a date parsed from a timestamp
	 * 	\param	timestamp		either of the two forms setFromTimeStamp() accepts, read as UTC
	 */
    explicit hcDate(const std::string &timestamp);

	/*!	\brief moves the instant forward
	 * 	\param	timeDiff		nanoseconds to add
	 * 	\return this date, advanced, still displayed in the same standard
	 */
    hcDate &operator+=(int128 timeDiff);

	/*!	\brief moves the instant backward
	 * 	\param	timeDiff		nanoseconds to subtract
	 * 	\return this date, moved back, still displayed in the same standard
	 */
    hcDate &operator-=(int128 timeDiff);

	/*!	\brief the time between two instants
	 * 	\param	other			the date to measure from
	 * 	\return nanoseconds from other to this, negative if other comes later
	 */
    [[nodiscard]] int128 operator-(const hcDate &other) const;

	/*!	\brief equality of instants
	 * 	\param	other			the date to compare with
	 * 	\return true if both denote the same instant, whatever standard each displays it in
	 */
    [[nodiscard]] bool operator==(const hcDate &other) const noexcept;

	/*!	\brief orders two instants, and supplies <, <=, > and >=
	 * 	\param	other			the date to compare with
	 * 	\return how this instant sits relative to other on the time line
	 */
    [[nodiscard]] std::strong_ordering operator<=>(const hcDate &other) const noexcept;

    void setFromSystemTime();
    	/*!< \brief sets this date to the current instant and displays it in UTC					*/

	/*!	\brief parses a timestamp into this date
	 * 	\param	timestamp		"YYYY-MM-DDThh:mm:ss" or "YYYY-MM-DDThhmmssZ", read as UTC
	 * 	\return true if a timestamp was found and was a valid date
	 *
	 * 	The pattern is searched for, not anchored, so a stamp embedded in a longer string is
	 * 	accepted — which is what the file-name parsers in src/ rely on.
	 */
    bool setFromTimeStamp(const std::string &timestamp);

	/*!	\brief sets this date from a day of year
	 * 	\param	yr				the year
	 * 	\param	dayOfYear		day of year, 0 for 1 January
	 * 	\param	hours			hour of day, 0..23
	 * 	\param	minutes			minute of hour, 0..59
	 * 	\param	seconds			second of minute
	 * 	\param	timeID			the standard the values are given in
	 * 	\param	calID			the calendar the values are given in
	 * 	\return true if the values denote a real instant; on false the date is reset to J2000.0
	 */
    bool set(long int yr, uint dayOfYear, uint hours, uint minutes, uint seconds,
             hcTimeStandard timeID = HC_TT, hcCalendarID calID = HC_GREGORIAN);

	/*!	\brief sets this date from calendar values
	 * 	\param	yr				the year
	 * 	\param	mon				the month, 0 for January
	 * 	\param	dayOfMonth		the day of the month, 0 for the 1st
	 * 	\param	hours			hour of day, 0..23
	 * 	\param	minutes			minute of hour, 0..59
	 * 	\param	seconds			second of minute, 0..59, or 60 on a date the leap-second table names
	 * 	\param	timeID			the standard the values are given in
	 * 	\param	calID			the calendar the values are given in
	 * 	\return true if the values denote a real instant; on false the date is reset to J2000.0
	 */
    bool set(long int yr, uint mon, uint dayOfMonth, uint hours, uint minutes, uint seconds,
             hcTimeStandard timeID = HC_TT, hcCalendarID calID = HC_GREGORIAN);

	/*!	\brief sets the part of the instant below the second
	 * 	\param	millisecond		milliseconds of the second, 0..999
	 * 	\param	microsecond		microseconds of the millisecond, 0..999
	 * 	\param	nanosecond		nanoseconds of the microsecond, 0..999
	 * 	\return true if all three are in range; a rejected call changes nothing
	 *
	 * 	The date must already be set: this replaces the sub-second part of it and recomputes.
	 */
    bool setSubSecond(uint millisecond, uint microsecond, uint nanosecond);

	/*!	\brief sets this date from an absolute TT count
	 * 	\param	ttSinceJ2000	nanoseconds of Terrestrial Time since J2000.0, as #absoluteTime holds
	 */
    void setFromTT(int128 ttSinceJ2000);

	/*!	\brief sets this date from a Julian Date
	 * 	\param	julianDay		whole Julian Day number
	 * 	\param	frac			fraction of that day
	 * 	\warning The Julian Date is treated as Terrestrial Time here, though it is defined on UT.
	 * 			 The two differ by about a minute today; see getTTfromJD().
	 */
    void setFromJD(long int julianDay, double frac);

	/*!	\brief sets this date from Unix time
	 * 	\param	unixTime		**nanoseconds** since 1970-01-01T00:00:00 UTC, not seconds
	 */
    void setFromUnix(int128 unixTime);

	/*!	\brief sets this date to the instant of a Carrington time
	 * 	\param	crTime			360 * rotation number + degrees travelled into that rotation
	 */
    void setFromCarringtonTime(const double &crTime);

	/*!	\brief the Julian Date of this instant, computed from its UTC calendar values
	 * 	\return the whole day and the fraction of it
	 */
    [[nodiscard]] hcJulianDate getJulianDate() const;

	/*!	\brief the Julian Date less 2400000.5, so that the day rolls over at midnight rather than noon
	 * 	\return the whole modified day and the fraction of it
	 */
    [[nodiscard]] hcJulianDate getModifiedJulianDate() const;

	/*!	\brief Unix time of this instant
	 * 	\return **nanoseconds** since 1970-01-01T00:00:00 UTC, leap seconds removed again
	 */
    [[nodiscard]] int128 getUnixTime() const;

	/*!	\brief heliographic longitude of the sub-Earth point in the Carrington system
	 * 	\return degrees in [0, 360), decreasing as the Sun rotates under the Earth
	 *
	 * 	Anchored at 349.03 degrees at 1995-01-01T00:00 UT and advanced by the synodic rotation
	 * 	period with the periodic correction from http://umtof.umd.edu/pm/crn/CARRTIME.HTML.
	 */
    [[nodiscard]] double getCarringtonLongitude() const;

	/*!	\brief a continuous measure of Carrington rotation
	 * 	\return 360 * getCarringtonRotationNum() + the degrees travelled into that rotation
	 *
	 * 	getDateFromCarringtonTime() is the inverse.
	 */
    [[nodiscard]] double getCarringtonTime() const;

	/*!	\brief the time of day, for printing
	 * 	\return "hh:mm:ss" in UTC
	 */
    [[nodiscard]] std::string getTOD() const;

	/*!	\brief the Carrington rotation this instant falls in
	 * 	\return the rotation number, counting as the observational record does
	 */
    [[nodiscard]] uint getCarringtonRotationNum() const;

	/*!	\brief start of the Carrington rotation this instant falls in
	 * 	\return the instant at which that rotation began
	 */
    [[nodiscard]] hcDate getCarringtonRotStartDate() const;

	/*!	\brief end of the Carrington rotation this instant falls in
	 * 	\return the instant at which that rotation ends
	 */
    [[nodiscard]] hcDate getCarringtonRotEndDate() const;

	/*!	\brief recomputes #doy from #year, #month and #dom
	 * 	\return the day of year just computed
	 */
    uint computeDOY();

	/*!	\brief displays this instant in another time standard
	 * 	\param	target			the standard to switch the view to
	 *
	 * 	The instant does not move; only the calendar fields and #timeStandard change.
	 */
    void convert2(hcTimeStandard target);

	/*!	\brief how many leap seconds the table has inserted before this instant
	 * 	\return the count, 27 for any date after 2017-01-01
	 */
    [[nodiscard]] uint numLSsinceBeginning() const;

	/*!	\brief whether this instant falls inside an inserted leap second
	 * 	\return true during the one second that UTC labels 23:59:60
	 */
    [[nodiscard]] bool isLeapSec() const;

	/*!	\brief the day of the week of this instant
	 * 	\return 0 for Monday through 6 for Sunday, in UTC
	 */
    [[nodiscard]] uint getWeekDay() const;

	/*!	\brief a compact timestamp, the form setFromTimeStamp() reads back
	 * 	\return "YYYY-MM-DDThhmmssZ" in UTC
	 */
    [[nodiscard]] std::string toString() const;

	/*!	\brief a timestamp in the form the SPICE toolkit expects
	 * 	\return "YYYY-MM-DDThh:mm:ss" in UTC
	 */
    [[nodiscard]] std::string toSpiceString() const;

	/*!	\brief writes this instant to a stream
	 * 	\param	stream			the stream to write to
	 * 	\return whether the stream is still good afterwards
	 *
	 * 	24 bytes in the host's own byte order: 16 for #absoluteTime, then 4 each for the time
	 * 	standard and the calendar. Not portable between machines of different endianness.
	 */
    [[nodiscard]] bool exportBinary(std::ostream &stream) const;

	/*!	\brief reads back what exportBinary() wrote
	 * 	\param	stream			the stream to read from
	 * 	\return whether the stream is still good afterwards
	 */
    [[nodiscard]] bool importBinary(std::istream &stream);

    void dump() const;
    	/*!< \brief writes every field of this date to stdout, for debugging						*/

private:

    void reset();
    	/*!< \brief returns the date to the J2000.0 epoch — the error path of set() and setFromXxx()	*/

    [[nodiscard]] long double carringtonLongitudeRaw() const;
    	/*!< \brief the Carrington longitude fit before wrapping: falls by 360 per rotation			*/

    bool validateLeapSecond();
    	/*!< \brief rejects a second of 60 on a date the leap-second table does not name				*/

    void computeInternalTT();
    	/*!< \brief recomputes #absoluteTime, #equTTtime and #timeSinceJ2000 from the calendar fields	*/

    void setFromInternalTT();
    	/*!< \brief recomputes the calendar fields from #equTTtime									*/

};

/*!	\brief a date moved forward
 * 	\param	lhs				the date to start from
 * 	\param	timeDiff		nanoseconds to add
 * 	\return the advanced date
 */
hcDate operator+(hcDate lhs, int128 timeDiff);

/*!	\brief a date moved backward
 * 	\param	lhs				the date to start from
 * 	\param	timeDiff		nanoseconds to subtract
 * 	\return the earlier date
 */
hcDate operator-(hcDate lhs, int128 timeDiff);

/*!	\brief Terrestrial Time at the start of a Julian Day
 * 	\param	jd				whole Julian Day number
 * 	\return nanoseconds of TT since J2000.0
 * 	\warning The Julian Date is defined on UT, not TT, and this conversion ignores the difference —
 * 			 about 69 s today. It is well below the precision the mapping code needs, but a caller
 * 			 mixing this with getJulianDate(), which does convert to UTC first, is out by that much.
 */
int128 getTTfromJD(long int jd);

/*!	\brief the Julian Day containing a TT instant
 * 	\param	tttime			nanoseconds of TT since J2000.0
 * 	\return the whole Julian Day number
 * 	\warning Same UT-versus-TT caveat as getTTfromJD().
 */
long int getJDfromTT(int128 tttime);

/*!	\brief Julian Date from calendar values
 * 	\param	year			the year, negative before the common era
 * 	\param	month			the month, 0 for January
 * 	\param	dom				the day of the month, 0 for the 1st
 * 	\param	hour			hour of day
 * 	\param	minute			minute of hour
 * 	\param	second			second of minute
 * 	\param	calendarID		which calendar the values are given in
 * 	\param	jd				receives the whole Julian Day number
 * 	\param	frac			receives the fraction of that day
 * 	\return false if the calendar is not one this code knows
 */
bool getJDfromDate(long int year, uint month, uint dom, uint hour, uint minute, uint second, hcCalendarID calendarID,
		long &jd, long double &frac);

/*!	\brief the instant a Carrington time denotes
 * 	\param	crTime			360 * rotation number + degrees travelled into that rotation
 * 	\return the instant, found by iterating the longitude fit to a fixed point
 *
 * 	The iteration is capped; an input that does not converge yields the last estimate and an error.
 */
hcDate getDateFromCarringtonTime(const double &crTime);

/*!	\brief start of a Carrington rotation
 * 	\param	crNum			the rotation number
 * 	\return the instant at which it began
 */
hcDate getCarringtonRotationStartDate(uint crNum);

/*!	\brief end of a Carrington rotation
 * 	\param	crNum			the rotation number
 * 	\return the instant at which it ends
 */
hcDate getCarringtonRotationEndDate(uint crNum);


#endif // HCTIME_H
