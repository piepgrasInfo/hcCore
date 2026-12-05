// Tests for engine/hcSet — the slot container the scene graph, the graph code and
// the Delaunay code are built on. They pin the slot semantics: stable indices, the
// lowest free slot reused, growth that keeps contents, and a container that is
// never left without a free slot.
//
// They began as characterization tests against the code as it stood. The four bugs
// they pinned — the out-of-bounds free-slot scan, the overwrite after
// appendElementAtPos took the last slot, hcDualSet::removeElement calling itself,
// and hcDualSet never growing its parallel array — are fixed, and nothing here is
// skipped any more.

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <type_traits>
#include <utility>

#include "engine/hcSet.h"

// hcSet stores addresses: the elements must outlive the set.
struct Ints { std::array<int, 16> v{}; Ints() { for (int i = 0; i < 16; ++i) v[i] = i * 10; } };

TEST(hcSet, DefaultConstructedHasFourFreeSlots)
{
	hcSet<int> s;
	EXPECT_EQ(s.numMaxSlots, 4u);
	EXPECT_EQ(s.numOccupiedSlots, 0u);
	EXPECT_EQ(s.numFreeSlots, 4u);
	EXPECT_FALSE(s.isSlotOccupied(0));
}

TEST(hcSet, AppendReturnsConsecutiveSlotIndices)
{
	Ints d;
	hcSet<int> s(4);
	EXPECT_EQ(s.appendElement(d.v[0]), 0);
	EXPECT_EQ(s.appendElement(d.v[1]), 1);
	EXPECT_EQ(s.appendElement(d.v[2]), 2);
	EXPECT_EQ(s.numOccupiedSlots, 3u);
	EXPECT_EQ(s.lastOccSlot, 2u);
	EXPECT_EQ(s[1], 10);
	EXPECT_EQ(&s[1], &d.v[1]);                       // by address, not by value
	EXPECT_TRUE(s.hasElement(d.v[2]));
	EXPECT_FALSE(s.hasElement(d.v[3]));
	EXPECT_EQ(s.findElement(d.v[2]), 2);
	EXPECT_EQ(s.findElement(d.v[3]), -1);
}

TEST(hcSet, RemoveLeavesAHoleAndKeepsOtherIndices)
{
	Ints d;
	hcSet<int> s(4);
	s.appendElement(d.v[0]); s.appendElement(d.v[1]); s.appendElement(d.v[2]);
	EXPECT_EQ(s.removeElement(d.v[1]), 1);
	EXPECT_FALSE(s.isSlotOccupied(1));
	EXPECT_TRUE(s.isSlotOccupied(0));
	EXPECT_TRUE(s.isSlotOccupied(2));
	EXPECT_EQ(s[2], 20);
	EXPECT_EQ(s.numOccupiedSlots, 2u);
	EXPECT_EQ(s.removeElement(d.v[1]), -1);          // not there any more
	EXPECT_EQ(s.numOccupiedSlots, 2u);
}

TEST(hcSet, AppendAfterRemoveReusesTheLowestFreeSlot)
{
	Ints d;
	hcSet<int> s(4);
	s.appendElement(d.v[0]); s.appendElement(d.v[1]); s.appendElement(d.v[2]);
	s.removeElement(d.v[0]);
	EXPECT_EQ(s.appendElement(d.v[3]), 0);
	EXPECT_EQ(s[0], 30);
}

TEST(hcSet, RemovingTheLastOccupiedSlotMovesLastOccSlotDown)
{
	Ints d;
	hcSet<int> s(4);
	s.appendElement(d.v[0]); s.appendElement(d.v[1]); s.appendElement(d.v[2]);
	s.removeElement(d.v[2]);
	EXPECT_EQ(s.lastOccSlot, 1u);
	s.removeElement(d.v[1]);
	EXPECT_EQ(s.lastOccSlot, 0u);
}

TEST(hcSet, GrowsWhenFullAndKeepsContents)
{
	Ints d;
	hcSet<int> s(2);
	s.appendElement(d.v[0]);
	s.appendElement(d.v[1]);                          // fills the last slot → expands to 4
	EXPECT_EQ(s.numMaxSlots, 4u);
	EXPECT_EQ(s.appendElement(d.v[2]), 2);
	EXPECT_EQ(s[0], 0); EXPECT_EQ(s[1], 10); EXPECT_EQ(s[2], 20);
	for (int i = 3; i < 12; ++i)
		s.appendElement(d.v[i]);
	EXPECT_EQ(s.numOccupiedSlots, 12u);
	for (int i = 0; i < 12; ++i)
		EXPECT_EQ(s[i], i * 10) << "slot " << i;
}

TEST(hcSet, IndexOnFreeOrOutOfRangeSlotThrows)
{
	Ints d;
	hcSet<int> s(4);
	s.appendElement(d.v[0]);
	EXPECT_THROW(s[1], std::out_of_range);
	EXPECT_THROW(s[99], std::out_of_range);
	EXPECT_FALSE(s.isSlotOccupied(99));               // reports false (and prints) instead of throwing
}

TEST(hcSet, AppendAtPosition)
{
	Ints d;
	hcSet<int> s(4);
	EXPECT_TRUE(s.appendElementAtPos(d.v[0], 2));
	EXPECT_TRUE(s.isSlotOccupied(2));
	EXPECT_EQ(s.lastOccSlot, 2u);
	EXPECT_FALSE(s.appendElementAtPos(d.v[1], 2));    // occupied
	EXPECT_FALSE(s.appendElementAtPos(d.v[1], 4));    // out of range
	EXPECT_EQ(s.appendElement(d.v[1]), 0);            // lowest free slot is still 0
}

TEST(hcSet, AppendAfterFillingTheLastSlotByPosition)
{
	// appendElement used to write to firstFreeSlot before checking capacity, and
	// appendElementAtPos left firstFreeSlot on an occupied slot once it took the last free one,
	// so this overwrote the element in that slot.
	Ints d;
	hcSet<int> s(2);
	s.appendElementAtPos(d.v[0], 0);
	s.appendElementAtPos(d.v[1], 1);
	s.appendElement(d.v[2]);
	EXPECT_TRUE(s.hasElement(d.v[0]));
	EXPECT_TRUE(s.hasElement(d.v[1]));
	EXPECT_TRUE(s.hasElement(d.v[2]));
	EXPECT_EQ(s.numOccupiedSlots, 3u);
}

TEST(hcSet, CopyIsShallowSharesTheElements)
{
	Ints d;
	hcSet<int> s(4);
	s.appendElement(d.v[0]); s.appendElement(d.v[1]);
	hcSet<int> c(s);
	EXPECT_EQ(c.numOccupiedSlots, 2u);
	EXPECT_EQ(&c[0], &s[0]);                          // non-owning: same addresses
	hcSet<int> a;
	a = s;
	EXPECT_EQ(a.numMaxSlots, s.numMaxSlots);
	EXPECT_EQ(&a[1], &d.v[1]);
	a = a;                                            // self-assignment guarded
	EXPECT_EQ(a.numOccupiedSlots, 2u);
}

TEST(hcSet, ClearResetsEverything)
{
	Ints d;
	hcSet<int> s(4);
	s.appendElement(d.v[0]);
	s.clear();
	EXPECT_EQ(s.numMaxSlots, 0u);
	EXPECT_EQ(s.numOccupiedSlots, 0u);
	EXPECT_TRUE(s.elements.empty());          // the slot array is a std::vector now
}

TEST(hcSet, IterationIdiomOfTheSceneGraph)
{
	Ints d;
	hcSet<int> s(8);
	s.appendElement(d.v[0]); s.appendElement(d.v[1]); s.appendElement(d.v[2]);
	s.removeElement(d.v[1]);
	int sum = 0, visited = 0;
	for (uint i = 0; i <= s.lastOccSlot; ++i)
		if (s.isSlotOccupied(i)) { sum += s[i]; ++visited; }
	EXPECT_EQ(visited, 2);
	EXPECT_EQ(sum, 0 + 20);
}

// ---- hcSetStorage: owning ----------------------------------------------------

TEST(hcSetStorage, OwnsAndDestroysItsElements)
{
	hcSetStorage<std::string> s(2);
	EXPECT_EQ(s.appendElement(*new std::string("one")), 0);
	EXPECT_EQ(s.appendElement(*new std::string("two")), 1);
	EXPECT_EQ(s[1], "two");
	std::string &one = s[0];
	EXPECT_EQ(s.removeElement(one), 0);               // deletes "one"
	EXPECT_FALSE(s.isSlotOccupied(0));
	EXPECT_EQ(s.numOccupiedSlots, 1u);
	// the destructor releases "two" — LeakSanitizer verifies under SANITIZE=1
}

TEST(hcSetStorage, CopyIsDeep)
{
	hcSetStorage<std::string> s(2);
	s.appendElement(*new std::string("one"));
	hcSetStorage<std::string> c(s);
	EXPECT_EQ(c[0], "one");
	EXPECT_NE(&c[0], &s[0]);
	c[0] = "changed";
	EXPECT_EQ(s[0], "one");
	hcSetStorage<std::string> a(1);
	a = s;
	EXPECT_EQ(a[0], "one");
	EXPECT_NE(&a[0], &s[0]);
}

TEST(hcSetStorage, ExtractHandsOwnershipBack)
{
	hcSetStorage<std::string> s(2);
	std::string *p = new std::string("mine");
	s.appendElement(*p);
	EXPECT_TRUE(s.extractElement(*p));
	EXPECT_EQ(s.numOccupiedSlots, 0u);
	EXPECT_EQ(*p, "mine");
	delete p;                                         // ours again
	std::string stranger = "never added";
	EXPECT_FALSE(s.extractElement(stranger));
}

// ---- moving --------------------------------------------------------------------

TEST(hcSet, AMovedFromSetIsEmpty)
{
	// the defaulted moves took the slot arrays but copied the counters: the moved-from set said it had slots,
	// and its next append wrote into an array that had gone
	Ints d;
	hcSet<int> from(2);
	from.appendElement(d.v[0]);
	hcSet<int> to(std::move(from));
	ASSERT_EQ(to.numOccupiedSlots, 1u);
	EXPECT_EQ(&to[0], &d.v[0]);
	ASSERT_EQ(from.numMaxSlots, 0u)                   << "left empty, as documented";
	EXPECT_EQ(from.numOccupiedSlots, 0u);
	EXPECT_TRUE(from.elements.empty());
	EXPECT_EQ(from.appendElement(d.v[1]), 0);         // usable again
	EXPECT_EQ(from[0], 10);

	hcSet<int> assigned(8);
	assigned = std::move(to);
	EXPECT_EQ(assigned.numMaxSlots, 2u);
	EXPECT_EQ(&assigned[0], &d.v[0]);
	ASSERT_EQ(to.numMaxSlots, 0u);
	EXPECT_EQ(to.numOccupiedSlots, 0u);
}

TEST(hcSetStorage, AMovedFromStorageIsEmpty)
{
	// its destructor walked the slots its counters still claimed, in an array that had moved away
	hcSetStorage<std::string> from(2);
	from.appendElement(*new std::string("one"));
	hcSetStorage<std::string> to(std::move(from));
	ASSERT_EQ(to.numOccupiedSlots, 1u);
	EXPECT_EQ(to[0], "one");
	EXPECT_EQ(from.numMaxSlots, 0u);
	EXPECT_EQ(from.numOccupiedSlots, 0u);
	from.appendElement(*new std::string("two"));      // usable again, and owning what it is given
	EXPECT_EQ(from[0], "two");
}

TEST(hcSetStorage, MoveAssignmentDestroysWhatTheSetHeld)
{
	hcSetStorage<std::string> to(2), from(2);
	// what the target held is destroyed by the move - LeakSanitizer verifies that, under make check-asan
	to.appendElement(*new std::string("old"));
	from.appendElement(*new std::string("new"));
	to = std::move(from);
	ASSERT_EQ(to.numOccupiedSlots, 1u);
	EXPECT_EQ(to[0], "new");
	EXPECT_EQ(from.numMaxSlots, 0u);
	EXPECT_EQ(from.numOccupiedSlots, 0u);
}

TEST(hcDualSet, AMovedFromSetIsEmpty)
{
	Ints d;
	std::string name = "zero";
	hcDualSet<int, std::string> from(4);
	from.appendElement(d.v[0], name);
	hcDualSet<int, std::string> to(std::move(from));
	EXPECT_EQ(to.getOtherObject(d.v[0]), &name);
	EXPECT_EQ(from.numMaxSlots, 0u);
	EXPECT_EQ(from.getOtherObject(d.v[0]), nullptr);
}

TEST(hcDualSet, ASetMovedOntoItselfKeepsItsPairs)
{
	// hcSet's move assignment leaves a set that is moved onto itself as it is. The defaulted one of hcDualSet then
	// went on to move the partners onto themselves: the set kept its slots and had no partners for them
	Ints d;
	std::string zero = "zero", one = "one";
	hcDualSet<int, std::string> set(2);
	set.appendElement(d.v[0], zero);
	hcDualSet<int, std::string> &same = set;
	set = std::move(same);
	ASSERT_EQ(set.numMaxSlots, 2u);
	ASSERT_EQ(set.otherElements.size(), 2u)           << "was 0: two slots and no partners";
	EXPECT_EQ(set.getOtherObject(d.v[0]), &zero);
	EXPECT_EQ(set.appendElement(d.v[1], one), 1);
	EXPECT_EQ(set.getOtherObject(d.v[1]), &one);
}

// ---- hcDualSet -----------------------------------------------------------------

TEST(hcDualSet, EmptySetConstructsAndDestroys)
{
	hcDualSet<int, std::string> ds(4);
	EXPECT_EQ(ds.numMaxSlots, 4u);
	int stranger = 1;
	EXPECT_EQ(ds.getOtherObject(stranger), nullptr);
}

TEST(hcDualSet, AppendAndLookUpTheOtherObject)
{
	// hcDualSet::removeElement used to call itself, and hcSet::clear() reaches it through the
	// virtual call for every occupied slot — so destroying a non-empty one overflowed the stack.
	Ints d;
	std::array<std::string, 4> names{"zero", "ten", "twenty", "thirty"};
	hcDualSet<int, std::string> ds(4);
	EXPECT_EQ(ds.appendElement(d.v[0], names[0]), 0);
	EXPECT_EQ(ds.appendElement(d.v[1], names[1]), 1);
	EXPECT_EQ(ds.getOtherObject(d.v[1]), &names[1]);
	EXPECT_EQ(ds.getOtherObject(d.v[3]), nullptr);
}

TEST(hcDualSet, RemoveElement)
{
	Ints d;
	std::string name = "zero";
	hcDualSet<int, std::string> ds(4);
	ds.appendElement(d.v[0], name);
	EXPECT_EQ(ds.removeElement(d.v[0]), 0);
	EXPECT_EQ(ds.getOtherObject(d.v[0]), nullptr);
}

// ---- type properties as they are today ----------------------------------------

static_assert(std::is_copy_constructible_v<hcSet<int>>);
static_assert(!std::is_convertible_v<uint, hcSet<int>>, "the capacity constructor is explicit");
static_assert(std::is_constructible_v<hcSet<int>, uint>,  "...but still constructible from a capacity");
static_assert(std::is_nothrow_move_constructible_v<hcSet<int>>, "the vectors move");
static_assert(std::is_nothrow_move_assignable_v<hcSet<int>>);
static_assert(std::has_virtual_destructor_v<hcSet<int>>,  "hcSetStorage and hcDualSet derive from it");

// the owning variant cannot be trivially copied: its copy has to run T's copy constructor
static_assert(std::is_copy_constructible_v<hcSetStorage<std::string>>);
static_assert(std::is_copy_assignable_v<hcSetStorage<std::string>>);
static_assert(std::is_nothrow_move_constructible_v<hcSetStorage<std::string>>);
static_assert(!std::is_convertible_v<uint, hcSetStorage<std::string>>, "the capacity constructor is explicit");
static_assert(std::is_base_of_v<hcSet<std::string>, hcSetStorage<std::string>>);

static_assert(std::is_base_of_v<hcSet<int>, hcDualSet<int, std::string>>);
static_assert(std::is_nothrow_move_constructible_v<hcDualSet<int, std::string>>);
static_assert(!std::is_convertible_v<uint, hcDualSet<int, std::string>>, "the capacity constructor is explicit");

TEST(hcDualSet, GrowsBothSidesTogether)
{
	// hcDualSet never overrode expand(), so once the base grew, appendElement wrote otherElements
	// past the end of its array
	Ints d;
	std::array<std::string, 16> names;
	for (int i = 0; i < 16; ++i) names[i] = "n" + std::to_string(i);

	hcDualSet<int, std::string> ds(2);
	for (int i = 0; i < 12; ++i)
		EXPECT_EQ(ds.appendElement(d.v[i], names[i]), i);

	EXPECT_EQ(ds.otherElements.size(), ds.numMaxSlots);
	for (int i = 0; i < 12; ++i)
		EXPECT_EQ(ds.getOtherObject(d.v[i]), &names[i]) << "pair " << i;
}

TEST(hcDualSet, ClearOfANonEmptySetIsSilent)
{
	// this is the crash engine/skeleton.cpp:29 could reach: hcTransformationNode::clear() calls
	// animationMap.clear() on a set filled at skeleton.cpp:373
	Ints d;
	std::string name = "zero";
	hcDualSet<int, std::string> ds(4);
	ds.appendElement(d.v[0], name);
	ds.clear();
	EXPECT_EQ(ds.numOccupiedSlots, 0u);
	EXPECT_EQ(ds.numMaxSlots, 0u);
}

TEST(hcSet, FullSetIsNeverLeftWithoutAFreeSlot)
{
	// the invariant appendElement relies on: firstFreeSlot always points at a usable slot
	Ints d;
	hcSet<int> s(1);
	for (int i = 0; i < 16; ++i)
	{
		s.appendElement(d.v[i]);
		EXPECT_LT(s.firstFreeSlot, s.numMaxSlots) << "after " << (i + 1) << " appends";
		EXPECT_GT(s.numFreeSlots, 0u);
	}
	EXPECT_EQ(s.numOccupiedSlots, 16u);
	for (int i = 0; i < 16; ++i)
		EXPECT_EQ(s[i], i * 10) << "slot " << i;
}
