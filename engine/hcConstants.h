#ifndef HCCONSTANTS_H
#define HCCONSTANTS_H

#include <numbers>

using uint = unsigned int;	/*!< \brief the project's spelling of unsigned int, as engine/hcTools.h's					*/

/*!	\file
 * 	\brief physical, astronomical and numerical constants shared by the whole project
 *
 * 	Values are SI unless the constant says otherwise: lengths in metres, times in seconds,
 * 	angles in radians. The few quantities whose natural unit is the day say so in their name.
 *
 * 	The constants are \c constexpr rather than \c const so that CUDA device code can read
 * 	them as well. A namespace-scope \c const \c double is a host variable and cannot be used
 * 	inside a \c __global__ or \c __device__ function, which is why src/cuda_laplaceSolver.cu
 * 	used to carry a second, less precise PI of its own; the value of a \c constexpr one can
 * 	be used there as long as it is not odr-used.
 */

//____naturals____________________________________________________________________________

/*!	\brief solar radius (m)
 *
 * 	Every cached PFSS solution, every grid and every magnetic mapping this project has
 * 	produced was computed with 6.955e8 m, and the value is kept for compatibility with that
 * 	data. The IAU 2015 nominal solar radius is 6.957e8 m; adopting it would move every
 * 	mapping result by roughly 0.03 % and is a scientific decision, not a refactoring one.
 */
inline constexpr double r_sol						= 6.955E8;

inline constexpr double PI							= std::numbers::pi_v<double>;	/*!< \brief ratio of a circle's circumference to its diameter										*/
inline constexpr float drawScale					= static_cast<float>(1 / (1.5 * r_sol));	/*!< \brief the scale the solar system is drawn at: 1.5 solar radii to one unit	*/
inline constexpr double AU							= 149597870700;					/*!< \brief astronomical unit (m), exact by the IAU 2012 definition									*/

/*!	\brief sidereal angular velocity of the solar equator (rad/day)
 *
 * 	14.713 degrees per day — the equatorial term of the Snodgrass differential rotation law
 * 	whose full form is solarDiffRotSpeed() in engine/hcTools.cpp. The matching rotation
 * 	period is 2*PI/solarSiderealRotSpeed = 24.4681 days; code that wants the period instead
 * 	of the rate uses the rounded solarEquatorialRotPeriodDays below.
 */
inline constexpr double solarSiderealRotSpeed		= 14.713 * PI/180;

inline constexpr double deg2rad           			= PI / 180;						/*!< \brief degrees to radians																		*/
inline constexpr double rad2deg               		= 180 / PI;						/*!< \brief radians to degrees																		*/
inline constexpr double eclipObliquityArcsec		= 84381.448;					/*!< \brief obliquity of the ecliptic at J2000 (arcseconds), after J. Laskar (1986); eclipticObliquityOfDate()'s constant term	*/
inline constexpr double eclipObliquity				= eclipObliquityArcsec / 3600 * PI / 180;	/*!< \brief obliquity of the ecliptic at J2000 (rad): the Earth's axial tilt, and every turn between the ecliptic and the Earth's equator	*/

//____durations___________________________________________________________________________

/*!	\brief seconds in a day
 *
 * 	Deliberately an \c int. engine/hcTools.cpp:369-382 divides unsigned second counters by
 * 	it and relies on integer division, while hcOrbit and engine/hcTime.cpp:718 use it in double
 * 	arithmetic; an \c int serves both, whereas a \c double would silently turn the first group
 * 	into floating-point division.
 *
 * 	\todo The literal 86400 is still spelled out 41 times in 12 files (engine/hcTime.cpp,
 * 	hcTools.cpp, hcTrajectory.{h,cpp}, testEnv.cpp, hcTimetable.cpp,
 * 	src/carRotInfo.cpp, flares.cpp, instrument.{h,cpp}, XuBorovskyCompare.cpp). Each is
 * 	replaced when its own unit is refactored, under that unit's tests.
 */
inline constexpr int    secondsPerDay					= 86400;

/*!	\brief rotation period of the solar equator (days)
 *
 * 	24.47 days, the rounded reciprocal of solarSiderealRotSpeed (exactly 24.4681 days). Used
 * 	for backmapping through the heliosphere at a constant rotation speed.
 *
 * 	\todo Still written as a literal at engine/hcTools.cpp:457.
 */
inline constexpr double solarEquatorialRotPeriodDays	= 24.47;

/*!	\brief Carrington sidereal rotation period (days)
 *
 * 	25.38 days, the rotation rate Carrington chose for the heliographic coordinate system;
 * 	it is the length of a Carrington rotation as seen from the stars, not from Earth.
 *
 * 	\todo Still written as a literal at src/carRotInfo.cpp:402.
 */
inline constexpr double carringtonSiderealPeriodDays	= 25.38;

/*!	\brief Carrington synodic rotation period (days)
 *
 * 	27.2753 days, the same rotation seen from the orbiting Earth. This is the period that
 * 	separates consecutive Carrington rotation numbers in the observational record.
 *
 * 	\todo Still written as a literal at engine/testEnv.cpp:140.
 */
inline constexpr double carringtonSynodicPeriodDays		= 27.2753;

//____the Sun's equator and rotation, against the ecliptic and the Earth's equator____________

/*!	\brief inclination of the solar equator to the ecliptic (rad): 7.25°, Carrington's	*/
inline constexpr double solarEquatorInclination		= 7.25 * deg2rad;

/*!	\brief ecliptic longitude of the solar equator's ascending node at J2000 (rad)
 *
 * 	75.76°, after Fränz & Harper (2002); it moves with the equinox by solarEquatorNodeRate. Hapgood (1992) writes the
 * 	same node as 73.6667° + 0.013958° per year from 1900, the same to 0.001°.
 */
inline constexpr double solarEquatorNodeJ2000		= 75.76 * deg2rad;

inline constexpr double solarEquatorNodeRate		= 1.397 * deg2rad;	/*!< \brief the node's motion (rad per Julian century), see solarEquatorNodeJ2000	*/

inline constexpr double sunPoleRightAscension		= 286.13 * deg2rad;	/*!< \brief right ascension of the Sun's north pole, J2000 (rad): 286.13°, the IAU's		*/
inline constexpr double sunPoleDeclination			= 63.87 * deg2rad;	/*!< \brief declination of the Sun's north pole, J2000 (rad): 63.87°, the IAU's			*/

/*!	\brief the Sun's rotation angle W at J2000 (rad), counted from its equator's node on the Earth's equator
 *
 * 	84.1°, after the Explanatory Supplement (1992); the IAU's 2015 elements give 84.176°.
 */
inline constexpr double sunRotationAtJ2000			= 84.1 * deg2rad;

/*!	\brief the Sun's rotation rate (rad per day): 14.1844°, the IAU's
 *
 * 	The rate of Carrington's 25.38 days, rounded: W, which counts from J2000, uses it, while the Carrington longitudes,
 * 	which count from carringtonEpochJD in 1853, keep carringtonSiderealPeriodDays exactly.
 */
inline constexpr double sunRotationRate				= 14.1844 * deg2rad;

inline constexpr double carringtonEpochJD			= 2398220.0;		/*!< \brief Carrington's epoch (Julian date), 1853-11-09 12:00: the prime meridian's origin	*/

//____output grid_________________________________________________________________________

/*!	\brief default number of grid points in theta for magnetic mapping images
 *
 * 	Not a natural constant. This and overlayNumPhi are the default resolution of the
 * 	magnetic mapping output images, read at src/helioMagfield.cpp:284 and
 * 	src/interpMagField.cpp:638,639,677,1629,1630.
 *
 * 	\todo Belongs to the magnetic mapping unit rather than to a header of physical
 * 	constants; moved there when that unit is refactored.
 */
inline constexpr uint overlayNumTheta				= 100;

inline constexpr uint overlayNumPhi					= 200;	/*!< \brief default number of grid points in phi for magnetic mapping images, see overlayNumTheta	*/

#endif
