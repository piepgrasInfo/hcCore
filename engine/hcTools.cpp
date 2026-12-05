#include "engine/hcTools.h"
#include "engine/hcTime.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "engine/hcConstants.h"

using namespace std;

string toStr(hcFloat num)
{
	stringstream ss;
	ss << num;
	return ss.str();
}

string genStreamMessage(const string &file, const int &line, const string &message)
{
	const hcDate now = hcDate::now();
	const string pre = now.getTOD() + "|" + file + ":" + to_string(line);
	stringstream ss;
	ss << left; ss << setfill(' ') << setw(41);
	ss << pre << "| " << message << "\n";
	return ss.str();
}

//____percentileDataStruct____________________________________________________________________

namespace {

/*!	\brief parses one decimal field of a percentile table
 * 	\param	text			the field, which may be padded with spaces
 * 	\param	level			the percentile level, for the error message
 * 	\param	out				receives the value, or 0 if the field is not a number
 * 	\return whether the whole field was a number
 *
 * 	The old code called strtof and threw the end pointer away, so "abc" became 0 with nothing said.
 */
bool parsePercentileField(const std::string &text, uint level, hcFloat &out)
{
	const char *first	= text.data();
	const char *last	= text.data() + text.size();

	while(first < last && isspace(static_cast<unsigned char>(*first)))			++first;
	while(last > first && isspace(static_cast<unsigned char>(*(last - 1))))		--last;

	double value = 0.0;
	const std::from_chars_result parsed = std::from_chars(first, last, value);

	if(first == last || parsed.ec != std::errc{} || parsed.ptr != last)
	{
		PRINTERR("percentile " + std::to_string(level) + ": '" + text + "' is not a number");
		out = 0.0;
		return false;
	}

	out = static_cast<hcFloat>(value);
	return true;
}

}	// namespace

percentileDataStruct::percentileDataStruct(	const std::string &p00, const std::string &p01, const std::string &p02, const std::string &p05,
						const std::string &p10, const std::string &p20, const std::string &p25, const std::string &p30,
						const std::string &p40, const std::string &p50, const std::string &p60, const std::string &p70,
						const std::string &p75, const std::string &p80, const std::string &p90, const std::string &p95,
						const std::string &p98, const std::string &p99, const std::string &p100)
{
	const std::array<const std::string *, numLevels> fields = {
			&p00, &p01, &p02, &p05, &p10, &p20, &p25,
			&p30, &p40, &p50, &p60, &p70, &p75, &p80,
			&p90, &p95, &p98, &p99, &p100};

	for(uint i=0; i<numLevels; ++i)
		parsePercentileField(*fields[i], levels[i], values[i]);
}

percentileDataStruct percentileDataStruct::fromSortedSamples(const hcFloat *sorted, uint count)
{
	percentileDataStruct retval;

	if(count == 0)
		return retval;

	for(uint i=0; i<numLevels; ++i)
	{
		// the top level is the last sample: count * 1.0 would index one past the end
		const uint index	= levels[i] == 100 ? count - 1 : static_cast<uint>(count * (levels[i] / 100.0));
		retval.values[i]	= sorted[index];
	}

	return retval;
}

void percentileDataStruct::operator+=(const percentileDataStruct &other)
{
	for(uint i=0; i<numLevels; ++i)
		values[i] += other.values[i];
}

void percentileDataStruct::operator/=(hcFloat factor)
{
	for(uint i=0; i<numLevels; ++i)
		values[i] /= factor;
}

std::string percentileDataStruct::toString() const
{
	std::stringstream retval;
	retval.precision(4);
	retval << std::fixed << std::setfill(' ');

	for(uint i=0; i<numLevels; ++i)
		retval << (i == 0 ? "" : " ") << std::setw(8) << values[i];

	return retval.str();
}

void percentileDataStruct::dump() const
{
	// the old dump printed twelve of the nineteen levels, and labelled perc99 as "Percentile 100"
	for(uint i=0; i<numLevels; ++i)
		printf("Percentile %3u: %E\n", levels[i], values[i]);
}


uint char2RGBA8(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha)
{
    // unsigned throughout: alpha * 0x01000000 was computed in int and overflowed for every alpha from 128 on
    return static_cast<uint>(red) | static_cast<uint>(green) << 8 | static_cast<uint>(blue) << 16
         | static_cast<uint>(alpha) << 24;
}

void printHexCodedInt(uint in)
{
    // through the sink rather than printf, so a library caller cannot write to stdout behind its program's back
    std::array<char, 10> text{};
    std::snprintf(text.data(), text.size(), "%08x\n", in);
    hcSink::current().message(0, text.data());
}

void RGBA82char(uint color, unsigned char &red, unsigned char &green, unsigned char &blue, unsigned char &alpha)
{
    red   =  color & 0x000000FF;
    green = (color & 0x0000FF00) >> 8;
    blue  = (color & 0x00FF0000) >> 16;
    alpha = (color & 0xFF000000) >> 24;
}

float posTransform(float oldMinValue, float oldMaxValue, float newMinValue, float newMaxValue, float oldPos)
{
    const float scalefactor = (newMaxValue - newMinValue) / (oldMaxValue - oldMinValue);
    return(scalefactor * (oldPos - oldMinValue) + newMinValue);
}

bool doesFileExist(const string &filename)
{
	std::error_code ec;
	return std::filesystem::exists(filename, ec);
}

bool directoryExists(const string &dirname)
{
	std::error_code ec;
	return std::filesystem::is_directory(dirname, ec);
}

bool createDir(const string &dirname)
{
	std::error_code ec;
	std::filesystem::create_directories(dirname, ec);		// false and no error when it already exists

	if(ec)
	{
		PRINTERR("cannot create directory '" + dirname + "': " + ec.message());
		return false;
	}

	return true;
}

bool checkFileEx(const string &filename, const string &funcName)
{
	if (funcName.length() != 0)
		if(!doesFileExist(filename))
			PRINTMSG(0, "File '" + filename + "' does not exist (requested by " + funcName + ")");

    return doesFileExist(filename);
}

bool createFolderStructureTo(const string &filename)
{
	const std::filesystem::path parent = std::filesystem::path(filename).parent_path();

	if(parent.empty())
	{
		PRINTMSG(1, "no folder structure needed for '" + filename + "'");
		return true;
	}

	return createDir(parent.string());
}

/*	Both tokenisers used to copy the divider characters into `char *div = new char(numDiv)` —
 * 	parentheses, not brackets, so one char initialised to the value numDiv — and then write numDiv
 * 	of them into it, overrunning the heap for any divider longer than one character and leaking the
 * 	allocation on every call. std::string::find_first_of needs no buffer at all.
 */
string strParser(const string &input, const string &divider, uint numEntry)
{
	if(divider.empty())
	{
		PRINTERR("divider string is empty");
		return "";
	}

	if(input.empty())
	{
		PRINTERR("input string is empty");
		return "";
	}

	const size_t len	= input.length();
	size_t pos			= 0;
	size_t posi			= 0;
	uint count			= 0;

	while(pos < len)
	{
		pos = input.find_first_of(divider, posi);
		if(pos == string::npos)	pos = len;

		const string retval = input.substr(posi, pos - posi);

		while(pos < len && divider.find(input[pos]) != string::npos)	// a run of dividers is one separator
			++pos;
		posi = pos;

		if(count == numEntry)	return retval;
		++count;
	}

	return "\n";											// the sentinel for "past the last entry"
}

string strParser_singleDiv(const string &input, const string &divider, uint numEntry)
{
	if(divider.empty())
	{
		PRINTERR("divider string is empty");
		return "";
	}

	if(input.empty())
	{
		PRINTERR("input string is empty");
		return "";
	}

	const size_t len	= input.length();
	size_t pos			= 0;
	size_t posi			= 0;
	uint count			= 0;

	while(pos < len)
	{
		pos = input.find_first_of(divider, posi);
		if(pos == string::npos)	pos = len;

		const string retval = posi == pos ? " " : input.substr(posi, pos - posi);	// every divider separates
		++pos;
		posi = pos;

		if(count == numEntry)	return retval;
		++count;
	}

	// a divider in last position means one more, blank, field
	const bool endsWithDivider = divider.find(input[len - 1]) != string::npos;
	return endsWithDivider && count == numEntry ? " " : "";
}

uint numTabEntries(const string &input, const string &divider)
{
	if(input.empty() || divider.empty())
		return 0;				// strParser() answers "" for these, never the "\n" the loop waits for

	uint i=0;
	while(true)
	{
		//if(strParser(input, divider, i).length() == 0)
		if(strParser(input, divider, i) == "\n")
			return i;
		++i;
	}
}

namespace {

/*!	\brief a number of seconds split into days, hours, minutes and seconds						*/
struct splitDuration
{
	uint days		= 0;	/*!< \brief whole days											*/
	uint hours		= 0;	/*!< \brief hours of the day, 0..23								*/
	uint minutes	= 0;	/*!< \brief minutes of the hour, 0..59							*/
	uint seconds	= 0;	/*!< \brief seconds of the minute, 0..59						*/
};

/*!	\brief splits a number of seconds into days, hours, minutes and seconds
 * 	\param	totalSeconds	the duration
 *
 * 	computationTimeEstimate() spelled this out three times over the literals 86400, 3600 and 60.
 */
splitDuration splitSeconds(uint totalSeconds)
{
	constexpr uint secondsPerHour	= 3600;
	constexpr uint secondsPerMinute	= 60;

	splitDuration retval;
	uint rest		= totalSeconds;

	retval.days		= rest / secondsPerDay;		rest -= retval.days    * secondsPerDay;
	retval.hours	= rest / secondsPerHour;	rest -= retval.hours   * secondsPerHour;
	retval.minutes	= rest / secondsPerMinute;	rest -= retval.minutes * secondsPerMinute;
	retval.seconds	= rest;

	return retval;
}

}	// namespace

void computationTimeEstimate(uint numberOfComputations, uint numberComputationsDone, const hcDate &startTime)
{
	hcDate nowTime;
	nowTime.setFromSystemTime();

	const uint secondsWorked 	= (nowTime-startTime)/hcDate::facSec;
	const hcFloat secsPerSol 	= secondsWorked/(hcFloat)numberComputationsDone;
	const uint secondsLeft	= secsPerSol * (numberOfComputations-numberComputationsDone);
	const uint secondsTotal	= secondsWorked+secondsLeft;

	const splitDuration elapsed	= splitSeconds(secondsWorked);
	const splitDuration left	= splitSeconds(secondsLeft);
	const splitDuration total	= splitSeconds(secondsTotal);

	stringstream ss;
	ss << right << setw(35) << setfill('-') << "\n";
	ss << setw(4) << setfill(' ') << numberComputationsDone << " / " << numberOfComputations << " solutions computed\n";
	ss << "Time elapsed:      " << setw(2) << setfill('0') << elapsed.days << "d" << setw(2) << elapsed.hours << "h" << setw(2) << elapsed.minutes << "m" << setw(2) << elapsed.seconds << "s\n";
	ss << "Est. time left:    " << setw(2) <<                left.days    << "d" << setw(2) << left.hours    << "h" << setw(2) << left.minutes    << "m" << setw(2) << left.seconds    << "s\n";
	ss << "Est. overall time: " << setw(2) <<                total.days   << "d" << setw(2) << total.hours   << "h" << setw(2) << total.minutes   << "m" << setw(2) << total.seconds   << "s\n";
	ss << setw(35) << setfill('-') << "\n";

	PRINTMSG(0, ss.str());
}

/*! \brief determines, if the bit k is set in number i
 *
 *  \retval 1 bit k is set
 *  \retval 0 bit k is not set
 */
bool isBitSet(uint i, uint k)
{
    if(k > 31)
    {
        PRINTERR("bit " + std::to_string(k) + " does not exist in a 32-bit unsigned int");
        return false;
    }

    return (i & (1u << k)) != 0;
}

// byte order: kept on request, called nowhere (negotiator, round one)
uint changeEndian(uint in)
{
    uint temp =  (in & 0xFF000000)>>24;
    temp += 0x00000100 * (in & 0x00FF0000)>>16;
    temp += 0x00010000 * (in & 0x0000FF00)>>8;
    temp += 0x01000000 * (in & 0x000000FF);
    return temp;
}

uint getInt(unsigned char *array, uint cond)
{
    if (cond)	return(getInt(array));
    else        return(getIntLE(array));
}

// this produces Little-Endian integers from four consecutive char elements
uint getIntLE(unsigned char *array)
{
    uint temp = array[0];
    temp += 0x00000100u * array[1];
    temp += 0x00010000u * array[2];
    temp += 0x01000000u * array[3];				// unsigned: 0x01000000 * 0x80 overflows an int
    //printf("-------------------------------DEBUG:\n");
    //printf("%x %x %x %x\nreturn:%x---------------------------------------\n",array[0], array[1], array[2], array[3], temp);
    return(temp);
}

// this produces Big-Endian integers from four consecutive char elements
uint getInt(unsigned char *array)
{
    uint temp = array[3];
    temp += 0x00000100u * array[2];
    temp += 0x00010000u * array[1];
    temp += 0x01000000u * array[0];
    return(temp);
}
