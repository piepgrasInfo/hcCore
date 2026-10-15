// Tests for engine/hcSortedList — the ordered pointer list of the item, crafting
// and comparison code. Pins insertion order, removal, ownership and the sort
// contract, including agreement with std::multiset over 300 random inserts.
//
// They began as characterization tests against the code as it stood. The three bugs
// they pinned — a copy that came out empty, a non-member removal that dropped the
// last element, and an operator[] that called exit(1) — are fixed, and nothing here
// is skipped any more.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <random>
#include <set>
#include <type_traits>
#include <vector>

#include "engine/hcSortedList.h"

struct Ints { std::array<int, 64> v{}; };

TEST(hcSortedList, InsertKeepsAscendingOrderAndReturnsThePosition)
{
	Ints d;
	d.v = {5, 1, 3, 4, 2};
	hcSortedList<int> l(4);
	EXPECT_EQ(l.insertElement(d.v[0]), 0u);           // 5
	EXPECT_EQ(l.insertElement(d.v[1]), 0u);           // 1 5
	EXPECT_EQ(l.insertElement(d.v[2]), 1u);           // 1 3 5
	EXPECT_EQ(l.insertElement(d.v[3]), 2u);           // 1 3 4 5
	EXPECT_EQ(l.insertElement(d.v[4]), 1u);           // 1 2 3 4 5 (grew past 4 slots)
	EXPECT_EQ(l.numElements, 5u);
	for (uint i = 0; i < 5; ++i)
		EXPECT_EQ(l[i], int(i + 1)) << "position " << i;
	EXPECT_EQ(&l[0], &d.v[1]);                        // stores the address
}

TEST(hcSortedList, MatchesMultisetOrderForRandomInserts)
{
	std::mt19937 rng(12345);
	std::uniform_int_distribution<int> dist(-50, 50);
	std::vector<int> storage(300);                    // fixed addresses
	for (int &x : storage) x = dist(rng);
	hcSortedList<int> l(8);
	std::multiset<int> ref;
	for (int &x : storage) { l.insertElement(x); ref.insert(x); }
	ASSERT_EQ(l.numElements, ref.size());
	uint i = 0;
	for (int r : ref)
		EXPECT_EQ(l[i++], r);
	// remove every third stored element (by identity) and compare again
	for (size_t k = 0; k < storage.size(); k += 3)
	{
		EXPECT_GE(l.removeElement(storage[k]), 0);
		ref.erase(ref.find(storage[k]));
	}
	ASSERT_EQ(l.numElements, ref.size());
	i = 0;
	for (int r : ref)
		EXPECT_EQ(l[i++], r);
}

TEST(hcSortedList, FindAndRemoveByIdentity)
{
	Ints d;
	d.v = {2, 2, 2};
	hcSortedList<int> l;
	l.insertElement(d.v[0]); l.insertElement(d.v[1]); l.insertElement(d.v[2]);
	EXPECT_EQ(l.numElements, 3u);
	EXPECT_TRUE(l.hasElement(d.v[1]));
	// where it was, found before it is removed: the two arguments of one EXPECT_EQ are evaluated in an unspecified
	// order, and Clang removed first
	const int at = l.findElement(d.v[1]);
	EXPECT_EQ(l.removeElement(d.v[1]), at);
	EXPECT_FALSE(l.hasElement(d.v[1]));
	EXPECT_EQ(l.numElements, 2u);
	int stranger = 2;
	EXPECT_EQ(l.removeElement(stranger), -1);         // equal value, different object: not found
	EXPECT_EQ(l.numElements, 2u);
}

TEST(hcSortedList, SortRestoresOrderAfterElementsChangedValue)
{
	Ints d;
	d.v = {1, 2, 3};
	hcSortedList<int> l;
	l.insertElement(d.v[0]); l.insertElement(d.v[1]); l.insertElement(d.v[2]);
	d.v[0] = 10;                                       // now out of order
	EXPECT_TRUE(l.sort());
	EXPECT_EQ(l[0], 2); EXPECT_EQ(l[1], 3); EXPECT_EQ(l[2], 10);
	EXPECT_FALSE(l.sort());                            // already sorted
}

TEST(hcSortedList, CopyPreservesTheElements)
{
	// operator= looped to numElements straight after init() had zeroed it, so a copy came out
	// empty. The copy and assignment are the compiler's now, which copies the count too.
	Ints d;
	d.v = {3, 1, 2};
	hcSortedList<int> l;
	l.insertElement(d.v[0]); l.insertElement(d.v[1]); l.insertElement(d.v[2]);
	hcSortedList<int> c(l);
	EXPECT_EQ(c.numElements, 3u);
	EXPECT_EQ(&c[0], &d.v[1]);
	hcSortedList<int> a;
	a = l;
	EXPECT_EQ(a.numElements, 3u);
}

TEST(hcSortedList, IndexPastTheEndThrows)
{
	// it used to print to stdout and call exit(1) — a container ending the process — with
	// unreachable `new T()` code after it. It throws like hcSet's operator[] now.
	Ints d;
	d.v = {1};
	hcSortedList<int> l;
	l.insertElement(d.v[0]);
	EXPECT_NO_THROW(l[0]);
	EXPECT_THROW(l[1], std::out_of_range);
	EXPECT_THROW(l[5], std::out_of_range);

	const hcSortedList<int> empty;
	EXPECT_THROW(empty[0], std::out_of_range);
}

TEST(hcSortedList, ClearEmptiesAndFrees)
{
	Ints d;
	d.v = {1, 2};
	hcSortedList<int> l;
	l.insertElement(d.v[0]); l.insertElement(d.v[1]);
	l.clear();
	EXPECT_EQ(l.numElements, 0u);
	EXPECT_TRUE(l.elements.empty());                  // the entries are a std::vector now
}

// ---- hcSortedListStorage: owning ---------------------------------------------

TEST(hcSortedListStorage, OwnsSortsAndDestroys)
{
	hcSortedListStorage<int> s(2);
	s.insertElement(*new int(30));
	s.insertElement(*new int(10));
	s.insertElement(*new int(20));
	ASSERT_EQ(s.numElements, 3u);
	EXPECT_EQ(s[0], 10); EXPECT_EQ(s[1], 20); EXPECT_EQ(s[2], 30);
	int &twenty = s[1];
	EXPECT_EQ(s.removeElement(twenty), 1);            // deletes it
	EXPECT_EQ(s.numElements, 2u);
	EXPECT_EQ(s[0], 10); EXPECT_EQ(s[1], 30);
	// remaining elements are released by the destructor (LeakSanitizer checks under SANITIZE=1)
}

TEST(hcSortedListStorage, CopyIsDeep)
{
	hcSortedListStorage<int> s;
	s.insertElement(*new int(2));
	s.insertElement(*new int(1));
	hcSortedListStorage<int> c(s);
	ASSERT_EQ(c.numElements, 2u);
	EXPECT_EQ(c[0], 1);
	EXPECT_NE(&c[0], &s[0]);
	c[0] = 99;
	EXPECT_EQ(s[0], 1);
}

TEST(hcSortedListStorage, RemovingANonMemberLeavesTheListAlone)
{
	// the decrement and the null-out sat outside the `if(found)` block, so removing a non-member
	// dropped the last element — and underflowed numElements on an empty list
	hcSortedListStorage<int> s;
	s.insertElement(*new int(1));
	s.insertElement(*new int(2));
	int stranger = 5;
	EXPECT_EQ(s.removeElement(stranger), -1);
	EXPECT_EQ(s.numElements, 2u);
}

TEST(hcSortedListStorage, ExtractHandsOwnershipBack)
{
	hcSortedListStorage<int> s;
	int *p = new int(7);
	s.insertElement(*p);
	EXPECT_TRUE(s.extractElement(*p));
	EXPECT_EQ(s.numElements, 0u);
	EXPECT_EQ(*p, 7);
	delete p;
	int stranger = 1;
	EXPECT_FALSE(s.extractElement(stranger));
}

//____the contract, checked by the compiler____________________________________

static_assert(!std::is_convertible_v<uint, hcSortedList<int>>,        "the capacity constructor is explicit");
static_assert(std::is_constructible_v<hcSortedList<int>, uint>,       "...but still constructible from a capacity");
static_assert(!std::is_convertible_v<uint, hcSortedListStorage<int>>, "the same for the owning variant");

static_assert(std::is_copy_constructible_v<hcSortedList<int>>);
static_assert(std::is_copy_assignable_v<hcSortedList<int>>);
static_assert(std::is_nothrow_move_constructible_v<hcSortedList<int>>, "the entry vector moves");
static_assert(std::is_nothrow_move_assignable_v<hcSortedList<int>>);
static_assert(std::has_virtual_destructor_v<hcSortedList<int>>,        "hcSortedListStorage derives from it");

static_assert(std::is_copy_constructible_v<hcSortedListStorage<int>>);
static_assert(std::is_nothrow_move_constructible_v<hcSortedListStorage<int>>);
static_assert(std::is_base_of_v<hcSortedList<int>, hcSortedListStorage<int>>);

TEST(hcSortedListStorage, RemovingFromAnEmptyListIsSafe)
{
	// the old body ran `elements[numElements-1] = NULL; --numElements;` unconditionally, so this
	// wrote to elements[0xFFFFFFFF] and left numElements at 0xFFFFFFFF
	hcSortedListStorage<int> s;
	int stranger = 1;
	EXPECT_EQ(s.removeElement(stranger), -1);
	EXPECT_EQ(s.numElements, 0u);
	EXPECT_FALSE(s.extractElement(stranger));
	EXPECT_EQ(s.numElements, 0u);
}

TEST(hcSortedList, SortIsStableForEqualValues)
{
	// std::stable_sort replaces a bubble sort that only swapped on strict greater-than, so equal
	// elements keep the order they were inserted in
	Ints d;
	d.v = {5, 5, 5, 1};
	hcSortedList<int> l;
	l.insertElement(d.v[0]); l.insertElement(d.v[1]); l.insertElement(d.v[2]);
	const int *first = &l[0], *second = &l[1], *third = &l[2];

	d.v[3] = 9;                                        // nothing is out of order yet
	EXPECT_FALSE(l.sort());
	EXPECT_EQ(&l[0], first); EXPECT_EQ(&l[1], second); EXPECT_EQ(&l[2], third);
}

//------------------------------------------------------------------------------------------------------------
// moving (refactor/BUGS.md, SL1: found while refactoring src/swregimes)

TEST(hcSortedListStorage, AMovedFromListIsEmpty)
{
	// the defaulted moves took the entries but copied the counts: the moved-from list said it held them, and its
	// destructor indexed its empty vector
	hcSortedListStorage<int> from;
	from.insertElement(*new int(3));
	from.insertElement(*new int(1));
	hcSortedListStorage<int> to(std::move(from));
	ASSERT_EQ(to.numElements, 2u);
	EXPECT_EQ(to[0], 1);
	EXPECT_EQ(from.numElements, 0u)																	<< "left empty, as documented";
	from.insertElement(*new int(7));																// usable again
	EXPECT_EQ(from[0], 7);
}

TEST(hcSortedListStorage, MoveAssignmentDestroysWhatTheListHeld)
{
	hcSortedListStorage<int> to, from;
	to.insertElement(*new int(5));																	// destroyed by the move (LeakSanitizer)
	from.insertElement(*new int(2));
	to = std::move(from);
	ASSERT_EQ(to.numElements, 1u);
	EXPECT_EQ(to[0], 2);
	EXPECT_EQ(from.numElements, 0u);
	hcSortedList<int> plain, other;
	int a = 1;
	other.insertElement(a);
	plain = std::move(other);
	EXPECT_EQ(plain.numElements, 1u);
	EXPECT_EQ(other.numElements, 0u);
}
