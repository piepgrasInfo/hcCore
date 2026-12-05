// hcFloat, the floating point type of engine/hcTools.h's percentiles and of toStr(), has a default: a translation
// unit that defines none gets double. hcCore's own builds define it (CORE_DEFINES in hcCore.mk, the CMake target), so
// this file takes the definition away before it includes the headers, and stands for a project that passes nothing.
// Before the default the four headers below did not compile there: "'hcFloat' does not name a type".

#undef hcFloat

#include <gtest/gtest.h>

#include <type_traits>

#include "engine/hcCSP.h"
#include "engine/hcSet.h"
#include "engine/hcTools.h"
#include "engine/math/hcGraph.h"

TEST(hcFloatDefault, IsDouble)
{
	EXPECT_TRUE((std::is_same_v<hcFloat, double>));
	EXPECT_TRUE((std::is_same_v<decltype(percentiles{}.perc50()), double>))	<< "as hcCore's own sources are built";
}
