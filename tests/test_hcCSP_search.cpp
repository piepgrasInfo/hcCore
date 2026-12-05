// The search of hcCSP v1.2.0: the opt-ins of hcCSP_searchOptions — minimum remaining values with
// the degree tie-break, value ordering, forward checking, intensional and unary constraints, branch and bound with a
// lower bound, node and time limits, the callbacks — and the trail that undoes them. The plain search's behaviour is
// test_hcCSP.cpp's, unchanged; here the defaults are shown to be that search.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <numeric>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "engine/hcCSP.h"

namespace {

constexpr std::array<const char *, 7> regions = {"WA", "NT", "SA", "Q", "NSW", "V", "T"};
constexpr int borders[9][2] = {{0, 1}, {0, 2}, {1, 2}, {1, 3}, {2, 3}, {2, 4}, {2, 5}, {3, 4}, {5, 4}};

// "different values", intensional: any arity, unassigned values free
class allDifferent : public hcCSP_constraintNode{
public:

	explicit allDifferent(uint arity) : hcCSP_constraintNode(arity) {}

	[[nodiscard]] bool allows(std::span<const uint> values) const override
	{
		for(std::size_t i = 0; i < values.size(); ++i)
			for(std::size_t j = i + 1; j < values.size(); ++j)
				if(values[i] != hcCSP_unassigned && values[i] == values[j])
					return false;
		return true;
	}
};

// a unary constraint: the variable's value is not `banned`
class notValue : public hcCSP_constraintNode{
public:

	explicit notValue(uint banned) : hcCSP_constraintNode(1), banned(banned) {}

	[[nodiscard]] bool allows(std::span<const uint> values) const override
	{
		return values[0] == hcCSP_unassigned || values[0] != banned;
	}

private:

	uint banned;
};

// all different, with a forward check that looks at the one value an assignment affects, and counters
class countingAllDifferent : public allDifferent{
public:

	explicit countingAllDifferent(uint arity) : allDifferent(arity) {}

	[[nodiscard]] bool forwardCheck(uint position, uint value, hcCSP_propagator &p) const override
	{
		++checks;
		for(uint q = 0; q < arity; ++q)
			if(q != position && !p.isAssigned(q) && !p.remove(q, value))
				return false;
		return true;
	}

	void assigned(uint /*position*/, uint /*value*/) override { ++assignedCalls; }
	void unassigned(uint /*position*/, uint /*value*/) override { ++unassignedCalls; }

	mutable int checks = 0;
	int assignedCalls = 0;
	int unassignedCalls = 0;
};

// Australia with intensional binary "different" constraints and `colours` values per region
struct Australia
{
	hcCSP_graph problem;
	std::array<hcCSP_variableNode *, 7> var{};

	explicit Australia(uint colours = 3)
	{
		for(uint i = 0; i < 7; ++i)
		{
			var[i] = new hcCSP_variableNode(colours);
			var[i]->setName(regions[i]);
		}
		for(const auto &b : borders)
		{
			auto *c = new allDifferent(2);
			c->setNeighbor(*var[b[0]]);
			c->setNeighbor(*var[b[1]]);
			c->initialize();
			problem.appendConstraint(*c);
		}
		for(auto *v : var)
			problem.appendVariable(*v);
	}

	[[nodiscard]] std::array<uint, 7> colours() const
	{
		std::array<uint, 7> out{};
		const hcCSP_assignment &s = *problem.solution;
		for(uint i = 0; i < s.numVariables; ++i)
			for(uint r = 0; r < 7; ++r)
				if(s.variables[i] == var[r])
					out[r] = s.assignedValues[i];
		return out;
	}
};

// n variables of n − 1 values, pairwise different: no solution, and every search must prove it
struct Pigeons
{
	hcCSP_graph problem;
	std::vector<hcCSP_variableNode *> var;

	explicit Pigeons(uint n)
	{
		for(uint i = 0; i < n; ++i)
		{
			var.push_back(new hcCSP_variableNode(n - 1));
			var.back()->setName("p" + std::to_string(i));
		}
		for(uint i = 0; i < n; ++i)
			for(uint j = i + 1; j < n; ++j)
			{
				auto *c = new allDifferent(2);
				c->setNeighbor(*var[i]);
				c->setNeighbor(*var[j]);
				c->initialize();
				problem.appendConstraint(*c);
			}
		for(auto *v : var)
			problem.appendVariable(*v);
	}
};

bool everyValueAvailable(const hcCSP_graph &g)
{
	const hcCSP_assignment &a = g.assignments[0];
	for(uint i = 0; i < a.numDomainBools; ++i)
		if(!a.domains[i])
			return false;
	for(uint v = 0; v < a.numVariables; ++v)
		if(a.assigned[v])
			return false;
	return true;
}

}	// namespace

TEST(hcCSPSearch, TheDefaultsAreThePlainSearch)
{
	// an intensional Australia finds the extensional one's first solution (test_hcCSP.cpp, ColoursAustralia)
	Australia a;
	const hcCSP_searchResult r = a.problem.solve(hcCSP_searchOptions{});
	ASSERT_TRUE(r.found);
	EXPECT_FALSE(r.complete)	<< "the first solution ends the search";
	EXPECT_EQ(r.solutions, 1u);
	EXPECT_EQ(a.colours(), (std::array<uint, 7>{0, 1, 2, 0, 1, 0, 0}));
	EXPECT_EQ(r.nodes, 7u)		<< "no backtracking on Australia";
}

TEST(hcCSPSearch, MinimumRemainingValuesWithTheDegreeTieBreak)
{
	Australia a;
	std::vector<uint> order;
	hcCSP_searchOptions o;
	o.order = hcCSP_searchOptions::variableOrder::mrvDegree;
	o.forwardChecking = true;
	o.onAssign = [&](uint variable, uint /*value*/) { order.push_back(variable); };
	const hcCSP_searchResult r = a.problem.solve(o);
	ASSERT_TRUE(r.found);
	// all domains equal at first: SA has the most constraints (5); then the fewest values left
	ASSERT_FALSE(order.empty());
	EXPECT_EQ(a.problem.assignments[0].variables[order.front()]->name, "SA");
	EXPECT_EQ(order.size(), 7u);
	for(const auto &b : borders)
		EXPECT_NE(a.colours()[b[0]], a.colours()[b[1]]);
}

TEST(hcCSPSearch, ValueOrderingChangesTheFirstSolution)
{
	Australia a;
	hcCSP_searchOptions o;
	o.valueOrder = [](const hcCSP_variableNode & /*variable*/, std::vector<uint> &values) {
		std::reverse(values.begin(), values.end());
	};
	ASSERT_TRUE(a.problem.solve(o).found);
	EXPECT_EQ(a.colours(), (std::array<uint, 7>{2, 1, 0, 2, 1, 2, 2}));
}

// A, B ∈ {0, 1} different; three free variables of three values; last, Z ∈ {0, 1} different from A and B: no
// solution, and Z's domain is empty as soon as A and B are set — which only forward checking sees before the free ones
struct LateWipeOut
{
	hcCSP_graph problem;

	LateWipeOut()
	{
		auto *a = new hcCSP_variableNode(2);
		auto *b = new hcCSP_variableNode(2);
		std::array<hcCSP_variableNode *, 3> free{};
		for(auto *&f : free)
			f = new hcCSP_variableNode(3);
		auto *z = new hcCSP_variableNode(2);
		for(const auto &[x, y] : {std::pair{a, b}, std::pair{z, a}, std::pair{z, b}})
		{
			auto *c = new allDifferent(2);
			c->setNeighbor(*x);
			c->setNeighbor(*y);
			c->initialize();
			problem.appendConstraint(*c);
		}
		problem.appendVariable(*a);
		problem.appendVariable(*b);
		for(auto *f : free)
			problem.appendVariable(*f);
		problem.appendVariable(*z);
	}
};

TEST(hcCSPSearch, ForwardCheckingProvesInfeasibilityWithFewerNodes)
{
	LateWipeOut plain;
	const hcCSP_searchResult without = plain.problem.solve(hcCSP_searchOptions{});
	EXPECT_FALSE(without.found);
	EXPECT_TRUE(without.complete);

	LateWipeOut checked;
	hcCSP_searchOptions o;
	o.forwardChecking = true;
	const hcCSP_searchResult with = checked.problem.solve(o);
	EXPECT_FALSE(with.found);
	EXPECT_TRUE(with.complete);
	EXPECT_EQ(with.nodes, 4u)		<< "A, B twice over: Z empties each time";
	EXPECT_EQ(without.nodes, 4u + 2u * (3u + 9u + 27u))	<< "and without it, the free variables in between";
	EXPECT_EQ(checked.problem.solution, nullptr);
	EXPECT_TRUE(everyValueAvailable(checked.problem))	<< "the trail undid every removal and assignment";

	Pigeons pigeons(6);
	(void)pigeons.problem.solve(o);
	EXPECT_TRUE(everyValueAvailable(pigeons.problem));
}

TEST(hcCSPSearch, AConstraintsOwnForwardCheckAndHooksAreUsed)
{
	hcCSP_graph g;
	std::array<hcCSP_variableNode *, 4> v{};
	for(auto *&n : v)
	{
		n = new hcCSP_variableNode(4);
		g.appendVariable(*n);
	}
	auto *c = new countingAllDifferent(4);
	for(auto *n : v)
		c->setNeighbor(*n);
	c->initialize();
	g.appendConstraint(*c);

	hcCSP_searchOptions o;
	o.forwardChecking = true;
	const hcCSP_searchResult r = g.solve(o);
	ASSERT_TRUE(r.found);
	EXPECT_EQ(r.nodes, 4u)				<< "forward checking leaves only allowed values";
	EXPECT_EQ(c->checks, 4);
	EXPECT_EQ(c->assignedCalls, 4);
	EXPECT_EQ(c->unassignedCalls, 0)	<< "the first solution stays assigned";
	for(uint i = 0; i < 4; ++i)
		EXPECT_EQ(g.solution->assignedValues[i], i);
}

TEST(hcCSPSearch, AUnaryConstraintNarrowsTheDomain)
{
	Australia a;
	auto *u = new notValue(0);
	u->setNeighbor(*a.var[0]);
	u->initialize();
	a.problem.appendConstraint(*u);
	ASSERT_TRUE(a.problem.solve(hcCSP_searchOptions{}).found);
	EXPECT_NE(a.colours()[0], 0u)	<< "WA may not take 0";

	a.problem.initialize();
	EXPECT_FALSE(a.var[0]->valuesAvailable[0])	<< "initialize() removed it";
	EXPECT_TRUE(a.var[0]->valuesAvailable[1]);
}

TEST(hcCSPSearch, BranchAndBoundFindsTheCheapest)
{
	// with four colours, minimise the sum of the colours: the optimum colours Australia with 0, 1, 2 and uses 2 once
	Australia a(4);
	const hcCSP_assignment *work = nullptr;
	auto sum = [&] {
		double total = 0;
		for(uint i = 0; i < work->numVariables; ++i)
			if(work->assigned[i])
				total += work->assignedValues[i];
		return total;
	};
	std::vector<double> kept;
	hcCSP_searchOptions o;
	o.forwardChecking = true;
	o.cost = sum;
	o.onSolution = [&](const hcCSP_assignment & /*solution*/, double cost) { kept.push_back(cost); };
	a.problem.initialize();
	work = &a.problem.assignments[0];
	o.onAssign = [&](uint, uint) { work = &a.problem.assignments[0]; };
	const hcCSP_searchResult plain = a.problem.solve(o);
	ASSERT_TRUE(plain.found);
	EXPECT_TRUE(plain.complete)	<< "the whole tree, so the kept one is optimal";
	EXPECT_DOUBLE_EQ(plain.cost, 4.0)	<< "SA 2, the others 0 and 1: WA 0, NT 1, Q 0, NSW 1, V 0, T 0 — 2 + 1+1 = 4";
	ASSERT_FALSE(kept.empty());
	for(std::size_t i = 1; i < kept.size(); ++i)
		EXPECT_LT(kept[i], kept[i - 1])	<< "each kept solution is cheaper";
	EXPECT_TRUE(everyValueAvailable(a.problem))	<< "a cost search ends with nothing assigned";

	// the partial sum is a lower bound (costs are non-negative): the same optimum with fewer nodes
	Australia b(4);
	b.problem.initialize();
	work = &b.problem.assignments[0];
	o.onAssign = [&](uint, uint) { work = &b.problem.assignments[0]; };
	o.onSolution = nullptr;
	o.lowerBound = sum;
	const hcCSP_searchResult cut = b.problem.solve(o);
	ASSERT_TRUE(cut.found);
	EXPECT_TRUE(cut.complete);
	EXPECT_DOUBLE_EQ(cut.cost, plain.cost);
	EXPECT_LT(cut.nodes, plain.nodes);
}

TEST(hcCSPSearch, ABoundBelowEverySolutionFindsNone)
{
	Australia a;
	hcCSP_searchOptions o;
	o.cost = [] { return 1.0; };
	o.bound = 1.0;		// an incumbent as good as anything here
	const hcCSP_searchResult r = a.problem.solve(o);
	EXPECT_FALSE(r.found);
	EXPECT_TRUE(r.complete);
	EXPECT_EQ(a.problem.solution, nullptr);
}

TEST(hcCSPSearch, TheNodeLimitStopsTheSearch)
{
	Pigeons p(7);
	hcCSP_searchOptions o;
	o.nodeLimit = 10;
	const hcCSP_searchResult r = p.problem.solve(o);
	EXPECT_FALSE(r.found);
	EXPECT_FALSE(r.complete);
	EXPECT_TRUE(r.nodeLimitReached);
	EXPECT_EQ(r.nodes, 10u);
	EXPECT_TRUE(everyValueAvailable(p.problem))	<< "a limit unwinds the trail";
}

TEST(hcCSPSearch, TheDeadlineStopsTheSearch)
{
	Pigeons p(9);
	hcCSP_searchOptions o;
	o.deadline = std::chrono::steady_clock::now() - std::chrono::seconds(1);
	o.checkEvery = 1;
	const hcCSP_searchResult r = p.problem.solve(o);
	EXPECT_TRUE(r.deadlineReached);
	EXPECT_FALSE(r.complete);
	EXPECT_EQ(r.nodes, 0u)	<< "checked before the first node";
}

TEST(hcCSPSearch, TheSameOptionsGiveTheSameSearch)
{
	auto run = [] {
		Pigeons p(6);
		hcCSP_searchOptions o;
		o.order = hcCSP_searchOptions::variableOrder::mrvDegree;
		o.forwardChecking = true;
		std::vector<std::pair<uint, uint>> trace;
		o.onAssign = [&](uint v, uint y) { trace.emplace_back(v, y); };
		(void)p.problem.solve(o);
		return trace;
	};
	EXPECT_EQ(run(), run());
}

TEST(hcCSPSearch, TheLeastConstrainingValue)
{
	// X ∈ {0, 1, 2}; Y ∈ {0, 1} different from X: X = 2 leaves Y both values
	hcCSP_graph g;
	auto *x = new hcCSP_variableNode(3);
	auto *y = new hcCSP_variableNode(2);
	auto *c = new allDifferent(2);
	c->setNeighbor(*x);
	c->setNeighbor(*y);
	c->initialize();
	g.appendConstraint(*c);
	g.appendVariable(*x);
	g.appendVariable(*y);
	g.initialize();
	EXPECT_EQ(x->getLeastConstrainingValue(), 2u);
	EXPECT_FALSE(*x->assigned)	<< "restored";
	ASSERT_TRUE(y->assign(1));
	EXPECT_EQ(x->getLeastConstrainingValue(), 0u)	<< "1 is not allowed now; 0 and 2 leave Y as much (none): the smallest";
}

TEST(hcCSPSearch, GeneralisedArcConsistencyOfATernaryConstraint)
{
	// all different over X ∈ {0}, Y ∈ {0, 1}, Z ∈ {0, 1, 2}: Y must be 1, Z must be 2
	hcCSP_graph g;
	auto *x = new hcCSP_variableNode(1);
	auto *y = new hcCSP_variableNode(2);
	auto *z = new hcCSP_variableNode(3);
	auto *c = new allDifferent(3);
	for(auto *n : {x, y, z})
		c->setNeighbor(*n);
	c->initialize();
	g.appendConstraint(*c);
	for(auto *n : {x, y, z})
		g.appendVariable(*n);
	g.initialize();
	EXPECT_TRUE(c->enforceGeneralizedArcConsistency());
	EXPECT_TRUE(x->valuesAvailable[0]);
	EXPECT_FALSE(y->valuesAvailable[0]);
	EXPECT_TRUE(y->valuesAvailable[1]);
	EXPECT_FALSE(z->valuesAvailable[0]);
	EXPECT_FALSE(z->valuesAvailable[1]);
	EXPECT_TRUE(z->valuesAvailable[2]);
	EXPECT_TRUE(y->domainChanged && z->domainChanged);

	// and an impossible one: X ∈ {0}, Y ∈ {0}
	hcCSP_graph h;
	auto *a = new hcCSP_variableNode(1);
	auto *b = new hcCSP_variableNode(1);
	auto *d = new allDifferent(2);
	d->setNeighbor(*a);
	d->setNeighbor(*b);
	d->initialize();
	h.appendConstraint(*d);
	h.appendVariable(*a);
	h.appendVariable(*b);
	h.initialize();
	EXPECT_FALSE(d->enforceGeneralizedArcConsistency());
}

TEST(hcCSPSearch, AnExtensionalConstraintAllowsPartialCombinations)
{
	uint p01[] = {0, 1};
	hcCSP_allowedCombination c01(p01);
	hcCSP_constraintNode c(2);
	c.relation.appendElement(c01);
	const uint partial[] = {0, hcCSP_unassigned};
	const uint wrong[] = {1, hcCSP_unassigned};
	const uint full[] = {0, 1};
	EXPECT_TRUE(c.allows(partial));
	EXPECT_FALSE(c.allows(wrong));
	EXPECT_TRUE(c.allows(full));
}

TEST(hcCSPSearch, RemovedValuesAreToldAndRestored)
{
	LateWipeOut p;
	int balance = 0;
	int removed = 0;
	hcCSP_searchOptions o;
	o.forwardChecking = true;
	o.onRemove = [&](uint /*variable*/, uint /*value*/) { ++balance; ++removed; };
	o.onRestore = [&](uint /*variable*/, uint /*value*/) { --balance; };
	(void)p.problem.solve(o);
	EXPECT_GT(removed, 0);
	EXPECT_EQ(balance, 0)	<< "every removal undone";
}

TEST(hcCSPSearch, AnUninitialisedConstraintIsRefused)
{
	// X, Y ∈ {0} that must differ: no solution. The constraint's initialize() was forgotten; forward checking took it
	// for a constraint without variables and "found" X = Y = 0
	hcCSP_graph g;
	auto *x = new hcCSP_variableNode(1);
	auto *y = new hcCSP_variableNode(1);
	auto *c = new allDifferent(2);
	c->setName("forgotten");
	c->setNeighbor(*x);
	c->setNeighbor(*y);
	g.appendConstraint(*c);
	g.appendVariable(*x);
	g.appendVariable(*y);
	hcCSP_searchOptions o;
	o.forwardChecking = true;
	testing::internal::CaptureStderr();
	hcCSP_searchResult r = g.solve(o);
	const std::string err = testing::internal::GetCapturedStderr();
	EXPECT_FALSE(r.found)	<< "was true";
	EXPECT_FALSE(r.complete);
	EXPECT_EQ(r.nodes, 0u)	<< "nothing is searched";
	EXPECT_EQ(g.solution, nullptr);
	EXPECT_NE(err.find("forgotten"), std::string::npos)	<< "the constraint is named";

	c->initialize();
	r = g.solve(o);
	EXPECT_FALSE(r.found);
	EXPECT_TRUE(r.complete)	<< "initialised, it is searched";
}

TEST(hcCSPSearch, ThePlainSearchRefusesAnUninitialisedConstraintToo)
{
	// it asked the constraint for its variables' values and followed a null pointer
	hcCSP_graph g;
	auto *x = new hcCSP_variableNode(2);
	auto *y = new hcCSP_variableNode(2);
	auto *c = new allDifferent(2);
	c->setNeighbor(*x);
	c->setNeighbor(*y);
	g.appendConstraint(*c);
	g.appendVariable(*x);
	g.appendVariable(*y);
	testing::internal::CaptureStderr();
	const bool solved = g.solve();
	const std::string err = testing::internal::GetCapturedStderr();
	EXPECT_FALSE(solved);
	EXPECT_NE(err.find("is not initialised"), std::string::npos);

	c->initialize();
	EXPECT_TRUE(g.solve());
}
