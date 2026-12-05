#ifndef HCTOOLS_H
#define HCTOOLS_H

#include <array>
#include <iostream>
#include <string>

#include "engine/hcSink.h"

class hcDate;					/*!< \brief only computationTimeEstimate() names it, and only by reference	*/

/*!	\brief how much status output to print; the Makefile sets it with -DVERBOSITY_LEVEL	*/
#ifndef VERBOSITY_LEVEL
#define VERBOSITY_LEVEL 0
#endif

/*!	\brief the floating point type of the percentiles and of toStr(): double, unless the build defines it otherwise
 * 		   (-DhcFloat=...) - then for hcCore's own sources and for everything built against them alike			*/
#ifndef hcFloat
#define hcFloat double
#endif

/*!	\brief reports a status message to the current sink when its level is within VERBOSITY_LEVEL; with no sink
 * 		   installed that is stdout, as it always was (engine/hcSink.h)									*/
#define PRINTMSG(level, msg) \
    do { \
        if ((level) <= VERBOSITY_LEVEL) { \
        	hcSink::current().message((level), genStreamMessage(__FILE__, __LINE__, msg)); \
        } \
    } while (0)

/*!	\brief reports an error message to the current sink, always; with no sink installed that is stderr		*/
#define PRINTERR(msg) \
    do { \
       	hcSink::current().error(genStreamMessage(__FILE__, __LINE__, msg)); \
    } while (0)

using uint = unsigned int;	/*!< \brief the project's spelling of unsigned int						*/

/*!	\file
 * 	\brief the project's small shared utilities: logging, string splitting, paths, colour, percentiles
 *
 * 	A grab-bag by history rather than by design. What is in here: the PRINTMSG and PRINTERR macros
 * 	every other unit reports through, the tab-separated-table parsers the data readers are built on,
 * 	thin wrappers over std::filesystem, the colour packing the shaders and images use, and
 * 	percentileDataStruct.
 *
 * 	It is nearly a leaf header: the only project header it needs is engine/hcSink.h, itself a leaf, which
 * 	the macros report through; hcDate appears only as a forward declaration because
 * 	computationTimeEstimate() takes it by reference. That matters
 * 	because thirty files include this one — it used to drag engine/hcTime.h and
 * 	engine/math/hcVec.h in behind it, for the sake of the solar physics that now lives in
 * 	src/solarRotation.h, and the angle wrapping that now lives in engine/math/hcMath.h.
 *
 * 	\todo The remaining split by theme — logging, strings, paths, colour, statistics — is worth
 * 	doing, but incrementally, as each unit that uses a theme is refactored. See
 * 	refactor/NOTES.md; the measurable part of the split is done.
 */

/*!	\brief the nineteen percentiles of a sample, from the minimum to the maximum
 *
 * 	A value type holding one value per level in #levels: 0 is the smallest sample, 100 the largest,
 * 	50 the median. Build one with fromSortedSamples() from a sorted array, or from nineteen decimal
 * 	strings when reading a table. The values are read through the named accessors — perc50() —
 * 	which keeps a misspelled percentile a compile error rather than a silent index mistake.
 */
class percentileDataStruct
{
public:

	static constexpr uint numLevels = 19;
		/*!< \brief how many percentile levels are held														*/

	static constexpr std::array<uint, numLevels> levels =
			{0, 1, 2, 5, 10, 20, 25, 30, 40, 50, 60, 70, 75, 80, 90, 95, 98, 99, 100};
		/*!< \brief the levels, in the order the values are stored											*/

	percentileDataStruct() = default;
		/*!< \brief every percentile zero																	*/

	/*!	\brief parses one decimal number per level, in the order of #levels
	 *
	 * 	A field that is not a number is reported and left at zero; it used to become zero silently.
	 *
 * 	\param	p00   the 0th percentile
 * 	\param	p01   the 1st percentile
 * 	\param	p02   the 2nd percentile
 * 	\param	p05   the 5th percentile
 * 	\param	p10   the 10th percentile
 * 	\param	p20   the 20th percentile
 * 	\param	p25   the 25th percentile
 * 	\param	p30   the 30th percentile
 * 	\param	p40   the 40th percentile
 * 	\param	p50   the 50th percentile
 * 	\param	p60   the 60th percentile
 * 	\param	p70   the 70th percentile
 * 	\param	p75   the 75th percentile
 * 	\param	p80   the 80th percentile
 * 	\param	p90   the 90th percentile
 * 	\param	p95   the 95th percentile
 * 	\param	p98   the 98th percentile
 * 	\param	p99   the 99th percentile
 * 	\param	p100  the 100th percentile
	 */
	percentileDataStruct(	const std::string &p00, const std::string &p01, const std::string &p02, const std::string &p05,
    						const std::string &p10, const std::string &p20, const std::string &p25, const std::string &p30,
    						const std::string &p40, const std::string &p50, const std::string &p60, const std::string &p70,
    						const std::string &p75, const std::string &p80, const std::string &p90, const std::string &p95,
    						const std::string &p98, const std::string &p99, const std::string &p100);

	/*!	\brief the percentiles of an already sorted sample
	 * 	\param	sorted			the samples, ascending
	 * 	\param	count			how many there are; zero yields all-zero percentiles
	 * 	\return the percentiles of that sample
	 */
	[[nodiscard]] static percentileDataStruct fromSortedSamples(const hcFloat *sorted, uint count);

	[[nodiscard]] hcFloat perc00()   const { return values[ 0]; }	/*!< \brief the 0th percentile \return the value at level 0	*/
	[[nodiscard]] hcFloat perc01()   const { return values[ 1]; }	/*!< \brief the 1st percentile \return the value at level 1	*/
	[[nodiscard]] hcFloat perc02()   const { return values[ 2]; }	/*!< \brief the 2nd percentile \return the value at level 2	*/
	[[nodiscard]] hcFloat perc05()   const { return values[ 3]; }	/*!< \brief the 5th percentile \return the value at level 5	*/
	[[nodiscard]] hcFloat perc10()   const { return values[ 4]; }	/*!< \brief the 10th percentile \return the value at level 10	*/
	[[nodiscard]] hcFloat perc20()   const { return values[ 5]; }	/*!< \brief the 20th percentile \return the value at level 20	*/
	[[nodiscard]] hcFloat perc25()   const { return values[ 6]; }	/*!< \brief the 25th percentile \return the value at level 25	*/
	[[nodiscard]] hcFloat perc30()   const { return values[ 7]; }	/*!< \brief the 30th percentile \return the value at level 30	*/
	[[nodiscard]] hcFloat perc40()   const { return values[ 8]; }	/*!< \brief the 40th percentile \return the value at level 40	*/
	[[nodiscard]] hcFloat perc50()   const { return values[ 9]; }	/*!< \brief the 50th percentile \return the value at level 50	*/
	[[nodiscard]] hcFloat perc60()   const { return values[10]; }	/*!< \brief the 60th percentile \return the value at level 60	*/
	[[nodiscard]] hcFloat perc70()   const { return values[11]; }	/*!< \brief the 70th percentile \return the value at level 70	*/
	[[nodiscard]] hcFloat perc75()   const { return values[12]; }	/*!< \brief the 75th percentile \return the value at level 75	*/
	[[nodiscard]] hcFloat perc80()   const { return values[13]; }	/*!< \brief the 80th percentile \return the value at level 80	*/
	[[nodiscard]] hcFloat perc90()   const { return values[14]; }	/*!< \brief the 90th percentile \return the value at level 90	*/
	[[nodiscard]] hcFloat perc95()   const { return values[15]; }	/*!< \brief the 95th percentile \return the value at level 95	*/
	[[nodiscard]] hcFloat perc98()   const { return values[16]; }	/*!< \brief the 98th percentile \return the value at level 98	*/
	[[nodiscard]] hcFloat perc99()   const { return values[17]; }	/*!< \brief the 99th percentile \return the value at level 99	*/
	[[nodiscard]] hcFloat perc100()  const { return values[18]; }	/*!< \brief the 100th percentile \return the value at level 100	*/

	/*!	\brief the value at one level
	 * 	\param	index			position in #levels, 0..18
	 * 	\return the value stored there
	 */
	[[nodiscard]] hcFloat operator[](uint index) const { return values[index]; }

	/*!	\brief adds level by level, for averaging a set of samples
	 * 	\param	other			the percentiles to add
	 */
	void operator+=(const percentileDataStruct &other);

	/*!	\brief divides level by level, for averaging a set of samples
	 * 	\param	factor			the divisor
	 */
	void operator/=(hcFloat factor);

	/*!	\brief every level as a fixed-point column, in the order of #levels
	 * 	\return one line of nineteen eight-character columns
	 */
	[[nodiscard]] std::string toString() const;

	void dump() const;
		/*!< \brief writes every level to stdout, for debugging											*/

private:

	std::array<hcFloat, numLevels> values{};
		/*!< \brief one value per entry of #levels															*/
};
using percentiles = percentileDataStruct;	/*!< \brief shorthand for percentileDataStruct		*/

/*!	\brief builds a log line: a UTC time of day, the source location and the message
 * 	\param	file			__FILE__ at the call site
 * 	\param	line			__LINE__ at the call site
 * 	\param	message			what to say
 * 	\return the finished line, newline included
 */
[[nodiscard]] std::string genStreamMessage(const std::string &file, const int &line, const std::string &message);

/*!	\brief a floating point number as a stream would write it
 * 	\param	num				the number
 * 	\return its default stream representation
 */
[[nodiscard]] std::string toStr(hcFloat num);

/*!	\brief packs four colour channels into the one uint the shaders read
 * 	\param	red				red channel, 0..255
 * 	\param	green			green channel, 0..255
 * 	\param	blue			blue channel, 0..255
 * 	\param	alpha			alpha channel, 0..255
 * 	\return the packed colour, red in the least significant byte
 */
[[nodiscard]] uint char2RGBA8(unsigned char red, unsigned char green, unsigned char blue, unsigned char alpha);

/*!	\brief reports an integer as eight hexadecimal digits and a newline, as a level-0 message to the current
 * 		   sink — stdout unless a sink is installed
 * 	\param	in				the number to print
 */
void printHexCodedInt(uint in);

/*!	\brief unpacks what char2RGBA8() packed
 * 	\param	color			the packed colour
 * 	\param	red				receives the red channel
 * 	\param	green			receives the green channel
 * 	\param	blue			receives the blue channel
 * 	\param	alpha			receives the alpha channel
 */
void RGBA82char(uint color, unsigned char &red, unsigned char &green, unsigned char &blue, unsigned char &alpha);

/*!	\brief creates every directory on the way to a file, but not the file itself
 * 	\param	filename		the path of the file that is going to be written
 * 	\return whether the directories exist afterwards
 */
bool createFolderStructureTo(const std::string &filename);

/*!	\brief one field of a separated line, where a run of separators counts as one
 * 	\param	input			the line
 * 	\param	divider			every character that separates fields
 * 	\param	numEntry		which field, counting from 0
 * 	\return the field, or "\n" when numEntry is past the last one
 */
[[nodiscard]] std::string strParser(const std::string &input, const std::string &divider, uint numEntry);

/*!	\brief one field of a separated line, where every separator separates
 * 	\param	input			the line
 * 	\param	divider			every character that separates fields
 * 	\param	numEntry		which field, counting from 0
 * 	\return the field, " " when it is empty, "" when numEntry is past the last one
 */
[[nodiscard]] std::string strParser_singleDiv(const std::string &input, const std::string &divider, uint numEntry);

/*!	\brief how many fields a separated line has, on strParser()'s reading of it
 * 	\param	input			the line
 * 	\param	divider			every character that separates fields
 * 	\return the number of fields; 0 for an empty line or an empty divider
 */
[[nodiscard]] uint numTabEntries(const std::string &input, const std::string &divider);

/*!	\brief rescales a value from one interval to another, e.g. 0..255 to -128..127
 * 	\param	oldMinValue		lower bound of the interval oldPos is in
 * 	\param	oldMaxValue		upper bound of that interval
 * 	\param	newMinValue		lower bound of the interval to map into
 * 	\param	newMaxValue		upper bound of that interval
 * 	\param	oldPos			the value to rescale
 * 	\return the rescaled value; the bounds are not enforced, so it may fall outside
 */
[[nodiscard]] float posTransform(float oldMinValue, float oldMaxValue, float newMinValue, float newMaxValue, float oldPos);

/*!	\brief whether anything exists at this path, file or directory alike
 * 	\param	filename		the path to test
 * 	\return whether it exists
 */
[[nodiscard]] bool doesFileExist(const std::string &filename);

/*!	\brief whether this path is a directory
 * 	\param	dirname			the path to test
 * 	\return whether it exists *and* is a directory; a plain file gives false
 */
[[nodiscard]] bool directoryExists(const std::string &dirname);

/*!	\brief creates a directory and every missing parent of it
 * 	\param	dirname			the directory to create
 * 	\return whether it exists afterwards; on failure the reason is reported
 *
 * 	Deliberately not [[nodiscard]]: three call sites write
 * 	`if(!directoryExists(d)) createDir(d);` and do not check. That they ignore a failure is a
 * 	finding of its own (refactor/BUGS.md), not something to paper over with an attribute.
 */
bool createDir(const std::string &dirname);

/*!	\brief whether a file exists, saying who wanted it if it does not
 * 	\param	filename		the file to look for
 * 	\param	funcName		who is asking, for the message; an empty string reports nothing
 * 	\return whether the file exists
 */
bool checkFileEx(const std::string &filename, const std::string &funcName);

/*!	\brief prints how far a long computation has got and how long it has left
 * 	\param	numberOfComputations	how many there are in total
 * 	\param	numberComputationsDone	how many are finished
 * 	\param	startTime		when the computation started
 */
void computationTimeEstimate(uint numberOfComputations, uint numberComputationsDone, const hcDate &startTime);

/*!	\brief whether bit k of i is set
 * 	\param	i	the number
 * 	\param	k	the bit, 0 the lowest
 * 	\return	false, reported, for a bit beyond 31
 */
[[nodiscard]] bool isBitSet(uint i, uint k);

// byte order, kept on request and called nowhere (negotiator, round one)

/*!	\brief swaps a 32-bit number's byte order
 * 	\param	in	the number
 * 	\return	its bytes reversed
 */
[[nodiscard]] uint changeEndian(uint in);

/*!	\brief four bytes as a 32-bit number, in the byte order asked for
 * 	\param	array	the bytes
 * 	\param	cond	non-zero: big-endian (getInt(unsigned char *)), zero: little-endian (getIntLE())
 * 	\return	the number
 */
[[nodiscard]] uint getInt(unsigned char *array, uint cond);

/*!	\brief four bytes as a little-endian 32-bit number
 * 	\param	array	the bytes, the lowest first
 * 	\return	the number
 */
[[nodiscard]] uint getIntLE(unsigned char *array);

/*!	\brief four bytes as a big-endian 32-bit number
 * 	\param	array	the bytes, the highest first
 * 	\return	the number
 */
[[nodiscard]] uint getInt(unsigned char *array);

#endif
