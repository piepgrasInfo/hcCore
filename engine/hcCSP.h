#ifndef HCCSP_H
#define HCCSP_H

/*!	\file
 * 	\brief a constraint satisfaction solver on the plain graph of engine/math/hcGraph
 *
 * 	A problem is an hcCSP_graph of two kinds of node: **variables**, each with the domain {0, ..., n-1}, and
 * 	**constraints**, each saying which combinations of its variables' values it allows. A constraint's
 * 	neighbours are its variables, in the order they were connected; a variable's neighbours are its
 * 	constraints. solve() searches for an assignment of every variable that every constraint allows.
 *
 * 	**Constraints** are extensional — the allowed combinations listed in \c relation, as for the map colouring —
 * 	or intensional: a subclass overrides allows(), and for speed forwardCheck() and the incremental hooks. A
 * 	constraint of arity 1 is unary: initialize() removes the values it refuses from its variable's domain.
 *
 * 	**Where a variable's state lives.** Not in the variable: in an hcCSP_assignment, which holds, for every
 * 	variable, the values still available, whether it is assigned and to what. A variable holds pointers into
 * 	the assignment it is *linked* to (hcCSP_assignment::linkNodes()). The search works on one assignment and
 * 	records every change in a trail, which it undoes when it backtracks.
 *
 * 	**The search** is set by hcCSP_searchOptions. Its defaults are today's: chronological backtracking — the first
 * 	unassigned variable, its values in order, no propagation, the first solution. The options switch on
 * 	minimum-remaining-values ordering with a degree tie-break, a value-ordering callback, forward checking, a cost
 * 	with branch and bound against a bound and a lower-bound hook, node and time limits, and callbacks for every
 * 	assignment, undo, removed and restored value, and improving solution. Everything it decides follows the variables' and values' order, so the
 * 	same problem and options give the same search.
 *
 * 	A separate project sharing the engine: it needs engine/math/hcGraph and engine/hcSet, nothing else. Its
 * 	example is engine/testEnv.cpp's testCSP(), the map colouring of Australia (Russell & Norvig).
 */

#include "engine/math/hcGraph.h"
#include "engine/hcSet.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <vector>

/*!	\brief the value of a variable that is not assigned, in the values a constraint is asked about	*/
inline constexpr uint hcCSP_unassigned = std::numeric_limits<uint>::max();

/*!	\brief a node of a constraint satisfaction problem: the common base of variables and constraints
 *
 * 	A plain graph node (hcGraphNode_NdirNweight): a non-owning set of its neighbours. A copy is named
 * 	"<name> - copy" and has the same neighbours.
 */
class hcCSP_node : public hcGraphNode_NdirNweight{
public:

    hcCSP_node();	/*!< \brief a node named "noName_hcCSP_node", without neighbours	*/

    /*!	\brief prints the name to stdout	*/
    virtual void dump() const;
};

/*!	\brief a variable of a constraint satisfaction problem: its domain is {0, ..., initialDomain - 1}
 *
 * 	The three pointers link it to the hcCSP_assignment that holds its state; they are null until an
 * 	assignment links it (the hcCSP_assignment constructor, hcCSP_assignment::linkNodes()), and not owned.
 * 	assign(), unassign() and isAssignmentAllowed() need the link. A copy shares it.
 */
class hcCSP_variableNode : public hcCSP_node{
public:

    uint initialDomain          = 0;        /*!< \brief the domain's size: its values are 0 to initialDomain - 1	*/
    uint numValuesInDomain      = 0;        /*!< \brief how many values arc consistency has left					*/
    bool *valuesAvailable       = nullptr;  /*!< \brief linked: valuesAvailable[i] means i is still in the domain	*/
    bool domainChanged          = false;    /*!< \brief set when arc consistency removes a value; cleared when its neighbours have been revised against it	*/
    bool *assigned              = nullptr;  /*!< \brief linked: whether the variable is assigned					*/
    uint *assignedValue         = nullptr;  /*!< \brief linked: its value, if it is								*/

    hcCSP_variableNode();	/*!< \brief a variable named "noName_hcCSP_variableNode", with an empty domain	*/

    /*!	\brief a variable with a domain
     * 	\param	domainSize	the number of values, from 0; at least 1, or an error is reported and it stays empty
     */
    explicit hcCSP_variableNode(uint domainSize);

    /*!	\brief revises the other variable of every neighbouring binary constraint against this one, after this
     * 		   one's domain shrank
     * 	\return false as soon as a domain empties; true otherwise, with domainChanged cleared
     */
    bool enforceIncomingArcConsistency();

    /*!	\brief whether assigning a value would satisfy every neighbouring constraint, given the other variables
     * 		   assigned so far; the variable's state is restored
     * 	\param	value	the value to try
     * 	\return true if every constraint still has an allowed combination
     */
    [[nodiscard]] bool isAssignmentAllowed(uint value);

    /*!	\brief the least constraining value: of the available values the assigned neighbours allow, the one that
     * 		   leaves the most values to the unassigned variables of its constraints (ties: the smallest)
     * 	\return the value, or hcCSP_unassigned when none is allowed; the variable's state is restored
     */
    [[nodiscard]] uint getLeastConstrainingValue();

    /*!	\brief assigns a value, in the linked assignment
     * 	\param	value	the value
     * 	\return false, with an error reported, when the value is outside the domain or no longer available
     */
    bool assign(uint value);

    /*!	\brief marks the variable unassigned; the value is kept	*/
    void unassign();

    /*!	\brief prints the name, the number of constraints and the domain to stdout	*/
    void dump() const override;
};

/*!	\brief what a constraint's forwardCheck() sees of the search: its own variables by position
 *
 * 	The search hands one to the constraints of the variable it has just assigned. remove() takes a value out of a
 * 	variable's domain for as long as that assignment stands: the search undoes it when it backtracks.
 */
class hcCSP_propagator{
public:

    hcCSP_propagator() = default;                                               /*!< \brief nothing to set up	*/
    hcCSP_propagator(const hcCSP_propagator &other) = delete;                   /*!< \brief bound to one search	*/
    hcCSP_propagator(hcCSP_propagator &&other) = delete;                        /*!< \brief nor moved			*/
    hcCSP_propagator &operator=(const hcCSP_propagator &other) = delete;        /*!< \brief not assigned		*/
    hcCSP_propagator &operator=(hcCSP_propagator &&other) = delete;             /*!< \brief not assigned		*/
    virtual ~hcCSP_propagator() = default;                                      /*!< \brief used by the base	*/

    /*!	\brief whether the constraint's variable at a position is assigned	*/
    [[nodiscard]] virtual bool isAssigned(uint position) const = 0;

    /*!	\brief its value, if it is	*/
    [[nodiscard]] virtual uint value(uint position) const = 0;

    /*!	\brief whether a value is still in its domain	*/
    [[nodiscard]] virtual bool isAvailable(uint position, uint value) const = 0;

    /*!	\brief how many values are still in its domain	*/
    [[nodiscard]] virtual uint domainSize(uint position) const = 0;

    /*!	\brief takes a value out of its domain until the search backtracks over the current assignment
     * 	\param	position	the variable's position in the constraint
     * 	\param	value		the value; nothing happens when it is not available
     * 	\return false when the domain is empty afterwards
     */
    virtual bool remove(uint position, uint value) = 0;
};

/*!	\brief one combination of values a constraint allows: values[j] for its j-th variable
 *
 * 	A value type. Constraints hold combinations by address (hcSet), not by value: the caller owns them.
 */
class hcCSP_allowedCombination{
public:

    std::vector<uint> values;	/*!< \brief one value per variable of the constraint, in its neighbour order	*/

    hcCSP_allowedCombination() = default;	/*!< \brief the empty combination	*/

    /*!	\brief a combination of values
     * 	\param	combination	the values, one per variable
     */
    explicit hcCSP_allowedCombination(std::span<const uint> combination);

    /*!	\brief the number of values
     * 	\return values.size()
     */
    [[nodiscard]] uint arity() const;

    /*!	\brief prints the values to stdout	*/
    void dump() const;
};

/*!	\brief a constraint of a constraint satisfaction problem: the combinations its variables may take
 *
 * 	Its neighbours are its variables — setNeighbor() refuses anything else — and initialize() takes them into
 * 	\c variables, in the order they were connected, which is the order of the values in each combination.
 * 	The combinations in \c relation are not owned, and a copy shares them. The arc-consistency functions
 * 	handle binary constraints only.
 */
class hcCSP_constraintNode : public hcCSP_node{
public:

    uint arity = 0;                                     /*!< \brief how many variables it constrains								*/
    hcSet<hcCSP_allowedCombination> relation{8};        /*!< \brief the allowed combinations, by address; not owned					*/
    std::vector<hcCSP_variableNode *> variables;        /*!< \brief its variables, set by initialize(); null before					*/
    bool initialized = false;                           /*!< \brief whether initialize() found exactly \c arity variables				*/

    /*!	\brief a constraint without variables or combinations
     * 	\param	numVariables	its arity
     */
    explicit hcCSP_constraintNode(uint numVariables);

    /*!	\brief takes the neighbours into \c variables; refuses, with an error and \c initialized false, when
     * 		   their number is not the arity
     */
    void initialize();

    /*!	\brief refused, with an error: a constraint's neighbours must be variables (hides the base's)
     * 	\param	other				the node that is not added
     * 	\param	setOtherNeighbor	ignored
     */
    void setNeighbor(
        hcGraphNode_NdirNweight &other, bool setOtherNeighbor = true);

    /*!	\brief connects a variable, the next in the order of the combinations' values
     * 	\param	other				the variable; not owned
     * 	\param	setOtherNeighbor	whether the variable gets this constraint as a neighbour too
     */
    void setNeighbor(
        hcCSP_variableNode &other, bool setOtherNeighbor = true);

    /*!	\brief whether a binary constraint allows a pair
     * 	\param	a	the first variable's value
     * 	\param	b	the second's
     * 	\return true if (a, b) is in the relation; false, with an error, when the arity is not 2
     */
    [[nodiscard]] bool binConsistencyCheck(uint a, uint b) const;

    /*!	\brief whether the constraint allows a combination
     * 	\param	values	one value per variable, in their order
     * 	\return true if the relation holds it
     */
    [[nodiscard]] bool consistencyCheck(std::span<const uint> values) const;

    /*!	\brief whether the variables assigned so far can still be completed to an allowed combination
     * 	\return allows() of the linked variables' values, hcCSP_unassigned for the unassigned ones. Needs
     * 			initialize() and linked variables
     */
    [[nodiscard]] bool consistencyCheck() const;

    /*!	\brief whether a partial combination can be completed to an allowed one — the constraint's meaning
     *
     * 	The default is extensional: some combination of \c relation agrees with every assigned value. An
     * 	intensional constraint overrides it; it must not refuse a combination whose assigned values some completion
     * 	allows.
     * 	\param	values	one value per variable, in their order; hcCSP_unassigned for an unassigned one
     * 	\return true if allowed
     */
    [[nodiscard]] virtual bool allows(std::span<const uint> values) const;

    /*!	\brief whether the variable at a position may take a value, the others as currently assigned
     * 	\param	position	the variable's position
     * 	\param	value		the value
     * 	\return the default asks allows() with the linked values and this one set
     */
    [[nodiscard]] virtual bool allowsValue(uint position, uint value) const;

    /*!	\brief forward checking after the variable at a position was assigned: removes from the other unassigned
     * 		   variables every value the constraint no longer allows
     *
     * 	The default asks allowsValue() for every available value of every other unassigned variable; an
     * 	intensional constraint that knows which values an assignment can affect overrides it to look at those only.
     * 	\param	position	the variable just assigned
     * 	\param	value		its value
     * 	\param	propagator	the search's view of this constraint's variables
     * 	\return false when a domain empties: the assignment fails
     */
    [[nodiscard]] virtual bool forwardCheck(uint position, uint value, hcCSP_propagator &propagator) const;

    /*!	\brief told by the search that its variable at a position was assigned, for incremental state
     * 	\param	position	the variable's position
     * 	\param	value		its value
     */
    virtual void assigned(uint position, uint value);

    /*!	\brief told by the search that the assignment at a position was undone
     * 	\param	position	the variable's position
     * 	\param	value		the value it had
     */
    virtual void unassigned(uint position, uint value);

    /*!	\brief a variable's position among the constraint's variables
     * 	\param	variable	one of them
     * 	\return its position, or hcCSP_unassigned when it is not one. Needs initialize()
     */
    [[nodiscard]] uint positionOf(const hcCSP_variableNode *variable) const;

    /*!	\brief revises a variable against the other: removes from its domain every value no available value of
     * 		   the other supports
     * 	\param	fromNode	the variable to revise; one of this binary constraint's two
     * 	\return false when its domain empties, when the arity is not 2 or \p fromNode is not a variable of this
     * 			constraint (with an error); true otherwise
     */
    [[nodiscard]] bool enforceArcConsistencyFrom(hcCSP_variableNode *fromNode);

    /*!	\brief revises the other variable against one: enforceArcConsistencyFrom() the other
     * 	\param	toNode	one of this binary constraint's two variables
     * 	\return as enforceArcConsistencyFrom(); false, with an error, when \p toNode is not a variable of this one
     */
    [[nodiscard]] bool enforceArcConsistencyTo(hcCSP_variableNode *toNode);

    /*!	\brief revises both variables against each other
     * 	\return false when a domain empties or the arity is not 2
     */
    [[nodiscard]] bool enforceArcConsistency();

    /*!	\brief generalised arc consistency of this constraint, of any arity: removes from each unassigned
     * 		   variable's domain every value no allowed combination of available values supports
     *
     * 	It searches the combinations with allows() on partial ones, so its cost grows with the domains' product in
     * 	the worst case; it is meant for small constraints and for checking an intensional constraint.
     * 	\return false as soon as a domain empties; true otherwise, with domainChanged set where values went
     */
    [[nodiscard]] bool enforceGeneralizedArcConsistency();

    /*!	\brief prints the arity, the variables once initialised and the allowed combinations to stdout	*/
    void dump() const override;

private:

    /*!	\brief the linked values of the variables, hcCSP_unassigned for the unassigned ones	*/
    [[nodiscard]] std::vector<uint> currentValues() const;

    /*!	\brief whether the values from a position on can be completed, the earlier ones fixed (GAC's search)	*/
    [[nodiscard]] bool supported(std::vector<uint> &values, uint position) const;
};

class hcCSP_assignment;

/*!	\brief how hcCSP_graph::solve() searches; the defaults are the plain search of hcCore v1.1.0	*/
struct hcCSP_searchOptions{

    /*!	\brief which unassigned variable is assigned next	*/
    enum class variableOrder : std::uint8_t{
        chronological,      /*!< \brief the first in the variable set's order									*/
        mrvDegree           /*!< \brief the fewest values left; ties: the most constraints, then the first	*/
    };

    variableOrder order = variableOrder::chronological;     /*!< \brief the variable ordering						*/

    /*!	\brief reorders a variable's values before they are tried: receives the available ones in increasing order
     * 		   and must leave a permutation of them; empty: increasing order
     */
    std::function<void(const hcCSP_variableNode &variable, std::vector<uint> &values)> valueOrder;

    bool forwardChecking = false;                           /*!< \brief after each assignment, its constraints' forwardCheck()	*/

    /*!	\brief the cost of a complete assignment; when set, the search keeps going past a solution and returns the
     * 		   cheapest it found (branch and bound); empty: the first solution
     */
    std::function<double()> cost;

    /*!	\brief a bound below the cost of every completion of the current assignment; a branch whose bound is not
     * 		   below the best cost so far is cut. Only with \c cost; empty: no cut
     */
    std::function<double()> lowerBound;

    double bound = std::numeric_limits<double>::infinity();	/*!< \brief only solutions cheaper than this count (an incumbent's cost)	*/

    std::uint64_t nodeLimit = 0;                            /*!< \brief the most assignments it makes; 0: no limit	*/
    std::optional<std::chrono::steady_clock::time_point> deadline;	/*!< \brief when it stops, checked every checkEvery nodes	*/
    std::uint64_t checkEvery = 1024;                        /*!< \brief how often the deadline is looked at			*/

    /*!	\brief told after each assignment and before propagation: the variable's index in the variable set, the
     * 		   value
     */
    std::function<void(uint variable, uint value)> onAssign;

    /*!	\brief told when an assignment is undone	*/
    std::function<void(uint variable, uint value)> onUnassign;

    /*!	\brief told when forward checking takes a value out of an unassigned variable's domain	*/
    std::function<void(uint variable, uint value)> onRemove;

    /*!	\brief told when backtracking puts such a value back	*/
    std::function<void(uint variable, uint value)> onRestore;

    /*!	\brief told of each solution that is kept: the first, or each cheaper one, and its cost (0 without one)	*/
    std::function<void(const hcCSP_assignment &solution, double cost)> onSolution;
};

/*!	\brief how a search ended	*/
struct hcCSP_searchResult{
    bool found = false;                 /*!< \brief a solution was kept: hcCSP_graph::solution				*/
    bool complete = false;              /*!< \brief the whole tree was searched (with a cost: the kept solution is optimal)	*/
    bool nodeLimitReached = false;      /*!< \brief it stopped at nodeLimit									*/
    bool deadlineReached = false;       /*!< \brief it stopped at the deadline								*/
    std::uint64_t nodes = 0;            /*!< \brief the assignments it made									*/
    std::uint64_t solutions = 0;        /*!< \brief how many solutions it kept								*/
    double cost = std::numeric_limits<double>::infinity();	/*!< \brief the kept solution's cost (with a cost)	*/
};

/*!	\brief a constraint satisfaction problem: its variables and constraints, and the search
 *
 * 	**Ownership.** The graph owns every node appended to it (hcGraph_NdirNweight is an hcSetStorage):
 * 	append heap-allocated nodes, and do not delete them. \c constraints and \c variables are non-owning views
 * 	by kind. It cannot be copied - it would have to copy its nodes as what they are - nor moved: the moves were
 * 	deleted when a moved-from hcSetStorage still kept its counters and crashed when destroyed (refactor/BUGS.md,
 * 	found here), and nothing has needed them since.
 *
 * 	**The search** works on the one assignment in \c assignments, to which the variables are linked; a trail of
 * 	its changes is undone as it backtracks (the per-depth copies of v1.1.0 are gone). After solve() the variables
 * 	stay linked to it.
 */
class hcCSP_graph : public hcGraph_NdirNweight{
public:

    hcSet<hcCSP_constraintNode> constraints{16};    /*!< \brief the constraints, by address					*/
    hcSet<hcCSP_variableNode> variables{16};        /*!< \brief the variables, by address; the assignments' order	*/
    hcSetStorage<hcCSP_assignment> assignments;     /*!< \brief the search's working assignment, one; owned		*/
    bool initialized = false;                       /*!< \brief whether initialize() has run						*/
    std::unique_ptr<hcCSP_assignment> solution;     /*!< \brief the solution solve() found; null before or without	*/

    hcCSP_graph();	/*!< \brief an empty problem named "noName_hcCSP_graph"	*/

    hcCSP_graph(const hcCSP_graph &other) = delete;
    hcCSP_graph(hcCSP_graph &&other) = delete;

    ~hcCSP_graph() override;	/*!< \brief deletes the nodes, the assignments and the solution	*/

    hcCSP_graph &operator=(const hcCSP_graph &other) = delete;
    hcCSP_graph &operator=(hcCSP_graph &&other) = delete;

    /*!	\brief adds a constraint, taking ownership
     * 	\param	constraint	a heap-allocated constraint, with its variables connected
     */
    void appendConstraint(hcCSP_constraintNode &constraint);

    /*!	\brief removes a constraint and deletes it; its variables forget it first
     *
     * 	The \c solution of an earlier solve() stays as it was found, with the constraint, until the next solve() or
     * 	initialize() discards it.
     * 	\param	constraint	one appended before
     */
    void removeConstraint(hcCSP_constraintNode &constraint);

    /*!	\brief adds a variable, taking ownership
     * 	\param	variable	a heap-allocated variable
     */
    void appendVariable(hcCSP_variableNode &variable);

    /*!	\brief removes a variable and deletes it, and before it every constraint of the problem that holds it or
     * 		   that it holds as a neighbour: a constraint without one of its variables means nothing
     *
     * 	The variable leaves the working assignment as well; the others stay linked to it. The \c solution of an
     * 	earlier solve() still lists the removed variable, by an address that must not be followed, until the next
     * 	solve() or initialize() discards it.
     * 	\param	variable	one appended before
     */
    void removeVariable(hcCSP_variableNode &variable);

    /*!	\brief arc consistency over the whole problem (AC-3): revises every constraint, then every variable's
     * 		   neighbours while some domain changed
     * 	\return false as soon as a domain empties. Needs linked variables: initialize() first
     */
    [[nodiscard]] bool enforceArcConsistency();

    /*!	\brief starts a search: discards the solution and the assignments, makes the first assignment — every
     * 		   domain full, nothing assigned —, links the variables to it, and lets the unary constraints remove the
     * 		   values they refuse
     */
    void initialize();

    /*!	\brief searches for an assignment every constraint allows, with the plain search
     * 	\return true, with \c solution set, if there is one
     */
    bool solve();

    /*!	\brief searches as the options say: initialize(), then the search
     *
     * 	Without a cost it stops at the first solution and the variables stay linked to it. With one it keeps the
     * 	cheapest, and the working assignment is back to nothing assigned when it ends; so it is after a limit.
     * 	The constraints must be initialised: one that is not is reported by name and nothing is searched - the
     * 	result says neither found nor complete.
     * 	\param	options	the search's settings
     * 	\return how it ended; \c solution holds the kept solution
     */
    hcCSP_searchResult solve(const hcCSP_searchOptions &options);

    /*!	\brief prints the name to stdout	*/
    void dump() const;
};

/*!	\brief the state of every variable at one point of the search: what is available, assigned, and to what
 *
 * 	Per variable, in the order of the problem's variable set: a flag, a value, and a slice of \c domains that
 * 	starts at its offset. The variables' pointers point into \c assigned and \c domains, which is why those two
 * 	are arrays of `bool` behind a unique_ptr — a std::vector<bool> has no addressable elements. The variable
 * 	nodes are not owned.
 *
 * 	Copies are deep and unlinked: linkNodes() makes one current. A moved-from assignment is empty.
 */
class hcCSP_assignment{
public:

    uint numVariables = 0;                          /*!< \brief how many variables									*/
    std::vector<hcCSP_variableNode *> variables;    /*!< \brief the variables; not owned								*/
    std::vector<uint> offsets;                      /*!< \brief where each variable's slice of \c domains starts		*/
    std::unique_ptr<bool[]> assigned;               /*!< \brief per variable, whether it is assigned (numVariables)	*/
    std::vector<uint> assignedValues;               /*!< \brief per variable, its value if it is						*/
    uint numDomainBools = 0;                        /*!< \brief the sum of the domains' sizes							*/
    std::unique_ptr<bool[]> domains;                /*!< \brief every variable's available values, one after another	*/

    hcCSP_assignment() = default;	/*!< \brief the assignment of no variables	*/

    /*!	\brief the first assignment of a search: every domain full, nothing assigned; links the variables to it
     * 	\param	nodes	the variables
     */
    explicit hcCSP_assignment(const hcSet<hcCSP_variableNode> &nodes);

    /*!	\brief a deep copy, not linked
     * 	\param	other	the assignment to copy
     */
    hcCSP_assignment(const hcCSP_assignment &other);

    /*!	\brief a move; \p other is left empty
     * 	\param	other	the assignment to move from
     */
    hcCSP_assignment(hcCSP_assignment &&other) noexcept;

    ~hcCSP_assignment() = default;	/*!< \brief frees the arrays; a variable still linked to them is left dangling	*/

    /*!	\brief copy and move assignment, by copy-and-swap
     * 	\param	other	the assignment to take the state of
     * 	\return	this assignment
     */
    hcCSP_assignment &operator=(hcCSP_assignment other) noexcept;

    /*!	\brief exchanges the state of two assignments
     * 	\param	other	the other assignment
     */
    void swap(hcCSP_assignment &other) noexcept;

    /*!	\brief whether every variable is assigned
     * 	\return true for an assignment of no variables
     */
    [[nodiscard]] bool isComplete() const;

    /*!	\brief points every variable at this assignment's state	*/
    void linkNodes();

    /*!	\brief prints every variable's name and value to stdout	*/
    void dump() const;
};

#endif
