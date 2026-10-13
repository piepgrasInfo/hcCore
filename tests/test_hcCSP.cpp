// Characterization tests for engine/hcCSP — a constraint satisfaction solver on the plain graph of
// engine/math/hcGraph: variable nodes with a domain {0, ..., n-1}, constraint nodes with the allowed
// combinations of their variables' values, and a graph that searches by backtracking. They pin today's
// behaviour before the refactoring; the unit had no tests. Its one user is engine/testEnv.cpp's testCSP(),
// the map colouring of Australia from Russell & Norvig, which the first tests rebuild.

#include <gtest/gtest.h>

#include <array>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "engine/hcCSP.h"

namespace {

// "different colours" for three colours: every ordered pair of distinct values
struct Different
{
	uint p01[2] = {0, 1}, p10[2] = {1, 0}, p02[2] = {0, 2}, p20[2] = {2, 0}, p12[2] = {1, 2}, p21[2] = {2, 1};
	hcCSP_allowedCombination c01{p01}, c10{p10}, c02{p02}, c20{p20}, c12{p12}, c21{p21};

	void into(hcCSP_constraintNode &c) { for (auto *comb : {&c01, &c10, &c02, &c20, &c12, &c21}) c.relation.appendElement(*comb); }
};

constexpr std::array<const char *, 7> regions = {"WA", "NT", "SA", "Q", "NSW", "V", "T"};
constexpr int borders[9][2] = {{0, 1}, {0, 2}, {1, 2}, {1, 3}, {2, 3}, {2, 4}, {2, 5}, {3, 4}, {5, 4}};

// the problem owns its nodes (an hcSetStorage), so they are made with new
struct Australia
{
	Different different;
	hcCSP_graph problem;
	std::array<hcCSP_variableNode *, 7> var{};

	Australia()
	{
		for (uint i = 0; i < 7; ++i)
		{
			var[i] = new hcCSP_variableNode(3);
			var[i]->setName(regions[i]);
		}
		for (const auto &b : borders)
		{
			auto *c = new hcCSP_constraintNode(2);
			different.into(*c);
			c->setNeighbor(*var[b[0]]);
			c->setNeighbor(*var[b[1]]);
			c->initialize();
			problem.appendConstraint(*c);
		}
		for (auto *v : var)
			problem.appendVariable(*v);
	}
};

template<class F>
std::string stdoutOf(F &&f)
{
	testing::internal::CaptureStdout();
	f();
	return testing::internal::GetCapturedStdout();
}

template<class F>
std::string stderrOf(F &&f)
{
	testing::internal::CaptureStderr();
	f();
	return testing::internal::GetCapturedStderr();
}

}	// namespace

//____the solver__________________________________________________________________________

TEST(hcCSP, ColoursAustralia)
{
	Australia a;
	bool solved = false;
	const std::string out = stdoutOf([&] { solved = a.problem.solve(); });
	ASSERT_TRUE(solved);
	ASSERT_NE(a.problem.solution, nullptr);

	hcCSP_assignment &s = *a.problem.solution;		// isComplete() is not const
	ASSERT_EQ(s.numVariables, 7u);
	EXPECT_TRUE(s.isComplete());
	std::array<uint, 7> colour{};
	for (uint i = 0; i < 7; ++i)
		for (uint r = 0; r < 7; ++r)
			if (s.variables[i] == a.var[r])
				colour[r] = s.assignedValues[i];
	for (const auto &b : borders)
		EXPECT_NE(colour[b[0]], colour[b[1]]) << regions[b[0]] << " and " << regions[b[1]] << " share a border";
	EXPECT_EQ(colour, (std::array<uint, 7>{0, 1, 2, 0, 1, 0, 0}))	<< "the first solution in the search order";

	// the search printed its trace to stdout and dumped the solution; the trace is PRINTMSG's level 3 now,
	// below the build's VERBOSITY_LEVEL of 2, and dumping is the caller's
	EXPECT_EQ(out, "")	<< "was the trace";
}

TEST(hcCSP, AnUnsolvableProblem)
{
	// two colours for the triangle WA, NT, SA
	uint p01[] = {0, 1}, p10[] = {1, 0};
	hcCSP_allowedCombination c01(p01), c10(p10);
	hcCSP_graph problem;
	std::array<hcCSP_variableNode *, 3> v{};
	for (auto *&n : v)
		n = new hcCSP_variableNode(2);
	for (const auto &e : {std::pair{0, 1}, std::pair{0, 2}, std::pair{1, 2}})
	{
		auto *c = new hcCSP_constraintNode(2);
		c->relation.appendElement(c01);
		c->relation.appendElement(c10);
		c->setNeighbor(*v[e.first]);
		c->setNeighbor(*v[e.second]);
		c->initialize();
		problem.appendConstraint(*c);
	}
	for (auto *n : v)
		problem.appendVariable(*n);
	bool solved = true;
	stdoutOf([&] { solved = problem.solve(); });
	EXPECT_FALSE(solved);
	EXPECT_EQ(problem.solution, nullptr);
}

//____the parts___________________________________________________________________________

TEST(hcCSP, AnAllowedCombination)
{
	uint p[] = {3, 1, 4};
	const hcCSP_allowedCombination c(p);
	EXPECT_EQ(c.arity(), 3u);
	EXPECT_EQ(c.values[2], 4u);
	const hcCSP_allowedCombination copy(c);
	EXPECT_EQ(copy.values[1], 1u);
	EXPECT_NE(copy.values.data(), c.values.data())	<< "a deep copy";
	EXPECT_EQ(stdoutOf([&] { hcCSP_allowedCombination(c).dump(); }),
			  "Dumping allowed combination of arity 3:\ni: 0, value: 3\ni: 1, value: 1\ni: 2, value: 4\n");
}

TEST(hcCSP, AssigningACombinationCopies)
{
	// X7: operator= printed that it was not implemented and left the target as it was
	uint p[] = {0, 1}, q[] = {1, 0, 2};
	hcCSP_allowedCombination a(p);
	const hcCSP_allowedCombination b(q);
	EXPECT_EQ(stdoutOf([&] { a = b; }), "")	<< "was 'assignment operator not implemented'";
	EXPECT_EQ(a.values, b.values);
	EXPECT_EQ(a.arity(), 3u);

	const hcCSP_allowedCombination none;		// the default constructor was a stub too
	EXPECT_EQ(none.arity(), 0u);
}

TEST(hcCSP, AVariable)
{
	const hcCSP_variableNode v(4);
	EXPECT_EQ(v.initialDomain, 4u);
	EXPECT_EQ(v.numValuesInDomain, 4u);
	EXPECT_EQ(v.valuesAvailable, nullptr)	<< "linked to an assignment's arrays only when a search starts";
	EXPECT_EQ(v.assigned, nullptr);
	EXPECT_EQ(v.name, "noName_hcCSP_variableNode");

	const std::string err = stderrOf([] { const hcCSP_variableNode empty(0); EXPECT_EQ(empty.initialDomain, 0u); });
	EXPECT_NE(err.find("a domain of at least one value"), std::string::npos);
}

TEST(hcCSP, AssigningAVariableWithinItsDomain)
{
	hcCSP_variableNode v(3);
	bool available[3] = {true, false, true};
	bool assigned = false;
	uint value = 0;
	v.valuesAvailable = available;
	v.assigned = &assigned;
	v.assignedValue = &value;

	EXPECT_TRUE(v.assign(2));
	EXPECT_TRUE(assigned);
	EXPECT_EQ(value, 2u);
	stderrOf([&] { EXPECT_FALSE(v.assign(1)) << "not available"; EXPECT_FALSE(v.assign(3)) << "outside the domain"; });
	v.unassign();
	EXPECT_FALSE(assigned);
	EXPECT_EQ(value, 2u)	<< "the value stays";
}

TEST(hcCSP, AConstraint)
{
	Different d;
	hcCSP_constraintNode c(2);
	d.into(c);
	EXPECT_EQ(c.arity, 2u);
	EXPECT_EQ(c.name, "noName_hcCSP_constraintNode");
	EXPECT_FALSE(c.initialized);
	EXPECT_TRUE(c.binConsistencyCheck(0, 1));
	EXPECT_FALSE(c.binConsistencyCheck(1, 1));

	uint ok[] = {0, 1};
	EXPECT_TRUE(c.consistencyCheck(ok))		<< "the first combination";

	hcCSP_constraintNode ternary(3);
	stderrOf([&] { EXPECT_FALSE(ternary.binConsistencyCheck(0, 1)) << "binary only"; });
}

TEST(hcCSP, ConsistencyCheckOfValuesSeesEveryCombination)
{
	// X4: consistencyCheck(values) set its 'breaker' once and never reset it, so after the first combination
	// that did not match, no later one could: (1, 0) is allowed and was reported as not
	Different d;
	hcCSP_constraintNode c(2);
	d.into(c);
	for (uint a = 0; a < 3; ++a)
		for (uint b = 0; b < 3; ++b)
		{
			uint values[] = {a, b};
			EXPECT_EQ(c.consistencyCheck(values), a != b)	<< a << ", " << b;
		}
}

TEST(hcCSP, ConsistencyCheckOfTheAssignedValues)
{
	Different d;
	hcCSP_constraintNode c(2);
	d.into(c);
	hcCSP_variableNode a(3), b(3);
	bool aAssigned = true, bAssigned = false;
	uint aValue = 1, bValue = 0;
	a.assigned = &aAssigned;	a.assignedValue = &aValue;
	b.assigned = &bAssigned;	b.assignedValue = &bValue;
	c.setNeighbor(a);
	c.setNeighbor(b);
	c.initialize();
	EXPECT_TRUE(c.initialized);
	EXPECT_TRUE(c.consistencyCheck())		<< "b unassigned: anything goes";
	bAssigned = true;
	bValue = 1;
	EXPECT_FALSE(c.consistencyCheck())		<< "the same colour";
	bValue = 2;
	EXPECT_TRUE(c.consistencyCheck());
}

TEST(hcCSP, AConstraintTakesOnlyVariables)
{
	hcCSP_constraintNode c(2);
	hcGraphNode_NdirNweight plain;
	const std::string err = stderrOf([&] { c.setNeighbor(plain); });
	EXPECT_NE(err.find("must be variables"), std::string::npos);
	EXPECT_EQ(c.numNeighbors(), 0u);
}

TEST(hcCSP, InitialisingWithTheWrongNumberOfNeighboursFails)
{
	// X5: the mismatch was reported, then every neighbour written into `variables` — past its end with more
	// neighbours than the arity — and initialized set true regardless
	hcCSP_constraintNode few(2), many(2);
	hcCSP_variableNode a(3), b(3), c(3);
	few.setNeighbor(a);
	for (auto *v : {&a, &b, &c})
		many.setNeighbor(*v);
	std::string err = stderrOf([&] { few.initialize(); });
	EXPECT_NE(err.find("has arity 2 but 1 neighbours"), std::string::npos);
	EXPECT_FALSE(few.initialized)	<< "was true";
	err = stderrOf([&] { many.initialize(); });		// the sanitizer run checks there is no write past the end
	EXPECT_FALSE(many.initialized);
}

TEST(hcCSP, ArcRevisionLooksAtTheRightValue)
{
	// X2: revising `from` against `to` asked whether to's value i — from's own index — was available, where
	// it meant j. from = {0, 1}, to = {0} only, and the relation allows (1, 0): value 1 of `from` is supported
	// by to = 0 and stays; value 0 has no support and goes. It used to remove both
	uint p10[] = {1, 0};
	hcCSP_allowedCombination c10(p10);
	hcCSP_constraintNode c(2);
	c.relation.appendElement(c10);
	hcCSP_variableNode from(2), to(2);
	bool fromAvail[2] = {true, true}, toAvail[2] = {true, false};
	from.valuesAvailable = fromAvail;
	to.valuesAvailable = toAvail;
	c.setNeighbor(from);
	c.setNeighbor(to);
	EXPECT_TRUE(c.enforceArcConsistencyFrom(&from))	<< "was false: the domain emptied";
	EXPECT_FALSE(fromAvail[0]);
	EXPECT_TRUE(fromAvail[1])						<< "was removed";
	EXPECT_EQ(from.numValuesInDomain, 1u);
}

TEST(hcCSP, ArcConsistencyPropagatesAFixedValue)
{
	// WA fixed to colour 0: its neighbours NT and SA lose 0, nothing else can follow with three colours
	Australia a;
	stdoutOf([&] { a.problem.initialize(); });
	hcCSP_variableNode &wa = *a.var[0];
	wa.valuesAvailable[1] = wa.valuesAvailable[2] = false;
	wa.numValuesInDomain = 1;
	wa.domainChanged = true;
	bool consistent = false;
	stdoutOf([&] { consistent = a.problem.enforceArcConsistency(); });
	EXPECT_TRUE(consistent);
	for (const uint r : {1u, 2u})
	{
		EXPECT_FALSE(a.var[r]->valuesAvailable[0])	<< regions[r] << " borders WA";
		EXPECT_EQ(a.var[r]->numValuesInDomain, 2u)	<< regions[r];
	}
	for (const uint r : {3u, 4u, 5u, 6u})
		EXPECT_EQ(a.var[r]->numValuesInDomain, 3u)	<< regions[r];
}

TEST(hcCSP, ArcConsistencyOfTheWholeProblemEnds)
{
	// X3: the loop set `changed` whenever the graph had a variable, so it never ended; and it and the
	// revision (X1) fell off their ends without returning. On the full Australia problem every value is
	// supported: nothing is removed, and it returns true
	Australia a;
	stdoutOf([&] { a.problem.initialize(); });
	bool consistent = false;
	stdoutOf([&] { consistent = a.problem.enforceArcConsistency(); });
	EXPECT_TRUE(consistent)		<< "was a hang";
	for (auto *v : a.var)
		EXPECT_EQ(v->numValuesInDomain, 3u);
}

TEST(hcCSP, ArcRevisionThatKeepsTheDomainReturnsTrue)
{
	// X1: with values left the revision fell off its end; the value it returned was whatever was there
	Different d;
	hcCSP_constraintNode c(2);
	d.into(c);
	hcCSP_variableNode from(3), to(3);
	bool fromAvail[3] = {true, true, true}, toAvail[3] = {true, true, true};
	from.valuesAvailable = fromAvail;
	to.valuesAvailable = toAvail;
	c.setNeighbor(from);
	c.setNeighbor(to);
	EXPECT_TRUE(c.enforceArcConsistencyFrom(&from));
	EXPECT_EQ(from.numValuesInDomain, 3u);
}

TEST(hcCSP, CopyingAConstraint)
{
	// testEnv makes its constraints by copying one with the relation filled in
	Different d;
	hcCSP_constraintNode c(2);
	c.setName("WA <-> NT");
	d.into(c);
	const hcCSP_constraintNode copy(c);
	EXPECT_EQ(copy.name, "WA <-> NT - copy");
	EXPECT_EQ(copy.arity, 2u);
	EXPECT_EQ(copy.relation.numOccupiedSlots, 6u);
	EXPECT_EQ(&copy.relation[0], &c.relation[0])	<< "the combinations are shared, not copied";
	EXPECT_FALSE(copy.initialized);
}

TEST(hcCSP, AnAssignmentIsCopiedDeeply)
{
	hcSet<hcCSP_variableNode> vars(4);
	hcCSP_variableNode a(2), b(3);
	vars.appendElement(a);
	vars.appendElement(b);
	std::string out;
	out = stdoutOf([&] {
		hcCSP_assignment first(vars);
		EXPECT_EQ(first.numVariables, 2u);
		EXPECT_EQ(first.numDomainBools, 5u);
		EXPECT_EQ(first.offsets[1], 2u);
		EXPECT_EQ(a.valuesAvailable, first.domains.get())		<< "the constructor links the nodes";
		EXPECT_EQ(b.valuesAvailable, first.domains.get() + 2);
		EXPECT_FALSE(first.isComplete());

		hcCSP_assignment second(first);
		EXPECT_NE(second.domains.get(), first.domains.get());
		second.assigned[0] = second.assigned[1] = true;
		EXPECT_TRUE(second.isComplete());
		EXPECT_FALSE(first.isComplete());
		second.linkNodes();
		EXPECT_EQ(a.assigned, &second.assigned[0]);
		first.linkNodes();		// before `second` goes: the nodes must not point into it
	});
	EXPECT_EQ(out, "")	<< "a debug line, 'hcCSP_assignment copy const...', is gone";
}

TEST(hcCSP, Dumps)
{
	hcCSP_variableNode v(3);
	v.setName("X");
	EXPECT_EQ(stdoutOf([&] { v.dump(); }),
			  "Dumping hcCSP_variableNode X\nNumber of neighboring constraint nodes: 0\nInitialDomain: 3, domainChanged: 0\n");
	hcCSP_graph g;
	g.name = "G";
	EXPECT_EQ(stdoutOf([&] { g.dump(); }), "Dumping hcCSP_graph G\n");
}

//____the contract after the structural pass______________________________________________

static_assert(!std::is_copy_constructible_v<hcCSP_graph>, "X10: it owns its nodes polymorphically");
static_assert(!std::is_move_constructible_v<hcCSP_graph>, "a moved-from hcSetStorage crashes when destroyed");
static_assert(std::is_nothrow_move_constructible_v<hcCSP_assignment>);
static_assert(!std::is_convertible_v<uint, hcCSP_variableNode>, "explicit");
static_assert(!std::is_convertible_v<uint, hcCSP_constraintNode>);

TEST(hcCSP, DefaultConstructedPartsAreValid)
{
	// X7: the default constructors printed 'not implemented' and left pointers the destructors freed
	const hcCSP_variableNode v;
	EXPECT_EQ(v.initialDomain, 0u);
	EXPECT_EQ(v.valuesAvailable, nullptr);
	hcCSP_assignment a;
	EXPECT_EQ(a.numVariables, 0u);
	EXPECT_TRUE(a.isComplete());
}

TEST(hcCSP, CopyingAVariable)
{
	// X7: the copy constructor printed 'not implemented' and copied nothing. A copy shares the original's
	// neighbours and its link into the current assignment
	hcCSP_variableNode v(3);
	v.setName("X");
	bool available[3] = {true, false, true};
	v.valuesAvailable = available;
	v.numValuesInDomain = 2;
	std::string out;
	out = stdoutOf([&] {
		const hcCSP_variableNode copy(v);
		EXPECT_EQ(copy.name, "X - copy");
		EXPECT_EQ(copy.initialDomain, 3u);
		EXPECT_EQ(copy.numValuesInDomain, 2u);
		EXPECT_EQ(copy.valuesAvailable, available);
		hcCSP_variableNode assigned;
		assigned = v;
		EXPECT_EQ(assigned.initialDomain, 3u);
		EXPECT_EQ(assigned.name, "X")	<< "assignment keeps the name as it is";
	});
	EXPECT_EQ(out, "");
}

TEST(hcCSP, AssignmentsCopyMoveAndAssign)
{
	hcSet<hcCSP_variableNode> vars(4);
	hcCSP_variableNode a(2), b(3);
	vars.appendElement(a);
	vars.appendElement(b);
	std::string out = stdoutOf([&] {
		hcCSP_assignment first(vars);
		first.assigned[1] = true;
		first.domains[4] = false;

		hcCSP_assignment assigned;
		assigned = first;
		EXPECT_TRUE(assigned.assigned[1]);
		EXPECT_FALSE(assigned.domains[4]);
		EXPECT_NE(assigned.domains.get(), first.domains.get());

		hcCSP_assignment moved(std::move(assigned));
		EXPECT_EQ(moved.numVariables, 2u);
		EXPECT_EQ(assigned.numVariables, 0u)	<< "a moved-from assignment is empty";
		EXPECT_TRUE(assigned.isComplete());
		first.linkNodes();
	});
	EXPECT_EQ(out.find("not implemented"), std::string::npos);
}

TEST(hcCSP, AnAssignmentOfNoVariables)
{
	// X9: it wrote offsets[0] into a zero-length allocation
	const hcSet<hcCSP_variableNode> none(4);
	stdoutOf([&] {
		hcCSP_assignment a(none);
		EXPECT_EQ(a.numVariables, 0u);
		EXPECT_EQ(a.numDomainBools, 0u);
		EXPECT_TRUE(a.isComplete());
	});
}

TEST(hcCSP, AnEmptyProblemIsSolved)
{
	hcCSP_graph problem;
	bool solved = false;
	stdoutOf([&] { solved = problem.solve(); });
	EXPECT_TRUE(solved);
	ASSERT_NE(problem.solution, nullptr);
	EXPECT_EQ(problem.solution->numVariables, 0u);
}

//____the documented contract______________________________________________________________

TEST(hcCSP, AfterASolutionTheVariablesStayLinkedToIt)
{
	Australia a;
	stdoutOf([&] { ASSERT_TRUE(a.problem.solve()); });
	const hcCSP_assignment &s = *a.problem.solution;
	for (uint i = 0; i < s.numVariables; ++i)
	{
		EXPECT_TRUE(*s.variables[i]->assigned)								<< s.variables[i]->name;
		EXPECT_EQ(*s.variables[i]->assignedValue, s.assignedValues[i])	<< s.variables[i]->name;
	}
}

TEST(hcCSP, TryingAValueLeavesTheVariableAsItWas)
{
	Australia a;
	stdoutOf([&] { a.problem.initialize(); });
	hcCSP_variableNode &wa = *a.var[0], &nt = *a.var[1];
	ASSERT_TRUE(wa.assign(0));
	EXPECT_FALSE(nt.isAssignmentAllowed(0))	<< "NT borders WA";
	EXPECT_TRUE(nt.isAssignmentAllowed(1));
	EXPECT_FALSE(*nt.assigned)				<< "restored";
}

TEST(hcCSP, ATernaryConstraint)
{
	// all three different, as the allowed permutations of (0, 1, 2)
	uint perms[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
	std::vector<hcCSP_allowedCombination> combos;
	for (auto &p : perms)
		combos.emplace_back(p);
	hcCSP_constraintNode c(3);
	for (auto &comb : combos)
		c.relation.appendElement(comb);
	for (uint x = 0; x < 3; ++x)
		for (uint y = 0; y < 3; ++y)
			for (uint z = 0; z < 3; ++z)
			{
				const uint values[] = {x, y, z};
				EXPECT_EQ(c.consistencyCheck(values), x != y && y != z && x != z);
			}
}

TEST(hcCSP, RevisingAgainstAStranger)
{
	Different d;
	hcCSP_constraintNode c(2);
	d.into(c);
	hcCSP_variableNode a(3), b(3), stranger(3);
	c.setNeighbor(a);
	c.setNeighbor(b);
	bool result = true;
	const std::string err = stderrOf([&] { result = c.enforceArcConsistencyTo(&stranger); });
	EXPECT_FALSE(result);
	EXPECT_NE(err.find("not a neighbour"), std::string::npos);
}
