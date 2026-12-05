// Characterization tests for engine/math/hcGraph — graph nodes built on the slot containers of
// engine/hcSet: a node with weighted, directed edges (the A* search in engine/hcNode walks them) and a
// node with plain undirected edges (the constraint solver in engine/hcCSP derives from it), each with an
// owning graph. They pin today's behaviour before the refactoring; the unit had no tests.

#include <gtest/gtest.h>

#include <string>
#include <type_traits>
#include <vector>

#include "engine/math/hcGraph.h"

namespace {

std::string nameOf(const std::string &name) { return name; }

}	// namespace

//____directed, weighted__________________________________________________________________

TEST(hcGraph, AWeightedNode)
{
	const hcGraphNode_YdirYweight n(4);
	EXPECT_EQ(nameOf(n.name), "noName");
	EXPECT_EQ(n.forwardCost, 0.0f);
	EXPECT_EQ(n.numNeighbors(), 0u);
	EXPECT_EQ(n.numMaxSlots, 4u);
}

TEST(hcGraph, AnEdgeIsSetFromBothEnds)
{
	hcGraphNode_YdirYweight a(2), b(2);
	a.setName("a");
	b.setName("b");
	EXPECT_EQ(a.setNeighbor(&b, 2.5f, 1), 0)	<< "the slot in a";

	ASSERT_EQ(a.numNeighbors(), 1u);
	EXPECT_EQ(a[0].edgeDir, 1)					<< "outgoing from a";
	EXPECT_EQ(a[0].edgeWeight, 2.5f);
	EXPECT_EQ(a[0].neighbor, &b);
	ASSERT_EQ(b.numNeighbors(), 1u);
	EXPECT_EQ(b[0].edgeDir, -1)					<< "and so incoming to b";
	EXPECT_EQ(b[0].neighbor, &a);
}

TEST(hcGraph, EdgeCountsCountOmnidirectionalEdgesBothWays)
{
	hcGraphNode_YdirYweight a(1), b(1), c(1), d(1);
	a.setNeighbor(&b, 1.0f, 1);		// out
	a.setNeighbor(&c, 1.0f, -1);	// in
	a.setNeighbor(&d, 1.0f, 0);		// both
	EXPECT_EQ(a.numNeighbors(), 3u)				<< "a node of capacity 1 grows";
	EXPECT_EQ(a.getNumOutgoingEdges(), 2u);
	EXPECT_EQ(a.getNumIncomingEdges(), 2u);
	EXPECT_EQ(a.getNumOmnidirectionalEdges(), 1u);
	EXPECT_EQ(d.getNumOmnidirectionalEdges(), 1u);
}

TEST(hcGraph, AOneSidedEdge)
{
	hcGraphNode_YdirYweight a(2), b(2);
	EXPECT_EQ(a.setNeighbor(&b, 1.0f, 1, false), 0);
	EXPECT_EQ(a.numNeighbors(), 1u);
	EXPECT_EQ(b.numNeighbors(), 0u);
}

TEST(hcGraph, ACopiedWeightedNodeCountsItsOwnNeighbours)
{
	// Y1: numNeighbors was a reference member bound to the base's counter, and the implicit copy constructor
	// copied the reference — so the copy's count was the original's
	hcGraphNode_YdirYweight a(2), b(2);
	a.setNeighbor(&b, 1.0f, 1);
	const hcGraphNode_YdirYweight copy(a);
	EXPECT_EQ(copy.numOccupiedSlots, 1u)		<< "the neighbour structs themselves are copied";
	a.setNeighbor(&b, 1.0f, 1, false);
	EXPECT_EQ(copy.numNeighbors(), 1u)			<< "was 2, the original's count";
	EXPECT_EQ(a.numNeighbors(), 2u);

	hcGraphNode_YdirYweight assigned(1);		// assignment was deleted
	assigned = a;
	EXPECT_EQ(assigned.numNeighbors(), 2u);
	EXPECT_EQ(assigned[1].neighbor, &b);
}

TEST(hcGraph, WeightedDump)
{
	hcGraphNode_YdirYweight a(2), b(2);
	a.setName("a");
	b.setName("b");
	a.setNeighbor(&b, 2.0f, 1);
	testing::internal::CaptureStdout();
	a.dump();
	EXPECT_EQ(testing::internal::GetCapturedStdout(),
			  "Dumping hcDirectedGaphNode a\nnumNeighbors: 1, forwardCost: 0.000000E+00\n"
			  "Neighbor slot 0: dir: 1, weight: 2.000000E+00, neighborName: b\n");
}

TEST(hcGraph, AWeightedGraphOwnsItsNodes)
{
	// an hcSetStorage: it deletes what it holds (the sanitizer run checks)
	hcGraph_YdirYweight g(2);
	hcGraphNode_YdirYweight *a = new hcGraphNode_YdirYweight(1), *b = new hcGraphNode_YdirYweight(1);
	a->setNeighbor(b, 1.0f, 1);
	g.appendElement(*a);
	g.appendElement(*b);
	EXPECT_EQ(g.numOccupiedSlots, 2u);
}

TEST(hcGraph, AVectorOfWeightedNodesGrows)
{
	// a growing std::vector moves its elements and destroys what it moved from. A moved-from node - an
	// hcSetStorage - kept its counters, and its destructor walked slots that had gone: the second emplace_back crashed
	std::vector<hcGraphNode_YdirYweight> nodes;
	for (int i = 0; i < 5; ++i)
		nodes.emplace_back(4);
	hcGraphNode_YdirYweight other(2);
	nodes[0].setNeighbor(&other, 1.0f, 1, false);
	for (int i = 0; i < 4; ++i)
		nodes.emplace_back(4);					// the edge moves with its node
	ASSERT_EQ(nodes.size(), 9u);
	ASSERT_EQ(nodes[0].numNeighbors(), 1u);
	EXPECT_EQ(nodes[0][0].neighbor, &other);
	EXPECT_EQ(nodes[8].numNeighbors(), 0u);
}

//____undirected, unweighted______________________________________________________________

TEST(hcGraph, APlainNode)
{
	const hcGraphNode_NdirNweight n;
	EXPECT_EQ(nameOf(n.name), "noName_graphNode_NdirNweight");
	EXPECT_EQ(n.numNeighbors(), 0u);
	EXPECT_EQ(n.numMaxSlots, 10u);
}

TEST(hcGraph, PlainEdgesAreSymmetric)
{
	hcGraphNode_NdirNweight a, b, c;
	a.setNeighbor(b);
	a.setNeighbor(c, false);
	EXPECT_EQ(a.numNeighbors(), 2u);
	EXPECT_EQ(b.numNeighbors(), 1u);
	EXPECT_EQ(c.numNeighbors(), 0u)	<< "one-sided";
	EXPECT_TRUE(b.hasElement(a));

	a.removeNeighbor(b);
	EXPECT_EQ(a.numNeighbors(), 1u);
	EXPECT_EQ(b.numNeighbors(), 0u);
	a.removeNeighbor(c, false);
	EXPECT_EQ(a.numNeighbors(), 0u);
}

TEST(hcGraph, APlainNodesCopyIsNamedAsOne)
{
	hcGraphNode_NdirNweight a, b;
	a.setName("a");
	a.setNeighbor(b);
	const hcGraphNode_NdirNweight copy(a);
	EXPECT_EQ(nameOf(copy.name), "a - copy");
	EXPECT_EQ(copy.numNeighbors(), 1u);
	EXPECT_TRUE(copy.hasElement(b))					<< "the same neighbours, which do not point back at it";
	EXPECT_FALSE(b.hasElement(copy));
}

TEST(hcGraph, APlainNodesClearIsTheSets)
{
	// Y3: clear() hid hcSet::clear() and reset only the name; the neighbours stayed
	hcGraphNode_NdirNweight a, b;
	a.setName("a");
	a.setNeighbor(b);
	a.clear();
	EXPECT_EQ(a.numNeighbors(), 0u)		<< "was 1";
	EXPECT_EQ(nameOf(a.name), "a")		<< "was reset";
}

TEST(hcGraph, APlainGraphOwnsItsNodes)
{
	hcGraph_NdirNweight g;
	EXPECT_EQ(g.numMaxSlots, 16u);
	hcGraphNode_NdirNweight *a = new hcGraphNode_NdirNweight, *b = new hcGraphNode_NdirNweight;
	a->setNeighbor(*b);
	g.appendElement(*a);
	g.appendElement(*b);
	EXPECT_EQ(g.numOccupiedSlots, 2u);
}

TEST(hcGraph, NamesOfAnyLength)
{
	// Y2: name was char[100], written with unbounded sprintf — setName() of 100 characters or more, or
	// copying a plain node named 93 or more ("%s - copy"), overflowed it
	const std::string longName(300, 'x');
	hcGraphNode_YdirYweight w(1);
	w.setName(longName);
	EXPECT_EQ(w.name, longName);

	hcGraphNode_NdirNweight n;
	n.setName(longName);
	const hcGraphNode_NdirNweight copy(n);
	EXPECT_EQ(copy.name, longName + " - copy");
}

//____the contract after the refactoring__________________________________________________

static_assert(!std::is_convertible_v<uint, hcGraphNode_YdirYweight>, "explicit: a count is not a node");
static_assert(!std::is_convertible_v<uint, hcGraph_YdirYweight>);
static_assert(std::is_copy_assignable_v<hcGraphNode_YdirYweight>, "assignable since the reference member went");
static_assert(std::is_copy_assignable_v<hcGraphNode_NdirNweight>);
static_assert(std::is_nothrow_move_constructible_v<hcGraphNode_NdirNweight>);

TEST(hcGraph, APlainNeighbourCanBeAddedTwice)
{
	hcGraphNode_NdirNweight a, b;
	a.setNeighbor(b);
	a.setNeighbor(b);
	EXPECT_EQ(a.numNeighbors(), 2u)	<< "hcSet compares addresses and allows duplicates";
	a.removeNeighbor(b);
	EXPECT_EQ(a.numNeighbors(), 1u)	<< "removed once";
	EXPECT_EQ(b.numNeighbors(), 1u);
}

TEST(hcGraph, CountsOnAConstNode)
{
	hcGraphNode_YdirYweight a(1), b(1);
	a.setNeighbor(&b, 1.0f, 1);
	const hcGraphNode_YdirYweight &c = a;
	EXPECT_EQ(c.getNumOutgoingEdges(), 1u);
	EXPECT_EQ(c.getNumIncomingEdges(), 0u);
	EXPECT_EQ(c.numNeighbors(), 1u);
}

TEST(hcGraph, AWeightedNodeWithoutSlotsHasNoEdges)
{
	// the three counters asked for slot 0's flag before they looked at the capacity: out of bounds for a node
	// built with no slots, or cleared
	const hcGraphNode_YdirYweight none(0);
	EXPECT_EQ(none.getNumOutgoingEdges(), 0u);
	EXPECT_EQ(none.getNumIncomingEdges(), 0u);
	EXPECT_EQ(none.getNumOmnidirectionalEdges(), 0u);

	hcGraphNode_YdirYweight cleared(2), other(2);
	cleared.setNeighbor(&other, 1.0f, 0, false);
	cleared.clear();
	ASSERT_EQ(cleared.numMaxSlots, 0u);
	EXPECT_EQ(cleared.getNumOutgoingEdges(), 0u);
	EXPECT_EQ(cleared.getNumIncomingEdges(), 0u);
	EXPECT_EQ(cleared.getNumOmnidirectionalEdges(), 0u);
}

TEST(hcGraph, AssigningAPlainNodeCopiesTheNameAsItIs)
{
	hcGraphNode_NdirNweight a, b, c;
	a.setName("a");
	a.setNeighbor(b, false);
	c = a;
	EXPECT_EQ(c.name, "a")			<< "not '- copy': only the copy constructor renames";
	EXPECT_TRUE(c.hasElement(b));
}
