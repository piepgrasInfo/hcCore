// Characterization tests for engine/hcConstants — the physical and numerical
// constants every other unit reads.
//
// Since pass C the constants are `inline constexpr`, so nearly everything this file
// pins is now checked by the compiler: a static_assert that fails is a build error
// rather than a test failure. That is also the property which let
// src/cuda_laplaceSolver.cu drop its private copy of PI — a namespace-scope
// `const double` cannot be read from CUDA device code, a `constexpr` one can — so the
// type assertions below are the contract, not decoration.
//
// The runtime TESTs cover the relations that hold only approximately. The vector constants,
// once here, are engine/math/hcVecConstants.h's, tested in tests/test_hcVecConstants.cpp.

#include <gtest/gtest.h>

#include <numbers>
#include <type_traits>

#include "engine/hcConstants.h"

//____every constant is a constant expression of the expected type____________________

static_assert(std::is_same_v<decltype(r_sol),                        const double>);
static_assert(std::is_same_v<decltype(PI),                           const double>);
static_assert(std::is_same_v<decltype(AU),                           const double>);
static_assert(std::is_same_v<decltype(solarSiderealRotSpeed),        const double>);
static_assert(std::is_same_v<decltype(deg2rad),                      const double>);
static_assert(std::is_same_v<decltype(rad2deg),                      const double>);
static_assert(std::is_same_v<decltype(eclipObliquity),               const double>);
static_assert(std::is_same_v<decltype(solarEquatorialRotPeriodDays), const double>);
static_assert(std::is_same_v<decltype(carringtonSiderealPeriodDays), const double>);
static_assert(std::is_same_v<decltype(carringtonSynodicPeriodDays),  const double>);
static_assert(std::is_same_v<decltype(overlayNumTheta),              const uint>);
static_assert(std::is_same_v<decltype(overlayNumPhi),                const uint>);

// secondsPerDay is an int on purpose: engine/hcTools.cpp:369-382 divides unsigned
// second counters by it and needs the truncation, while engine/hcOrbit.cpp:89 and
// engine/hcTime.cpp:718 use it in double arithmetic. Turning it into a double would
// silently convert the first group to floating-point division.
static_assert(std::is_same_v<decltype(secondsPerDay), const int>);

//____values__________________________________________________________________________

static_assert(r_sol == 6.955E8,        "solar radius in metres, as used by the whole project");
static_assert(AU    == 149597870700.0, "astronomical unit in metres, IAU 2012 definition");
static_assert(PI    == std::numbers::pi_v<double>,
              "the 67-digit literal PI replaced in pass C was already bit-identical to std::numbers::pi");

static_assert(solarSiderealRotSpeed == 14.713 * PI / 180.0,      "14.713 degrees per day, held in radians per day");
static_assert(eclipObliquity        == 84381.448 / 3600 * PI / 180, "84381.448 arcseconds at J2000 (Laskar 1986)");
static_assert(overlayNumTheta == 100 && overlayNumPhi == 200,    "default magnetic mapping image resolution");

// The angular conversions round-trip exactly in IEEE double — measured, not assumed.
static_assert(deg2rad * 180.0   == PI);
static_assert(rad2deg * PI      == 180.0);
static_assert(deg2rad * rad2deg == 1.0);

//____constants declared here for literals other units still spell out________________

static_assert(secondsPerDay                == 86400);     // 41 sites in 12 files
static_assert(solarEquatorialRotPeriodDays == 24.47);     // engine/hcTools.cpp:457
static_assert(carringtonSiderealPeriodDays == 25.38);     // src/carRotInfo.cpp:402
static_assert(carringtonSynodicPeriodDays  == 27.2753);   // engine/testEnv.cpp:140

//____relations that hold only approximately__________________________________________

TEST(hcConstants, AstronomicalUnitIsAbout215SolarRadii)
{
	EXPECT_GT(AU / r_sol, 214.0);
	EXPECT_LT(AU / r_sol, 216.0);
}

TEST(hcConstants, EclipticObliquityIsTheJ2000Value)
{
	EXPECT_NEAR(eclipObliquity * rad2deg, 23.4393, 1e-4);
}

TEST(hcConstants, EquatorialRotationPeriodIsTheReciprocalOfTheRotationSpeed)
{
	// solarEquatorialRotPeriodDays is 24.47, the rounded form of the exact 24.4681574 d
	// that 14.713 degrees per day implies. hcTools.cpp:457 uses the rounded literal.
	EXPECT_NEAR(2.0 * PI / solarSiderealRotSpeed, solarEquatorialRotPeriodDays, 0.01);
}

TEST(hcConstants, CarringtonSynodicPeriodFollowsFromTheSiderealOne)
{
	// 1/synodic = 1/sidereal - 1/year. The Earth travels along its orbit in the same
	// sense as the Sun rotates, so one rotation takes longer to complete as seen from
	// Earth than as seen from the stars.
	constexpr double julianYearDays = 365.25;
	const double     synodic        = 1.0 / (1.0 / carringtonSiderealPeriodDays - 1.0 / julianYearDays);

	EXPECT_GT(carringtonSynodicPeriodDays, carringtonSiderealPeriodDays);
	EXPECT_NEAR(synodic, carringtonSynodicPeriodDays, 1e-3);
}

//------------------------------------------------------------------------------------------------------------
// the drawing's constants (once engine/negotiator's, set by initGlobals())

TEST(hcConstants, TheDrawingScaleIsOneAndAHalfSolarRadii)
{
	EXPECT_FLOAT_EQ(drawScale, static_cast<float>(1 / (1.5 * r_sol)));
	EXPECT_FLOAT_EQ(drawScale * static_cast<float>(1.5 * r_sol), 1.0f);
}
